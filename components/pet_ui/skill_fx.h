#pragma once
#include <stdint.h>
#include <lvgl.h>

namespace lt::ui::skill_fx {

struct Ctx {
  lv_obj_t* layer;      // overlay container over sprites, under HUD/console
  lv_obj_t* arena;      // bt.root (for subtle screen shake)
  int w, h;             // kích thước thực của lớp fx_layer (tự co giãn theo LCD)
  int ax, ay;           // tâm linh thú tấn công
  int tx, ty;           // tâm mục tiêu
  bool is_enemy;        // true nếu đối thủ tấn công (sc == 1)
};

// Hàm vẽ hiệu ứng cho 1 skill; dễ mở rộng bằng register_effect().
using FxFn = void (*)(const Ctx& ctx);

// Đăng ký hoặc ghi đè hiệu ứng cho 1 skill_id bất kỳ mà không cần sửa switch-case.
bool register_effect(int skill_id, FxFn fn);

// Reset transient pool state when opening/closing a battle.
void reset();

// Play visual effect for skill_id (0 = Struggle / Vùng Vẫy, 1..34 = all skills, hoặc skill custom đã đăng ký).
// Must be called while holding lvgl_port_lock.
void play(const Ctx& ctx, int skill_id);

// Extra feedback effects tied to battle events (must hold lvgl_port_lock).
void play_impact(lv_obj_t* layer, lv_obj_t* arena, int w, int h, int cx, int cy, bool crit, bool super_eff);
void play_heal(lv_obj_t* layer, int w, int h, int cx, int cy);
void play_stat(lv_obj_t* layer, int w, int h, int cx, int cy, bool up);
void play_status(lv_obj_t* layer, int w, int h, int cx, int cy, const char* status);
void play_burn_dot(lv_obj_t* layer, int w, int h, int cx, int cy);

}  // namespace lt::ui::skill_fx
