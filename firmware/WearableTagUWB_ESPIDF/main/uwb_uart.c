#include "uwb_uart.h"
#include "board_pins.h"
#include "esp_log.h"
#include "driver/uart.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include <string.h>

static const char *TAG = "uwb_uart";
#define UART_BUF_SIZE 1024
#define LINE_BUF_SIZE 256

static char line_buf[LINE_BUF_SIZE];
static int line_pos = 0;
static uwb_cmd_t last_cmd = UWB_CMD_NONE;
static uint32_t countdown_ms = 0;

bool uwb_uart_init(void)
{
    uart_config_t uart_config = {
        .baud_rate = UWB_BAUD,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };

    esp_err_t ret = uart_driver_install(UART_NUM_1, UART_BUF_SIZE * 2, 0, 0, NULL, 0);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to install UART driver");
        return false;
    }

    ret = uart_param_config(UART_NUM_1, &uart_config);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to configure UART");
        return false;
    }

    ret = uart_set_pin(UART_NUM_1, UWB_TX, UWB_RX, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to set UART pins");
        return false;
    }

    ESP_LOGI(TAG, "UWB UART initialized");
    return true;
}

static void parse_line(const char* line)
{
    // Parse +TAG_RCV=... style commands
    if (strncmp(line, "+TAG_RCV=", 9) == 0) {
        const char* cmd = line + 9;
        
        if (strncmp(cmd, "ARM_COUNTDOWN", 13) == 0) {
            // Extract countdown parameter
            const char* param = strchr(cmd, ' ');
            if (param) {
                countdown_ms = atoi(param + 1);
                last_cmd = UWB_CMD_ARM_COUNTDOWN;
                ESP_LOGI(TAG, "Received ARM_COUNTDOWN %lu ms", countdown_ms);
            }
        } else if (strcmp(cmd, "GO") == 0) {
            last_cmd = UWB_CMD_GO;
            ESP_LOGI(TAG, "Received GO");
        } else if (strcmp(cmd, "RESET") == 0) {
            last_cmd = UWB_CMD_RESET;
            ESP_LOGI(TAG, "Received RESET");
        }
    }
}

uwb_cmd_t uwb_uart_process(void)
{
    uint8_t data[128];
    int len = uart_read_bytes(UART_NUM_1, data, sizeof(data) - 1, 0);
    
    if (len <= 0) {
        uwb_cmd_t cmd = last_cmd;
        last_cmd = UWB_CMD_NONE;
        return cmd;
    }

    data[len] = '\0';

    // Process character by character to build lines
    for (int i = 0; i < len; i++) {
        if (data[i] == '\n' || data[i] == '\r') {
            if (line_pos > 0) {
                line_buf[line_pos] = '\0';
                parse_line(line_buf);
                line_pos = 0;
            }
        } else if (line_pos < LINE_BUF_SIZE - 1) {
            line_buf[line_pos++] = data[i];
        } else {
            // Buffer overflow, reset
            line_pos = 0;
        }
    }

    uwb_cmd_t cmd = last_cmd;
    last_cmd = UWB_CMD_NONE;
    return cmd;
}

uint32_t uwb_uart_get_countdown_ms(void)
{
    return countdown_ms;
}

bool uwb_uart_send(const char* data, size_t len)
{
    int written = uart_write_bytes(UART_NUM_1, data, len);
    return (written == len);
}
