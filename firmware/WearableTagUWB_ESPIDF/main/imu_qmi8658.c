#include "imu_qmi8658.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <math.h>

static const char *TAG = "imu";
static i2c_master_bus_handle_t i2c_bus_handle = NULL;
static i2c_master_dev_handle_t i2c_dev_handle = NULL;
static float last_magnitude = 0.0f;
static float peak_magnitude = 0.0f;

#define QMI8658_ADDR 0x6B
#define QMI8658_REG_WHO_AM_I 0x00
#define QMI8658_REG_CTRL1 0x02
#define QMI8658_REG_ACCEL_XOUT_L 0x35

bool imu_qmi8658_init(i2c_master_bus_handle_t i2c_bus)
{
    i2c_bus_handle = i2c_bus;

    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_7,
        .device_address = QMI8658_ADDR,
        .scl_speed_hz = 400000,
    };

    esp_err_t ret = i2c_master_bus_add_device(i2c_bus, &dev_cfg, &i2c_dev_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to add I2C device: %s", esp_err_to_name(ret));
        return false;
    }

    // Check WHO_AM_I
    uint8_t whoami;
    ret = i2c_master_transmit_receive(i2c_dev_handle,
                                     (uint8_t[]){QMI8658_REG_WHO_AM_I}, 1,
                                     &whoami, 1, pdMS_TO_TICKS(100));
    if (ret != ESP_OK || whoami != 0x05) {
        ESP_LOGE(TAG, "QMI8658 WHO_AM_I check failed (got 0x%02x)", whoami);
        return false;
    }

    // Enable accelerometer (simplified init)
    uint8_t ctrl1 = 0x60; // 100Hz, 8g range
    ret = i2c_master_transmit(i2c_dev_handle, (uint8_t[]){QMI8658_REG_CTRL1, ctrl1}, 2, pdMS_TO_TICKS(100));
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to configure QMI8658");
        return false;
    }

    ESP_LOGI(TAG, "QMI8658 initialized");
    return true;
}

bool imu_qmi8658_read_accel(float *magnitude)
{
    uint8_t data[6];
    esp_err_t ret = i2c_master_transmit_receive(i2c_dev_handle,
                                                (uint8_t[]){QMI8658_REG_ACCEL_XOUT_L}, 1,
                                                data, 6, pdMS_TO_TICKS(100));
    if (ret != ESP_OK) {
        return false;
    }

    // Convert to signed 16-bit (little endian)
    int16_t x = (int16_t)((data[1] << 8) | data[0]);
    int16_t y = (int16_t)((data[3] << 8) | data[2]);
    int16_t z = (int16_t)((data[5] << 8) | data[4]);

    // Convert to g (assuming 8g range, 16-bit = 32768 for ±8g)
    float fx = (float)x / 4096.0f;  // 32768 / 8 = 4096
    float fy = (float)y / 4096.0f;
    float fz = (float)z / 4096.0f;

    // Calculate magnitude
    *magnitude = sqrtf(fx * fx + fy * fy + fz * fz);
    last_magnitude = *magnitude;

    // Update peak
    if (*magnitude > peak_magnitude) {
        peak_magnitude = *magnitude;
    }

    return true;
}

float imu_qmi8658_get_last_magnitude(void)
{
    return last_magnitude;
}

float imu_qmi8658_get_peak_magnitude(void)
{
    return peak_magnitude;
}

void imu_qmi8658_reset_peak(void)
{
    peak_magnitude = 0.0f;
}
