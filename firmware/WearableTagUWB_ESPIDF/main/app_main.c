#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_vfs.h"
#include "esp_spiffs.h"
#include "esp_mac.h"
#include "nvs_flash.h"
#ifdef CONFIG_MDNS_MAX_SERVICES
#include "mdns.h"
#define MDNS_ENABLED 1
#else
#define MDNS_ENABLED 0
#endif
#include "driver/gpio.h"
#include "driver/i2c_master.h"

#include "board_pins.h"
#include "st7789.h"
#include "fontx.h"
#include "wifi_manager.h"
#include "web_server.h"
#include "ota_module.h"
#include "touch_cst816t.h"
#include "imu_qmi8658.h"
#include "uwb_uart.h"
#include "ui_state.h"
#include "prefs.h"

static const char *TAG = "main";

static TFT_t tft_dev;
static FontxFile font16;
static i2c_master_bus_handle_t i2c_bus = NULL;
static httpd_handle_t web_server = NULL;
static httpd_handle_t ota_server = NULL;
static bool ota_mode = false;

// Button hold detection
static void button_task(void *pvParameters)
{
    const int HOLD_TIME_MS = 5000;  // 5 seconds
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << BTN_BOOT),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&io_conf);

    while (1) {
        if (gpio_get_level(BTN_BOOT) == 0) {  // Button pressed (pulled low)
            int hold_count = 0;
            while (gpio_get_level(BTN_BOOT) == 0 && hold_count < HOLD_TIME_MS / 100) {
                vTaskDelay(pdMS_TO_TICKS(100));
                hold_count++;
            }
            
            if (hold_count >= HOLD_TIME_MS / 100 && !ota_mode) {
                ESP_LOGI(TAG, "Button held >=5s, entering OTA mode");
                ota_mode = true;
                ota_server = ota_server_start();
            }
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

// UI update task
static void ui_task(void *pvParameters)
{
    while (1) {
        ui_state_update();
        vTaskDelay(pdMS_TO_TICKS(100));  // ~10Hz
    }
}

// Touch task
static void touch_task(void *pvParameters)
{
    uint16_t x, y;
    uint32_t last_touch_ms = 0;
    
    while (1) {
        if (touch_cst816t_irq_active()) {
            if (touch_cst816t_read(&x, &y)) {
                uint32_t now_ms = xTaskGetTickCount() * portTICK_PERIOD_MS;
                // Debounce: require 35ms between touches
                if (now_ms - last_touch_ms >= 35) {
                    ESP_LOGI(TAG, "Touch: %d, %d", x, y);
                    ui_state_handle_touch(x, y);
                    last_touch_ms = now_ms;
                }
            }
        }
        vTaskDelay(pdMS_TO_TICKS(12));  // ~83Hz, but only processes when IRQ flag set
    }
}

// UWB task
static void uwb_task(void *pvParameters)
{
    char my_addr[16] = "TAG000000";
    bool identity_sent = false;
    
    // Try to load UWB address from preferences
    if (prefs_get_uwb_my_addr(my_addr, sizeof(my_addr))) {
        ESP_LOGI(TAG, "Loaded UWB address from NVS: %s", my_addr);
    } else {
        // Generate from MAC if not in NVS
        uint8_t mac[6];
        esp_read_mac(mac, ESP_MAC_WIFI_STA);
        snprintf(my_addr, sizeof(my_addr), "TAG%02X%02X%02X", mac[3], mac[4], mac[5]);
        prefs_set_uwb_my_addr(my_addr);
        ESP_LOGI(TAG, "Generated UWB address: %s", my_addr);
    }
    
    while (1) {
        uwb_cmd_t cmd = uwb_uart_process();
        if (cmd != UWB_CMD_NONE) {
            switch (cmd) {
                case UWB_CMD_ARM_COUNTDOWN:
                    ui_state_set_run_state(RUN_STATE_ARMED_COUNTDOWN);
                    break;
                case UWB_CMD_GO:
                    ui_state_set_run_state(RUN_STATE_ARMED_RUNNING);
                    break;
                case UWB_CMD_RESET:
                    ui_state_set_run_state(RUN_STATE_DISARMED);
                    ui_state_set_screen(UI_SCREEN_HOME);
                    identity_sent = false;
                    break;
                default:
                    break;
            }
        }
        
        // Send identity on ARM screen tap (once)
        if (ui_state_get_screen() == UI_SCREEN_ARM && !identity_sent) {
            char identity[32];
            snprintf(identity, sizeof(identity), "U%02u", ui_state_get_user());
            uwb_uart_send(identity, strlen(identity));
            vTaskDelay(pdMS_TO_TICKS(100));
            uwb_uart_send("ARM", 3);
            identity_sent = true;
            ESP_LOGI(TAG, "Sent identity and ARM");
        }
        
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

// IMU task
static void imu_task(void *pvParameters)
{
    float accel;
    while (1) {
        if (ui_state_get_run_state() == RUN_STATE_ARMED_RUNNING) {
            if (imu_qmi8658_read_accel(&accel)) {
                ui_state_set_accel(accel, imu_qmi8658_get_peak_magnitude());
            }
        }
        vTaskDelay(pdMS_TO_TICKS(50));  // 20Hz
    }
}

// Split TX task (20Hz during RUNNING)
static void split_tx_task(void *pvParameters)
{
    uint32_t last_send_ms = 0;
    uint32_t start_time_ms = 0;
    uint16_t split_count = 0;
    
    while (1) {
        run_state_t state = ui_state_get_run_state();
        
        if (state == RUN_STATE_ARMED_RUNNING) {
            uint32_t now_ms = xTaskGetTickCount() * portTICK_PERIOD_MS;
            
            if (start_time_ms == 0) {
                start_time_ms = now_ms;
            }
            
            if (now_ms - last_send_ms >= 50) {  // 20Hz
                uint32_t elapsed = now_ms - start_time_ms;
                uint32_t split_age = elapsed > 9999 ? 9999 : elapsed;
                float accel = imu_qmi8658_get_last_magnitude();
                uint8_t accel_quantized = (uint8_t)(accel > 99.0f ? 99 : accel);
                
                char packet[32];
                snprintf(packet, sizeof(packet), "S%04luA%02u", split_age, accel_quantized);
                uwb_uart_send(packet, strlen(packet));
                
                split_count++;
                ui_state_set_splits(split_count);
                ui_state_set_elapsed_ms(elapsed);
                
                last_send_ms = now_ms;
            }
        } else {
            start_time_ms = 0;
            split_count = 0;
        }
        
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "Starting WearableTagUWB...");

    // Initialize NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);
    
    // Initialize preferences
    if (!prefs_init()) {
        ESP_LOGE(TAG, "Failed to initialize preferences");
    }
    
    // Load paired status and UWB config
    bool paired = prefs_get_paired();
    ui_state_set_paired(paired);
    
    if (paired) {
        char network[16], anchor_addr[16];
        if (prefs_get_uwb_network(network, sizeof(network))) {
            ESP_LOGI(TAG, "Loaded UWB network: %s", network);
        }
        if (prefs_get_uwb_anchor_addr(anchor_addr, sizeof(anchor_addr))) {
            ESP_LOGI(TAG, "Loaded anchor address: %s", anchor_addr);
        }
    }

    // Initialize SPIFFS
    esp_vfs_spiffs_conf_t spiffs_conf = {
        .base_path = "/spiffs",
        .partition_label = NULL,
        .max_files = 12,
        .format_if_mount_failed = true
    };
    ret = esp_vfs_spiffs_register(&spiffs_conf);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize SPIFFS");
        return;
    }

    // Initialize display
    InitFontx(&font16, "/spiffs/ILGH16XB.FNT", "");
    spi_master_init(&tft_dev, LCD_MOSI, LCD_SCK, LCD_CS, LCD_DC, LCD_RST, LCD_BL);
    lcdInit(&tft_dev, LCD_WIDTH, LCD_HEIGHT, 0, 20);
    lcdBacklightOn(&tft_dev);
    ui_state_init(&tft_dev, &font16);

    // Initialize I2C
    i2c_master_bus_config_t i2c_bus_config = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = I2C_SDA,
        .scl_io_num = I2C_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags = {
            .enable_internal_pullup = true,
        },
    };
    ret = i2c_new_master_bus(&i2c_bus_config, &i2c_bus);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize I2C bus");
        return;
    }

    // Initialize touch
    if (!touch_cst816t_init(i2c_bus, TP_INT, TP_RST)) {
        ESP_LOGE(TAG, "Failed to initialize touch");
    }

    // Initialize IMU
    if (!imu_qmi8658_init(i2c_bus)) {
        ESP_LOGE(TAG, "Failed to initialize IMU");
    }

    // Initialize UWB UART
    if (!uwb_uart_init()) {
        ESP_LOGE(TAG, "Failed to initialize UWB UART");
    }

    // Initialize WiFi (STA first, AP fallback)
    const char* wifi_ssid = CONFIG_WIFI_SSID;
    const char* wifi_pass = CONFIG_WIFI_PASSWORD;
    wifi_status_t wifi_status = wifi_manager_init(wifi_ssid, wifi_pass);
    ESP_LOGI(TAG, "WiFi status: %d", wifi_status);

    // Start web server (always, for /health and /log)
    web_server = web_server_start();

#if MDNS_ENABLED
    // Initialize mDNS (if enabled)
    mdns_init();
    mdns_hostname_set(CONFIG_MDNS_HOSTNAME);
    mdns_instance_name_set("Sprint Tag UWB");

    // Register mDNS services
    if (web_server) {
        mdns_service_add(NULL, "_http", "_tcp", 80, NULL, 0);
    }
#else
    ESP_LOGW(TAG, "mDNS not enabled - enable via menuconfig: Component config -> mDNS");
#endif

    // Start button task
    xTaskCreate(button_task, "button", 2048, NULL, 5, NULL);

    // Start UI task
    xTaskCreate(ui_task, "ui", 4096, NULL, 3, NULL);

    // Start touch task
    xTaskCreate(touch_task, "touch", 4096, NULL, 4, NULL);

    // Start UWB task
    xTaskCreate(uwb_task, "uwb", 4096, NULL, 4, NULL);

    // Start IMU task
    xTaskCreate(imu_task, "imu", 2048, NULL, 3, NULL);

    // Start split TX task
    xTaskCreate(split_tx_task, "split_tx", 2048, NULL, 3, NULL);

    ESP_LOGI(TAG, "All tasks started");
    
    // Set initial screen
    ui_state_set_screen(UI_SCREEN_HOME);
}
