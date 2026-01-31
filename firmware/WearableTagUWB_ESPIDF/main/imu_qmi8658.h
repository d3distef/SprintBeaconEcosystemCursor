#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "driver/i2c_master.h"

// Initialize QMI8658 IMU
bool imu_qmi8658_init(i2c_master_bus_handle_t i2c_bus);

// Read accelerometer (returns magnitude in g)
// Returns true on success
bool imu_qmi8658_read_accel(float *magnitude);

// Get last acceleration magnitude
float imu_qmi8658_get_last_magnitude(void);

// Get peak acceleration magnitude
float imu_qmi8658_get_peak_magnitude(void);

// Reset peak
void imu_qmi8658_reset_peak(void);
