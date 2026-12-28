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
    // ---- Runtime Board Settings (chỉnh trực tiếp trên LCD, không cần nạp lại FW) ----
    uint8_t brightness;       // 10..100 (%)
    uint8_t volume;           // 0..100 (%)
    uint8_t muted;            // 1 = tắt tiếng
    uint8_t rot180;           // 1 = xoay màn hình 180 độ (đảo cả cảm ứng)
    uint8_t invert_color;     // 1 = đảo màu LCD
    uint8_t lcd_flip_x;       // 1 = lật gương LCD trục X
    uint8_t lcd_flip_y;       // 1 = lật gương LCD trục Y
    uint8_t touch_flip_x;     // 1 = lật cảm ứng trục X
    uint8_t touch_flip_y;     // 1 = lật cảm ứng trục Y
    uint8_t sleep_mute;       // 1 = tự tắt tiếng khi thú ngủ
    int8_t tz_offset_h;       // múi giờ UTC (-12..+14, mặc định +7)
};

// Khởi tạo cấu hình mặc định
void init_default(AppConfig* cfg);

// Load cấu hình từ NVS
bool load(AppConfig* cfg);

// Save cấu hình đến NVS
bool save(const AppConfig* cfg);

// Xóa cấu hình
void clear();

// Đặt lại cờ configured=0 (để lần boot sau vào AP mode mà không xoá WiFi cũ)
void force_ap_next_boot();

// Kiểm tra đã cấu hình chưa
bool is_configured();

}  // namespace lt::config
