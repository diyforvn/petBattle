#pragma once
#include <stdint.h>
#include <cJSON.h>
#include "pet_core.h"
#include "config.h"

namespace lt::ui {

struct Actions {
  void (*use_item)(int item_id);
  bool (*buy_item)(int item_id);                     // mua 1 cái; true nếu thành công
  void (*play)();
  void (*train)(int kind, int idx, int mult_x100);   // kind 0 = chỉ số (idx 0..5), 1 = skill (idx = slot)
  void (*battle)(const char* mode);                  // "pvp" | "training" | "p2p"
  void (*sleep_toggle)();
  void (*pick_egg)(int type);
  void (*knock_egg)();                               // gõ trứng để nứt nhanh
  void (*pick_skill)(int slot);                      // trong trận (0..3=skill, -1=Vùng Vẫy, -2=Đánh thường +30 SP)
  int (*auto_pick_slot)(const int pp[4], int my_sp); // gợi ý đòn tự đấu (từ AI Q-Learning)
  void (*pick_pet)(int index);                       // chọn con ra trận / nuôi (0-5)
  void (*delete_pet)(int index);                     // xoá/thả thú trong slot 0-5
  void (*admin_spawn)(int slot, int species_id, int lvl); // nhánh admin: tạo thẳng thú không cần ấp
  void (*select_pet_menu)();                         // mở menu chọn con
  void (*pet_touch)();                               // vuốt ve / chạm vào thú khi đã nở
  void (*p2p_cancel)();                              // hủy dò tìm P2P LAN
  void (*battle_rematch)();                          // đấu lại sau trận (server hoặc P2P)
  void (*battle_switch_pet)();                       // đổi linh thú khác ra đấu sau trận
  void (*battle_leave)();                            // rời sàn đấu về màn hình chính
  const config::AppConfig* (*get_config)();          // lấy cấu hình board hiện tại
  void (*save_config)(const config::AppConfig& cfg, bool reboot); // lưu NVS & áp dụng ngay (tuỳ chọn reboot)
  void (*enter_ap_mode)();                           // đánh dấu AP next boot & restart
  void (*reboot_device)();                           // lưu game & khởi động lại
  void (*get_sys_info)(char* buf, size_t cap);       // thông tin IP/RSSI/Heap/PSRAM/Uptime
};

void init(const Actions& a, MultiPetSave* pets);
void select_pet_menu();
void show_ap_mode();
void refresh(int64_t now, bool wifi, bool ws, const PetSave& snap);
void toast(const char* msg);
void notify_action_anim(const char* pose, int duration_ms = 1400);  // "eat", "happy", "bath", "win"
void show_hatch_result(const PetSave& p);
void show_p2p_overlay(bool visible, const char* msg);
void update_p2p_status(const char* msg);

// Battle UI (hỗ trợ cả Server lẫn LAN P2P)
void battle_begin(int battle_id, int side, cJSON* info, const char* opp_name, bool is_p2p = false);
void battle_ask(const int pp[4], int my_sp = 100, int opp_sp = 100);
void set_auto_battle(bool on);
bool is_auto_battle();
void battle_events(cJSON* events);
void battle_end(bool won, int xp, int coins, bool is_p2p = false);
void battle_close();
void battle_peer_note(const char* msg);
bool in_battle();
bool in_post_battle();
void set_picking_for_rematch(bool on);

}  // namespace lt::ui
