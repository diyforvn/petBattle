#pragma once
#include <stdint.h>
#include "config.h"

namespace lt::config {

// Khởi động chế độ AP và HTTP server cho cấu hình
// Trả về true nếu đã khởi động AP mode thành công
bool start_ap_mode(const char* ap_ssid, const char* ap_password);

// Dừng AP mode
void stop_ap_mode();

// Kiểm tra AP mode đang chạy
bool is_ap_mode_active();

// Cập nhật cấu hình từ HTTP request
// Trả về true nếu config đã được lưu
bool update_config_from_http(const char* ssid, const char* pass, const char* server_url);

// Yêu cầu reboot board
void request_reboot();

}  // namespace lt::config
