#include "touch_cst816t.h"
#include "esp_log.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>

static const char *TAG = "touch";
static i2c_master_bus_handle_t i2c_bus_handle = NULL;
static i2c_master_dev_handle_t i2c_dev_handle = NULL;
static int int_pin = -1;
static int rst_pin = -1;
static volatile bool irq_flag = false;

#define CST816T_ADDR 0x15
#define CST816T_REG_GESTURE_ID 0x01
#define CST816T_REG_TOUCH_NUM 0x02
#define CST816T_REG_XPOS_H 0x03
#define CST816T_REG_XPOS_L 0x04
#define CST816T_REG_YPOS_H 0x05
#define CST816T_REG_YPOS_L 0x06

static void IRAM_ATTR touch_isr_handler(void* arg)
{
    irq_flag = true;
}

bool touch_cst816t_init(i2c_master_bus_handle_t i2c_bus, int int_pin_num, int rst_pin_num)
{
    i2c_bus_handle = i2c_bus;
    int_pin = int_pin_num;
    rst_pin = rst_pin_num;

    // Configure reset pin
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << rst_pin),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&io_conf);

    // Reset sequence
    gpio_set_level(rst_pin, 0);
    vTaskDelay(pdMS_TO_TICKS(10));
    gpio_set_level(rst_pin, 1);
    vTaskDelay(pdMS_TO_TICKS(50));

    // Configure interrupt pin
    io_conf.pin_bit_mask = (1ULL << int_pin);
    io_conf.mode = GPIO_MODE_INPUT;
    io_conf.pull_up_en = GPIO_PULLUP_ENABLE;
    io_conf.intr_type = GPIO_INTR_NEGEDGE;
    gpio_config(&io_conf);
    gpio_install_isr_service(0);
    gpio_isr_handler_add(int_pin, touch_isr_handler, NULL);

    // Create I2C device handle
    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_7,
        .device_address = CST816T_ADDR,
        .scl_speed_hz = 400000,
    };

    esp_err_t ret = i2c_master_bus_add_device(i2c_bus, &dev_cfg, &i2c_dev_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to add I2C device: %s", esp_err_to_name(ret));
        return false;
    }

    ESP_LOGI(TAG, "CST816T initialized");
    return true;
}

bool touch_cst816t_irq_active(void)
{
    return irq_flag || (gpio_get_level(int_pin) == 0);
}

bool touch_cst816t_read(uint16_t *x, uint16_t *y)
{
    if (!touch_cst816t_irq_active()) {
        return false;
    }

    uint8_t data[4];
    esp_err_t ret = i2c_master_transmit_receive(i2c_dev_handle, 
                                                (uint8_t[]){CST816T_REG_XPOS_H}, 1,
                                                data, 4, pdMS_TO_TICKS(100));

    if (ret != ESP_OK) {
        return false;
    }

    *x = ((data[0] & 0x0F) << 8) | data[1];
    *y = ((data[2] & 0x0F) << 8) | data[3];

    irq_flag = false;
    return true;
}
