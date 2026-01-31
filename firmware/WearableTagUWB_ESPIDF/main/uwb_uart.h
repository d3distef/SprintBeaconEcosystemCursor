#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

// UWB command types
typedef enum {
    UWB_CMD_NONE,
    UWB_CMD_ARM_COUNTDOWN,
    UWB_CMD_GO,
    UWB_CMD_RESET
} uwb_cmd_t;

// Initialize UWB UART
bool uwb_uart_init(void);

// Process UART input (call periodically)
// Returns command if received, UWB_CMD_NONE otherwise
uwb_cmd_t uwb_uart_process(void);

// Get countdown parameter (ms) from ARM_COUNTDOWN command
uint32_t uwb_uart_get_countdown_ms(void);

// Send UWB packet
bool uwb_uart_send(const char* data, size_t len);
