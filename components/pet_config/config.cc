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
static const char* KEY_BRIGHTNESS = "brightness";
static const char* KEY_VOLUME = "volume";
static const char* KEY_MUTED = "muted";
static const char* KEY_ROT180 = "rot180";
static const char* KEY_INVERT = "invert_col";
static const char* KEY_LFLIP_X = "lflip_x";
static const char* KEY_LFLIP_Y = "lflip_y";
static const char* KEY_TFLIP_X = "tflip_x";
static const char* KEY_TFLIP_Y = "tflip_y";
static const char* KEY_SLEEP_MUTE = "sleep_mute";
static const char* KEY_TZ_OFF = "tz_off_h";

namespace lt::config {

void init_default(AppConfig* cfg) {
    memset(cfg, 0, sizeof(AppConfig));
    strncpy(cfg->wifi_ssid, "myssid", sizeof(cfg->wifi_ssid) - 1);
    strncpy(cfg->wifi_pass, "mypass", sizeof(cfg->wifi_pass) - 1);
    strncpy(cfg->server_url, "ws://192.168.1.10:8080/ws", sizeof(cfg->server_url) - 1);
    cfg->lcd_st7789 = 0;
    cfg->touch_cs = -1;
    cfg->touch_irq = -1;
    cfg->touch_miso = -1;
    cfg->configured = 0;
    cfg->brightness = 80;
    cfg->volume = 70;
    cfg->muted = 0;
    cfg->rot180 = 0;
    cfg->invert_color = 0;
    cfg->lcd_flip_x = 0;
    cfg->lcd_flip_y = 0;
    cfg->touch_flip_x = 0;
    cfg->touch_flip_y = 0;
    cfg->sleep_mute = 1;
    cfg->tz_offset_h = 7;
}

bool load(AppConfig* cfg) {
    init_default(cfg);
    nvs_handle_t handle;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READONLY, &handle);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "nvs_open failed: %d (%s)", err, esp_err_to_name(err));
        return false;
    }

    size_t length = sizeof(cfg->wifi_ssid);
    err = nvs_get_str(handle, KEY_WIFI_SSID, cfg->wifi_ssid, &length);
    if (err != ESP_OK) { nvs_close(handle); init_default(cfg); return false; }

    length = sizeof(cfg->wifi_pass);
    err = nvs_get_str(handle, KEY_WIFI_PASS, cfg->wifi_pass, &length);
    if (err != ESP_OK) { nvs_close(handle); init_default(cfg); return false; }

    length = sizeof(cfg->server_url);
    err = nvs_get_str(handle, KEY_SERVER_URL, cfg->server_url, &length);
    if (err != ESP_OK) { nvs_close(handle); init_default(cfg); return false; }

    nvs_get_u8(handle, KEY_LCD_ST7789, &cfg->lcd_st7789);
    nvs_get_i8(handle, KEY_TOUCH_CS, &cfg->touch_cs);
    nvs_get_i8(handle, KEY_TOUCH_IRQ, &cfg->touch_irq);
    nvs_get_i8(handle, KEY_TOUCH_MISO, &cfg->touch_miso);
    nvs_get_u8(handle, KEY_CONFIGURED, &cfg->configured);

    // Optional runtime settings (keep defaults if absent in old NVS)
    uint8_t u = 0;
    int8_t s = 0;
    if (nvs_get_u8(handle, KEY_BRIGHTNESS, &u) == ESP_OK) cfg->brightness = (u < 10) ? 10 : (u > 100 ? 100 : u);
    if (nvs_get_u8(handle, KEY_VOLUME, &u) == ESP_OK) cfg->volume = (u > 100) ? 100 : u;
    if (nvs_get_u8(handle, KEY_MUTED, &u) == ESP_OK) cfg->muted = u ? 1 : 0;
    if (nvs_get_u8(handle, KEY_ROT180, &u) == ESP_OK) cfg->rot180 = u ? 1 : 0;
    if (nvs_get_u8(handle, KEY_INVERT, &u) == ESP_OK) cfg->invert_color = u ? 1 : 0;
    if (nvs_get_u8(handle, KEY_LFLIP_X, &u) == ESP_OK) cfg->lcd_flip_x = u ? 1 : 0;
    if (nvs_get_u8(handle, KEY_LFLIP_Y, &u) == ESP_OK) cfg->lcd_flip_y = u ? 1 : 0;
    if (nvs_get_u8(handle, KEY_TFLIP_X, &u) == ESP_OK) cfg->touch_flip_x = u ? 1 : 0;
    if (nvs_get_u8(handle, KEY_TFLIP_Y, &u) == ESP_OK) cfg->touch_flip_y = u ? 1 : 0;
    if (nvs_get_u8(handle, KEY_SLEEP_MUTE, &u) == ESP_OK) cfg->sleep_mute = u ? 1 : 0;
    if (nvs_get_i8(handle, KEY_TZ_OFF, &s) == ESP_OK && s >= -12 && s <= 14) cfg->tz_offset_h = s;

    nvs_close(handle);
    ESP_LOGI(TAG, "Loaded config: ssid=%s, server=%s, cfg=%d, bl=%d, vol=%d, rot180=%d",
             cfg->wifi_ssid, cfg->server_url, cfg->configured, cfg->brightness, cfg->volume, cfg->rot180);
    return true;
}

