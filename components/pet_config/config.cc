#include "config.h"
#include <string.h>
#include <esp_log.h>
#include <nvs_flash.h>
#include <nvs.h>

static const char* TAG = "lt_config";
static const char* NVS_NAMESPACE = "lt_config";
static const char* KEY_WIFI_SSID = "wifi_ssid";
static const char* KEY_WIFI_PASS = "wifi_pass";
static const char* KEY_SERVER_URL = "server_url";
static const char* KEY_LCD_ST7789 = "lcd_st7789";
static const char* KEY_TOUCH_CS = "touch_cs";
static const char* KEY_TOUCH_IRQ = "touch_irq";
static const char* KEY_TOUCH_MISO = "touch_miso";
static const char* KEY_CONFIGURED = "configured";

namespace lt::config {

void init_default(AppConfig* cfg) {
    ESP_LOGI(TAG, "Initializing default configuration");
    memset(cfg, 0, sizeof(AppConfig));
    strncpy(cfg->wifi_ssid, "myssid", sizeof(cfg->wifi_ssid) - 1);
    strncpy(cfg->wifi_pass, "mypass", sizeof(cfg->wifi_pass) - 1);
    strncpy(cfg->server_url, "ws://192.168.1.10:8080/ws", sizeof(cfg->server_url) - 1);
    cfg->lcd_st7789 = 0;
    cfg->touch_cs = -1;
    cfg->touch_irq = -1;
    cfg->touch_miso = -1;
    cfg->configured = 0;
    ESP_LOGD(TAG, "Default config: ssid=%s, server=%s", cfg->wifi_ssid, cfg->server_url);
}

bool load(AppConfig* cfg) {
    ESP_LOGI(TAG, "Loading configuration from NVS");
    
    nvs_handle_t handle;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READONLY, &handle);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "nvs_open failed: %d (%s)", err, esp_err_to_name(err));
        init_default(cfg);
        return false;
    }

    // Load WiFi SSID
    size_t length = sizeof(cfg->wifi_ssid);
    err = nvs_get_str(handle, KEY_WIFI_SSID, cfg->wifi_ssid, &length);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Failed to read wifi_ssid: %d", err);
        nvs_close(handle);
        init_default(cfg);
        return false;
    }
    ESP_LOGD(TAG, "Loaded wifi_ssid: %s", cfg->wifi_ssid);

    // Load WiFi Password
    length = sizeof(cfg->wifi_pass);
    err = nvs_get_str(handle, KEY_WIFI_PASS, cfg->wifi_pass, &length);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Failed to read wifi_pass: %d", err);
        nvs_close(handle);
        init_default(cfg);
        return false;
    }
    ESP_LOGD(TAG, "Loaded wifi_pass: ****");

    // Load Server URL
    length = sizeof(cfg->server_url);
    err = nvs_get_str(handle, KEY_SERVER_URL, cfg->server_url, &length);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Failed to read server_url: %d", err);
        nvs_close(handle);
        init_default(cfg);
        return false;
    }
    ESP_LOGD(TAG, "Loaded server_url: %s", cfg->server_url);

    // Load optional values
    nvs_get_u8(handle, KEY_LCD_ST7789, &cfg->lcd_st7789);
    nvs_get_i8(handle, KEY_TOUCH_CS, &cfg->touch_cs);
    nvs_get_i8(handle, KEY_TOUCH_IRQ, &cfg->touch_irq);
    nvs_get_i8(handle, KEY_TOUCH_MISO, &cfg->touch_miso);
    nvs_get_u8(handle, KEY_CONFIGURED, &cfg->configured);

    nvs_close(handle);
    ESP_LOGI(TAG, "Configuration loaded successfully: ssid=%s, server=%s, configured=%d", 
             cfg->wifi_ssid, cfg->server_url, cfg->configured);
    return true;
}

bool save(const AppConfig* cfg) {
    ESP_LOGI(TAG, "Saving configuration to NVS");
    
    nvs_handle_t handle;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_open for write failed: %d (%s)", err, esp_err_to_name(err));
        return false;
    }

    // Save WiFi SSID
    err = nvs_set_str(handle, KEY_WIFI_SSID, cfg->wifi_ssid);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_set_str ssid failed: %d (%s)", err, esp_err_to_name(err));
        nvs_close(handle);
        return false;
    }
    ESP_LOGD(TAG, "Saved wifi_ssid: %s", cfg->wifi_ssid);

    // Save WiFi Password
    err = nvs_set_str(handle, KEY_WIFI_PASS, cfg->wifi_pass);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_set_str pass failed: %d (%s)", err, esp_err_to_name(err));
        nvs_close(handle);
        return false;
    }
    ESP_LOGD(TAG, "Saved wifi_pass: ****");

    // Save Server URL
    err = nvs_set_str(handle, KEY_SERVER_URL, cfg->server_url);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_set_str server_url failed: %d (%s)", err, esp_err_to_name(err));
        nvs_close(handle);
        return false;
    }
    ESP_LOGD(TAG, "Saved server_url: %s", cfg->server_url);

    // Save optional values
    err = nvs_set_u8(handle, KEY_LCD_ST7789, cfg->lcd_st7789);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_set_u8 lcd_st7789 failed: %d", err);
        nvs_close(handle);
        return false;
    }

    err = nvs_set_i8(handle, KEY_TOUCH_CS, cfg->touch_cs);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_set_i8 touch_cs failed: %d", err);
        nvs_close(handle);
        return false;
    }

    err = nvs_set_i8(handle, KEY_TOUCH_IRQ, cfg->touch_irq);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_set_i8 touch_irq failed: %d", err);
        nvs_close(handle);
        return false;
    }

    err = nvs_set_i8(handle, KEY_TOUCH_MISO, cfg->touch_miso);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_set_i8 touch_miso failed: %d", err);
        nvs_close(handle);
        return false;
    }

    // Mark as configured
    err = nvs_set_u8(handle, KEY_CONFIGURED, 1);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_set_u8 configured failed: %d", err);
        nvs_close(handle);
        return false;
    }

    err = nvs_commit(handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_commit failed: %d (%s)", err, esp_err_to_name(err));
        nvs_close(handle);
        return false;
    }

    nvs_close(handle);
    ESP_LOGI(TAG, "Configuration saved successfully to NVS");
    return true;
}

void clear() {
    ESP_LOGI(TAG, "Clearing configuration from NVS");
    
    nvs_handle_t handle;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_open for clear failed: %d (%s)", err, esp_err_to_name(err));
        return;
    }
    
    err = nvs_erase_all(handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_erase_all failed: %d", err);
        nvs_close(handle);
        return;
    }
    
    err = nvs_commit(handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_commit after erase failed: %d", err);
    }
    
    nvs_close(handle);
    ESP_LOGI(TAG, "Configuration cleared from NVS");
}

bool is_configured() {
    AppConfig cfg;
    if (!load(&cfg)) {
        ESP_LOGD(TAG, "is_configured: load failed, returning false");
        return false;
    }
    bool result = cfg.configured == 1;
    ESP_LOGD(TAG, "is_configured: %d", result);
    return result;
}

}  // namespace lt::config
