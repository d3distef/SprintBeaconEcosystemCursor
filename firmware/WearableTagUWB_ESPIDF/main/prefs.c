#include "prefs.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "nvs.h"
#include <string.h>

static const char *TAG = "prefs";
static const char* NVS_NAMESPACE = "sprint_tag";
static nvs_handle_t nvs_handle_inst = 0;

bool prefs_init(void)
{
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &nvs_handle_inst);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to open NVS: %s", esp_err_to_name(err));
        return false;
    }
    ESP_LOGI(TAG, "Preferences initialized");
    return true;
}

bool prefs_get_paired(void)
{
    uint8_t paired = 0;
    esp_err_t err = nvs_get_u8(nvs_handle_inst, "paired", &paired);
    return (err == ESP_OK && paired != 0);
}

void prefs_set_paired(bool paired)
{
    nvs_set_u8(nvs_handle_inst, "paired", paired ? 1 : 0);
    nvs_commit(nvs_handle_inst);
}

bool prefs_get_uwb_network(char* network, size_t len)
{
    size_t required_size = len;
    esp_err_t err = nvs_get_str(nvs_handle_inst, "uwb_network", network, &required_size);
    return (err == ESP_OK);
}

void prefs_set_uwb_network(const char* network)
{
    nvs_set_str(nvs_handle_inst, "uwb_network", network);
    nvs_commit(nvs_handle_inst);
}

bool prefs_get_uwb_my_addr(char* addr, size_t len)
{
    size_t required_size = len;
    esp_err_t err = nvs_get_str(nvs_handle_inst, "uwb_my_addr", addr, &required_size);
    return (err == ESP_OK);
}

void prefs_set_uwb_my_addr(const char* addr)
{
    nvs_set_str(nvs_handle_inst, "uwb_my_addr", addr);
    nvs_commit(nvs_handle_inst);
}

bool prefs_get_uwb_anchor_addr(char* addr, size_t len)
{
    size_t required_size = len;
    esp_err_t err = nvs_get_str(nvs_handle_inst, "uwb_anchor_addr", addr, &required_size);
    return (err == ESP_OK);
}

void prefs_set_uwb_anchor_addr(const char* addr)
{
    nvs_set_str(nvs_handle_inst, "uwb_anchor_addr", addr);
    nvs_commit(nvs_handle_inst);
}
