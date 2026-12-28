#pragma once
// Ghép đấu LAN trực tiếp không qua server (UDP broadcast/unicast trên cùng mạng WiFi).
// Chỉ cần chọn chế độ "Đấu P2P LAN" trên cả 2 board là máy tự quét & ghép đấu (không cần nhấn nút BOOT).
#include <stdint.h>
#include "battle_engine.h"

namespace lt::p2p {

enum class State : uint8_t { Idle, Seeking, Handshake, InBattle, PostBattle };

struct Callbacks {
  // Được gọi từ task p2p (UI tự khóa LVGL, không giữ mutex game khi gọi UI)
  void (*on_state)(State st, const char* msg);
  void (*on_match_found)(int battle_id, int side, const char* info_json, const char* opp_name);
  void (*on_turn_request)(const int pp[4], int my_sp, int opp_sp);
  void (*on_turn_result)(const char* events_json);
  void (*on_battle_end)(bool won, int xp, int coins, bool is_p2p);
  void (*on_peer_status)(const char* msg);
};

void start(const Callbacks& cb);
void stop_search();
State state();
bool active();                  // true nếu đang dò / đang đấu / đang chờ rematch
bool in_battle();
int current_battle_id();
int my_side();

// Bắt đầu hoặc hủy chế độ dò tìm đối thủ LAN (gắn với nút BOOT & menu Đấu P2P)
void toggle_seek(const BattlePetData& my_pet);
void start_seek(const BattlePetData& my_pet);
void cancel();

// Trong trận P2P
void send_action(int slot);
int get_my_sp();
int auto_pick(const int8_t q_table[12][4]); // dùng AI trên Host (Guest chọn nhanh từ pp/sp)
int ai_state();

// Sau trận P2P: Đấu lại (hoặc đổi sang linh thú khác rồi sẵn sàng đấu lại)
void request_rematch(const BattlePetData& my_pet);
void leave_session();

}  // namespace lt::p2p
