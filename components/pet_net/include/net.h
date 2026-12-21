#pragma once
#include <stddef.h>
namespace lt::net {
using MsgCb = void (*)(const char* json, int len);   // chạy trong task websocket: chỉ đẩy việc sang task game/UI
using ConnCb = void (*)();                           // gọi khi WS vừa kết nối (gửi hello ở đây)
void start(const char* ssid, const char* pass, const char* url, MsgCb on_msg, ConnCb on_connect);
bool wifi_up();
bool ws_up();
bool time_valid();                                   // SNTP đã đồng bộ
const char* device_id();                             // ID thiết bị duy nhất theo MAC
bool send_json(const char* json);
bool send_hello(const char* pet_json_or_null);
bool send_queue(const char* mode, const char* pet_json, bool allow_bot);
bool send_action(int battle, int slot);
}