bool save(const AppConfig* cfg) {
    nvs_handle_t handle;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_open for write failed: %d (%s)", err, esp_err_to_name(err));
        return false;
    }

    if (nvs_set_str(handle, KEY_WIFI_SSID, cfg->wifi_ssid) != ESP_OK ||
        nvs_set_str(handle, KEY_WIFI_PASS, cfg->wifi_pass) != ESP_OK ||
        nvs_set_str(handle, KEY_SERVER_URL, cfg->server_url) != ESP_OK ||
        nvs_set_u8(handle, KEY_LCD_ST7789, cfg->lcd_st7789) != ESP_OK ||
        nvs_set_i8(handle, KEY_TOUCH_CS, cfg->touch_cs) != ESP_OK ||
        nvs_set_i8(handle, KEY_TOUCH_IRQ, cfg->touch_irq) != ESP_OK ||
        nvs_set_i8(handle, KEY_TOUCH_MISO, cfg->touch_miso) != ESP_OK ||
        nvs_set_u8(handle, KEY_BRIGHTNESS, cfg->brightness) != ESP_OK ||
        nvs_set_u8(handle, KEY_VOLUME, cfg->volume) != ESP_OK ||
        nvs_set_u8(handle, KEY_MUTED, cfg->muted ? 1 : 0) != ESP_OK ||
        nvs_set_u8(handle, KEY_ROT180, cfg->rot180 ? 1 : 0) != ESP_OK ||
        nvs_set_u8(handle, KEY_INVERT, cfg->invert_color ? 1 : 0) != ESP_OK ||
        nvs_set_u8(handle, KEY_LFLIP_X, cfg->lcd_flip_x ? 1 : 0) != ESP_OK ||
        nvs_set_u8(handle, KEY_LFLIP_Y, cfg->lcd_flip_y ? 1 : 0) != ESP_OK ||
        nvs_set_u8(handle, KEY_TFLIP_X, cfg->touch_flip_x ? 1 : 0) != ESP_OK ||
        nvs_set_u8(handle, KEY_TFLIP_Y, cfg->touch_flip_y ? 1 : 0) != ESP_OK ||
        nvs_set_u8(handle, KEY_SLEEP_MUTE, cfg->sleep_mute ? 1 : 0) != ESP_OK ||
        nvs_set_i8(handle, KEY_TZ_OFF, cfg->tz_offset_h) != ESP_OK ||
        nvs_set_u8(handle, KEY_CONFIGURED, 1) != ESP_OK) {
        ESP_LOGE(TAG, "nvs_set failed");
        nvs_close(handle);
        return false;
    }

    err = nvs_commit(handle);
    nvs_close(handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_commit failed: %d (%s)", err, esp_err_to_name(err));
        return false;
    }
    ESP_LOGI(TAG, "Saved config to NVS");
    return true;
}

void force_ap_next_boot() {
    nvs_handle_t handle;
    if (nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle) != ESP_OK) return;
    nvs_set_u8(handle, KEY_CONFIGURED, 0);
    nvs_commit(handle);
    nvs_close(handle);
}

void clear() {
    nvs_handle_t handle;
    if (nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle) != ESP_OK) return;
    nvs_erase_all(handle);
    nvs_commit(handle);
    nvs_close(handle);
    ESP_LOGI(TAG, "Configuration cleared from NVS");
}

bool is_configured() {
    AppConfig cfg;
    if (!load(&cfg)) return false;
    return cfg.configured == 1;
}

}  // namespace lt::config
