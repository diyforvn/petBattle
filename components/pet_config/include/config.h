#pragma once
#include <stdint.h>
#include <stddef.h>

namespace lt::config {

// Cấu hình được lưu trong NVS
struct AppConfig {
    char wifi_ssid[33];      // SSID (max 32 + null)
    char wifi_pass[65];      // Password (max 64 + null)
    char server_url[65];     // URL server (max 64 + null)
    uint8_t lcd_st7789;       // 1 = ST7789, 0 = ILI9341
    int8_t touch_cs;          // Touch CS pin
    int8_t touch_irq;         // Touch IRQ pin
    int8_t touch_miso;        // Touch MISO pin
    uint8_t configured;       // 1 = đã cấu hình, 0 = chưa
};

// Khởi tạo cấu hình mặc định
void init_default(AppConfig* cfg);

// Load cấu hình từ NVS
bool load(AppConfig* cfg);

// Save cấu hình đến NVS
bool save(const AppConfig* cfg);

// Xóa cấu hình
void clear();

// Kiểm tra đã cấu hình chưa
bool is_configured();

}  // namespace lt::config
