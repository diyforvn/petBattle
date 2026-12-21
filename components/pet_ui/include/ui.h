#pragma once
#include <stdint.h>
#include <cJSON.h>
#include "pet_core.h"
namespace lt::ui {
struct Actions {
  void (*use_item)(int item_id);
  bool (*buy_item)(int item_id);                     // mua 1 cái; true nếu thành công
  void (*play)();
  void (*train)(int kind, int idx, int mult_x100);   // kind 0 = chỉ số (idx 0..5), 1 = skill (idx = slot)
  void (*battle)(const char* mode);                  // "pvp" | "training"
  void (*sleep_toggle)();
  void (*pick_egg)(int type);
  void (*warm_egg)();
  void (*pick_skill)(int slot);                      // trong trận
  void (*pick_pet)(int index);                      // chọn con ra trận (0-5)
  void (*select_pet_menu)();                        // mở menu chọn con
};
void init(const Actions& a, MultiPetSave* pets);
void init(const Actions& a, PetSave* pet);           // gọi sau lvgl_port_init, KHÔNG cần giữ khóa
void select_pet_menu();
void show_ap_mode();
// P (con trỏ truyền vào init) là BẢN SAO chỉ-đọc dành cho UI; chỉ được ghi dưới lvgl lock (refresh, hoặc callback UI).
void refresh(int64_t now, bool wifi, bool ws, const PetSave& snap);   // 1 lần/giây từ task game; KHÔNG được gọi khi đang giữ mutex game
void toast(const char* msg);
void battle_begin(int battle_id, int side, cJSON* info, const char* opp_name);
void battle_ask(const int pp[4]);
void battle_events(cJSON* events);
void battle_end(bool won, int xp, int coins);
bool in_battle();
}
