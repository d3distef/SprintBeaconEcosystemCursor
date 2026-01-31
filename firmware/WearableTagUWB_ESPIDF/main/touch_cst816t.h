#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "driver/i2c_master.h"

// Initialize CST816T touch controller
// Returns true on success
bool touch_cst816t_init(i2c_master_bus_handle_t i2c_bus, int int_pin, int rst_pin);

// Read touch coordinates (non-blocking, checks IRQ pin first)
// Returns true if touch detected, false otherwise
bool touch_cst816t_read(uint16_t *x, uint16_t *y);

// Check if touch IRQ pin is active (touch event pending)
bool touch_cst816t_irq_active(void);
