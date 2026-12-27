#include "skill_fx.h"
#include "pet_core.h"
#include <stdlib.h>
#include <string.h>

namespace lt::ui::skill_fx {

namespace {

constexpr int kLinePool = 28;
constexpr int kMaxPts = 8;
constexpr int kMaxSkills = 128;  // hỗ trợ đủ 106+ skill và mở rộng thêm

static lv_point_precise_t g_line_pts[kLinePool][kMaxPts];
static int g_line_idx = 0;
static FxFn g_registry[kMaxSkills] = {};
static bool g_inited = false;

static lv_point_precise_t* alloc_pts() {
  lv_point_precise_t* p = g_line_pts[g_line_idx];
  g_line_idx = (g_line_idx + 1) % kLinePool;
  return p;
}

static inline int clamp_i(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static inline int lerp_i(int a, int b, int num, int den) { return a + (b - a) * num / den; }

// Hệ số co giãn so với sân đấu tham chiếu 320x154 (tính theo phần trăm, kẹp an toàn 55%..220%).
static int scale_pct(int w, int h) {
  int sw = (w > 0 ? w : 320) * 100 / 320;
  int sh = (h > 0 ? h : 154) * 100 / 154;
  return clamp_i(sw < sh ? sw : sh, 55, 220);
}
static inline int sc(int v, int sp) {
  int r = v * sp / 100;
  if (v > 0 && r < 1) return 1;
  if (v < 0 && r > -1) return -1;
  return r;
}

static lv_obj_t* fx_box(lv_obj_t* par, int x, int y, int w, int h, uint32_t col, lv_opa_t opa, int radius) {
  lv_obj_t* o = lv_obj_create(par);
  lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_pad_all(o, 0, 0);
  lv_obj_set_style_border_width(o, 0, 0);
  lv_obj_set_pos(o, x, y);
  lv_obj_set_size(o, w, h);
  lv_obj_set_style_bg_color(o, lv_color_hex(col), 0);
  lv_obj_set_style_bg_opa(o, opa, 0);
  lv_obj_set_style_radius(o, radius, 0);
  return o;
}

static lv_obj_t* fx_ring(lv_obj_t* par, int cx, int cy, int sz, uint32_t col, int border_w = 3,
                         lv_opa_t fill_opa = LV_OPA_TRANSP, uint32_t fill_col = 0) {
  lv_obj_t* o = fx_box(par, cx - sz / 2, cy - sz / 2, sz, sz, fill_col ? fill_col : col, fill_opa, sz / 2);
  lv_obj_set_style_border_width(o, border_w, 0);
  lv_obj_set_style_border_color(o, lv_color_hex(col), 0);
  lv_obj_set_style_border_opa(o, LV_OPA_COVER, 0);
  return o;
}

static lv_obj_t* fx_line(lv_obj_t* par, const lv_point_precise_t* pts, uint32_t cnt, uint32_t col, int width,
                         bool rounded = true) {
  lv_obj_t* l = lv_line_create(par);
  lv_obj_remove_flag(l, LV_OBJ_FLAG_CLICKABLE);
  lv_line_set_points(l, pts, cnt);
  lv_obj_set_pos(l, 0, 0);
  lv_obj_set_style_line_color(l, lv_color_hex(col), 0);
  lv_obj_set_style_line_width(l, width, 0);
  lv_obj_set_style_line_rounded(l, rounded, 0);
  return l;
}

static lv_obj_t* fx_arc(lv_obj_t* par, int cx, int cy, int sz, uint32_t col, int width,
                        int start_deg, int end_deg, int rot_deg = 0) {
  lv_obj_t* a = lv_arc_create(par);
  lv_obj_remove_flag(a, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_pos(a, cx - sz / 2, cy - sz / 2);
  lv_obj_set_size(a, sz, sz);
  lv_arc_set_rotation(a, rot_deg);
  lv_arc_set_bg_angles(a, 0, 360);
  lv_arc_set_angles(a, start_deg, end_deg);
  lv_obj_remove_style(a, NULL, LV_PART_KNOB);
  lv_obj_set_style_arc_opa(a, LV_OPA_TRANSP, LV_PART_MAIN);
  lv_obj_set_style_arc_color(a, lv_color_hex(col), LV_PART_INDICATOR);
  lv_obj_set_style_arc_width(a, width, LV_PART_INDICATOR);
  lv_obj_set_style_arc_rounded(a, true, LV_PART_INDICATOR);
  return a;
}

static void a_move(lv_obj_t* o, int x1, int y1, int x2, int y2, uint32_t ms, uint32_t delay = 0) {
  lv_anim_t ax;
  lv_anim_init(&ax);
  lv_anim_set_var(&ax, o);
  lv_anim_set_values(&ax, x1, x2);
  lv_anim_set_duration(&ax, ms);
  lv_anim_set_delay(&ax, delay);
  lv_anim_set_path_cb(&ax, lv_anim_path_ease_out);
  lv_anim_set_exec_cb(&ax, [](void* v, int32_t val) { lv_obj_set_x((lv_obj_t*)v, val); });
  lv_anim_start(&ax);

  lv_anim_t ay;
  lv_anim_init(&ay);
  lv_anim_set_var(&ay, o);
  lv_anim_set_values(&ay, y1, y2);
  lv_anim_set_duration(&ay, ms);
  lv_anim_set_delay(&ay, delay);
  lv_anim_set_path_cb(&ay, lv_anim_path_ease_out);
  lv_anim_set_exec_cb(&ay, [](void* v, int32_t val) { lv_obj_set_y((lv_obj_t*)v, val); });
  lv_anim_start(&ay);
}

static void a_fade(lv_obj_t* o, int from_opa, int to_opa, uint32_t ms, uint32_t delay = 0) {
  lv_obj_set_style_opa(o, delay > 0 ? (lv_opa_t)clamp_i(from_opa, 0, 255) : (lv_opa_t)clamp_i(from_opa, 0, 255), 0);
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, o);
  lv_anim_set_values(&a, from_opa, to_opa);
  lv_anim_set_duration(&a, ms);
  lv_anim_set_delay(&a, delay);
  lv_anim_set_exec_cb(&a, [](void* v, int32_t val) {
    lv_obj_set_style_opa((lv_obj_t*)v, (lv_opa_t)clamp_i(val, 0, 255), 0);
  });
  lv_anim_start(&a);
}

static void a_fade_after(lv_obj_t* o, int from_opa, int to_opa, uint32_t ms, uint32_t delay) {
  lv_obj_set_style_opa(o, delay > 0 ? 0 : (lv_opa_t)clamp_i(from_opa, 0, 255), 0);
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, o);
  lv_anim_set_values(&a, from_opa, to_opa);
  lv_anim_set_duration(&a, ms);
  lv_anim_set_delay(&a, delay);
  lv_anim_set_exec_cb(&a, [](void* v, int32_t val) {
    lv_obj_set_style_opa((lv_obj_t*)v, (lv_opa_t)clamp_i(val, 0, 255), 0);
  });
  lv_anim_start(&a);
}

static void a_size_center(lv_obj_t* o, int cx, int cy, int from_sz, int to_sz, uint32_t ms, uint32_t delay = 0,
                          bool round_radius = true) {
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, o);
  lv_anim_set_values(&a, from_sz, to_sz);
  lv_anim_set_duration(&a, ms);
  lv_anim_set_delay(&a, delay);
  lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
  uintptr_t packed = ((uintptr_t)(cx & 0xFFFF) << 16) | (uintptr_t)(cy & 0xFFFF);
  lv_anim_set_user_data(&a, (void*)packed);
  if (round_radius) {
    lv_anim_set_custom_exec_cb(&a, [](lv_anim_t* an, int32_t val) {
      lv_obj_t* obj = (lv_obj_t*)an->var;
      uintptr_t p = (uintptr_t)lv_anim_get_user_data(an);
      int32_t px = (int16_t)(p >> 16);
      int32_t py = (int16_t)(p & 0xFFFF);
      lv_obj_set_size(obj, val, val);
      lv_obj_set_style_radius(obj, val / 2, 0);
      lv_obj_set_pos(obj, px - val / 2, py - val / 2);
    });
  } else {
    lv_anim_set_custom_exec_cb(&a, [](lv_anim_t* an, int32_t val) {
      lv_obj_t* obj = (lv_obj_t*)an->var;
      uintptr_t p = (uintptr_t)lv_anim_get_user_data(an);
      int32_t px = (int16_t)(p >> 16);
      int32_t py = (int16_t)(p & 0xFFFF);
      lv_obj_set_size(obj, val, val);
      lv_obj_set_pos(obj, px - val / 2, py - val / 2);
    });
  }
  lv_obj_set_pos(o, cx - from_sz / 2, cy - from_sz / 2);
  lv_obj_set_size(o, from_sz, from_sz);
  lv_anim_start(&a);
}

static void a_h_grow_up(lv_obj_t* o, int x, int base_y, int w, int from_h, int to_h, uint32_t ms, uint32_t delay = 0) {
  lv_obj_set_pos(o, x, base_y - from_h);
  lv_obj_set_size(o, w, from_h);
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, o);
  lv_anim_set_values(&a, from_h, to_h);
  lv_anim_set_duration(&a, ms);
  lv_anim_set_delay(&a, delay);
  lv_anim_set_user_data(&a, (void*)(intptr_t)base_y);
  lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
  lv_anim_set_custom_exec_cb(&a, [](lv_anim_t* an, int32_t val) {
    lv_obj_t* obj = (lv_obj_t*)an->var;
    int32_t by = (int32_t)(intptr_t)lv_anim_get_user_data(an);
    lv_obj_set_height(obj, val);
    lv_obj_set_y(obj, by - val);
  });
  lv_anim_start(&a);
}

static void a_rot(lv_obj_t* o, int from_deg, int to_deg, uint32_t ms, uint32_t delay = 0) {
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, o);
  lv_anim_set_values(&a, from_deg, to_deg);
  lv_anim_set_duration(&a, ms);
  lv_anim_set_delay(&a, delay);
  lv_anim_set_exec_cb(&a, [](void* v, int32_t val) { lv_arc_set_rotation((lv_obj_t*)v, val); });
  lv_anim_start(&a);
}

static void a_arc_expand(lv_obj_t* o, int cx, int cy, int from_sz, int to_sz, uint32_t ms, uint32_t delay = 0) {
  lv_obj_set_pos(o, cx - from_sz / 2, cy - from_sz / 2);
  lv_obj_set_size(o, from_sz, from_sz);
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, o);
  lv_anim_set_values(&a, from_sz, to_sz);
  lv_anim_set_duration(&a, ms);
  lv_anim_set_delay(&a, delay);
  uintptr_t packed = ((uintptr_t)(cx & 0xFFFF) << 16) | (uintptr_t)(cy & 0xFFFF);
  lv_anim_set_user_data(&a, (void*)packed);
  lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
  lv_anim_set_custom_exec_cb(&a, [](lv_anim_t* an, int32_t val) {
    lv_obj_t* obj = (lv_obj_t*)an->var;
    uintptr_t p = (uintptr_t)lv_anim_get_user_data(an);
    int32_t px = (int16_t)(p >> 16);
    int32_t py = (int16_t)(p & 0xFFFF);
    lv_obj_set_size(obj, val, val);
    lv_obj_set_pos(obj, px - val / 2, py - val / 2);
  });
  lv_anim_start(&a);
}

static void screen_flash(lv_obj_t* layer, int w, int h, uint32_t col, int opa, uint32_t ms) {
  lv_obj_t* f = fx_box(layer, 0, 0, w, h, col, opa, 0);
  a_fade(f, opa, 0, ms);
  lv_obj_delete_delayed(f, ms + 30);
}

static void shake_arena(lv_obj_t* arena, int amp, uint32_t repeats = 2) {
  if (!arena) return;
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, arena);
  lv_anim_set_values(&a, -amp, amp);
  lv_anim_set_duration(&a, 45);
  lv_anim_set_playback_duration(&a, 45);
  lv_anim_set_repeat_count(&a, repeats);
  lv_anim_set_exec_cb(&a, [](void* v, int32_t val) { lv_obj_set_x((lv_obj_t*)v, val); });
  lv_anim_set_completed_cb(&a, [](lv_anim_t* an) { lv_obj_set_x((lv_obj_t*)an->var, 0); });
  lv_anim_start(&a);
}

static void spawn_burst(lv_obj_t* layer, int cx, int cy, int count, int dist, int sz,
                        uint32_t col1, uint32_t col2, uint32_t ms, uint32_t delay = 0) {
  static const int8_t dx8[8] = {10, 7, 0, -7, -10, -7, 0, 7};
  static const int8_t dy8[8] = {0, 7, 10, 7, 0, -7, -10, -7};
  int n = clamp_i(count, 1, 8);
  for (int i = 0; i < n; i++) {
    int idx = (i * 8) / n;
    int tx = cx + dx8[idx] * dist / 10;
    int ty = cy + dy8[idx] * dist / 10;
    lv_obj_t* p = fx_box(layer, cx - sz / 2, cy - sz / 2, sz, sz, (i % 2) ? col2 : col1, 255, sz / 2);
    a_move(p, cx - sz / 2, cy - sz / 2, tx - sz / 2, ty - sz / 2, ms, delay);
    a_fade(p, 255, 0, ms, delay + 40);
    lv_obj_delete_delayed(p, delay + ms + 70);
  }
}

static void spawn_ring_pop(lv_obj_t* layer, int cx, int cy, int from_sz, int to_sz,
                           uint32_t col, int border_w, uint32_t ms, uint32_t delay = 0,
                           lv_opa_t fill_opa = LV_OPA_TRANSP) {
  lv_obj_t* r = fx_ring(layer, cx, cy, from_sz, col, border_w, fill_opa, col);
  a_size_center(r, cx, cy, from_sz, to_sz, ms, delay, true);
  a_fade(r, 255, 0, ms, delay + 20);
  lv_obj_delete_delayed(r, delay + ms + 50);
}

static void spawn_slash(lv_obj_t* layer, int x1, int y1, int x2, int y2,
                        uint32_t col, int width, uint32_t ms, uint32_t delay = 0) {
  lv_point_precise_t* pts = alloc_pts();
  pts[0] = {(lv_value_precise_t)x1, (lv_value_precise_t)y1};
  pts[1] = {(lv_value_precise_t)x2, (lv_value_precise_t)y2};
  lv_obj_t* l = fx_line(layer, pts, 2, col, width, true);
  a_fade_after(l, 255, 0, ms, delay);
  lv_obj_delete_delayed(l, delay + ms + 50);
}

static void spawn_zigzag(lv_obj_t* layer, int x1, int y1, int x2, int y2,
                         int segs, int amp, uint32_t col, int width, uint32_t ms, uint32_t delay = 0) {
  int n = clamp_i(segs, 2, kMaxPts - 1);
  lv_point_precise_t* pts = alloc_pts();
  int ddx = x2 - x1;
  int ddy = y2 - y1;
  bool steep = abs(ddy) > abs(ddx);
  for (int i = 0; i <= n; i++) {
    int px = lerp_i(x1, x2, i, n);
    int py = lerp_i(y1, y2, i, n);
    if (i > 0 && i < n) {
      int j = (i % 2 == 0 ? 1 : -1) * amp;
      if (steep) px += j;
      else py += j;
    }
    pts[i] = {(lv_value_precise_t)px, (lv_value_precise_t)py};
  }
  lv_obj_t* l = fx_line(layer, pts, n + 1, col, width, true);
  a_fade_after(l, 255, 0, ms, delay);
  lv_obj_delete_delayed(l, delay + ms + 80);
}

static void spawn_projectile_stream(lv_obj_t* layer, int ax, int ay, int tx, int ty,
                                    int count, int sz, uint32_t col1, uint32_t col2,
                                    uint32_t flight_ms, uint32_t gap_ms) {
  for (int i = 0; i < count; i++) {
    int d = i * gap_ms;
    int s = sz - (i % 2) * 2;
    if (s < 4) s = 4;
    lv_obj_t* b = fx_box(layer, ax - s / 2, ay - s / 2, s, s, (i % 2) ? col2 : col1, 255, s / 2);
    a_move(b, ax - s / 2, ay - s / 2, tx - s / 2, ty - s / 2, flight_ms, d);
    a_fade(b, 255, 40, flight_ms / 2, d + flight_ms * 2 / 3);
    lv_obj_delete_delayed(b, d + flight_ms + 80);
  }
}

static void spawn_speed_lines(lv_obj_t* layer, int ax, int ay, int tx, int ty,
                              int count, int sp, uint32_t col, int width, uint32_t ms) {
  for (int i = 0; i < count; i++) {
    int off_y = (i - count / 2) * sc(14, sp);
    int sx = ax + (i % 2) * sc(10, sp);
    int sy = ay + off_y;
    int ex = tx - (i % 2) * sc(8, sp);
    int ey = ty + off_y / 2;
    spawn_slash(layer, sx, sy, ex, ey, col, width, ms, i * 35);
  }
}

static void spawn_rising_motes(lv_obj_t* layer, int cx, int cy, int count, int sz, int sp,
                               uint32_t col1, uint32_t col2, uint32_t ms) {
  for (int i = 0; i < count; i++) {
    int ox = (i - count / 2) * sc(14, sp) + ((i % 2) ? sc(4, sp) : -sc(4, sp));
    int oy = (i % 3) * sc(10, sp);
    lv_obj_t* m = fx_box(layer, cx + ox, cy + oy, sz, sz, (i % 2) ? col2 : col1, 240, sz / 2);
    a_move(m, cx + ox, cy + oy, cx + ox + ((i % 2) ? sc(6, sp) : -sc(6, sp)), cy + oy - sc(42, sp), ms, i * 50);
    a_fade(m, 240, 0, ms, i * 50 + 60);
    lv_obj_delete_delayed(m, i * 50 + ms + 90);
  }
}

static void spawn_cross_plus(lv_obj_t* layer, int cx, int cy, int arm, int thick, uint32_t col, uint32_t ms, uint32_t delay = 0) {
  lv_obj_t* h = fx_box(layer, cx - arm, cy - thick / 2, arm * 2, thick, col, 255, thick / 2);
  lv_obj_t* v = fx_box(layer, cx - thick / 2, cy - arm, thick, arm * 2, col, 255, thick / 2);
  a_fade_after(h, 255, 0, ms, delay);
  a_fade_after(v, 255, 0, ms, delay);
  a_move(h, cx - arm, cy - thick / 2, cx - arm, cy - thick / 2 - arm, ms, delay);
  a_move(v, cx - thick / 2, cy - arm, cx - thick / 2, cy - arm * 2, ms, delay);
  lv_obj_delete_delayed(h, delay + ms + 50);
  lv_obj_delete_delayed(v, delay + ms + 50);
}

// =========================================================================
// 35 HIỆU ỨNG ĐẶC TRƯNG CHO TỪNG SKILL (ID 0..34)
// =========================================================================

static void fx_00_struggle(const Ctx& c) {  // Vùng Vẫy: chém chữ X + tia va chạm
  int sp = scale_pct(c.w, c.h);
  spawn_slash(c.layer, c.tx - sc(22, sp), c.ty - sc(18, sp), c.tx + sc(22, sp), c.ty + sc(18, sp), 0xe8e8f0, sc(4, sp), 200, 0);
  spawn_slash(c.layer, c.tx + sc(22, sp), c.ty - sc(18, sp), c.tx - sc(22, sp), c.ty + sc(18, sp), 0xffffff, sc(3, sp), 200, 50);
  spawn_burst(c.layer, c.tx, c.ty, 5, sc(28, sp), sc(7, sp), 0xd8d8e8, 0xffb878, 260, 40);
}

static void fx_01_tackle(const Ctx& c) {  // Húc: vệt tốc độ + sóng nổ
  int sp = scale_pct(c.w, c.h);
  spawn_speed_lines(c.layer, c.ax, c.ay, c.tx, c.ty, 3, sp, 0xffffff, sc(3, sp), 220);
  spawn_ring_pop(c.layer, c.tx, c.ty, sc(16, sp), sc(68, sp), 0xfff0b0, sc(4, sp), 260, 100);
  spawn_burst(c.layer, c.tx, c.ty, 6, sc(36, sp), sc(8, sp), 0xffffff, 0xffd86a, 260, 100);
}

static void fx_02_growl(const Ctx& c) {  // Gầm Gừ: 2 cung sóng âm phát hướng tới mục tiêu
  int sp = scale_pct(c.w, c.h);
  int base_rot = c.is_enemy ? 150 : -30;
  for (int i = 0; i < 3; i++) {
    lv_obj_t* arc = fx_arc(c.layer, c.ax, c.ay, sc(32 + i * 24, sp), i == 1 ? 0xffd86a : 0xff8a3a, sc(3, sp), 0, 110, base_rot);
    a_arc_expand(arc, c.ax, c.ay, sc(28, sp), sc(92 + i * 16, sp), 320, i * 65);
    a_fade_after(arc, 255, 0, 240, i * 65 + 90);
    lv_obj_delete_delayed(arc, i * 65 + 360);
  }
}

static void fx_03_recover(const Ctx& c) {  // Hồi Sức: dấu cộng hồi máu + vòng ngọc bích
  int sp = scale_pct(c.w, c.h);
  spawn_ring_pop(c.layer, c.ax, c.ay, sc(22, sp), sc(86, sp), 0x6ee7a0, sc(3, sp), 360, 0, 40);
  spawn_cross_plus(c.layer, c.ax, c.ay, sc(14, sp), sc(5, sp), 0x9bffc0, 380, 40);
  spawn_rising_motes(c.layer, c.ax, c.ay + sc(16, sp), 6, sc(8, sp), sp, 0x6ee7a0, 0xffffff, 420);
}

static void fx_04_focus(const Ctx& c) {  // Tập Trung: 2 vòng thu tâm + tia sáng chữ thập
  int sp = scale_pct(c.w, c.h);
  spawn_ring_pop(c.layer, c.ax, c.ay, sc(88, sp), sc(18, sp), 0x6ee7ff, sc(4, sp), 300, 0);
  spawn_ring_pop(c.layer, c.ax, c.ay, sc(64, sp), sc(14, sp), 0xffd86a, sc(3, sp), 280, 80);
  spawn_slash(c.layer, c.ax - sc(26, sp), c.ay, c.ax + sc(26, sp), c.ay, 0xffffff, sc(2, sp), 220, 120);
  spawn_slash(c.layer, c.ax, c.ay - sc(26, sp), c.ax, c.ay + sc(26, sp), 0x6ee7ff, sc(2, sp), 220, 120);
}

static void fx_05_fire_claw(const Ctx& c) {  // Cào Lửa: 3 vết cào song song rực lửa
  int sp = scale_pct(c.w, c.h);
  for (int i = 0; i < 3; i++) {
    int off = (i - 1) * sc(14, sp);
    spawn_slash(c.layer, c.tx - sc(26, sp) + off / 2, c.ty - sc(26, sp) + off,
                c.tx + sc(26, sp) + off / 2, c.ty + sc(20, sp) + off,
                i == 1 ? 0xffea60 : 0xff4a1a, sc(i == 1 ? 5 : 4, sp), 240, i * 45);
  }
  spawn_burst(c.layer, c.tx, c.ty, 5, sc(28, sp), sc(7, sp), 0xff6a1a, 0xffd83a, 260, 80);
}

static void fx_06_heat_roar(const Ctx& c) {  // Gầm Nhiệt: vòng nhiệt cam + tàn lửa bốc mạnh
  int sp = scale_pct(c.w, c.h);
  spawn_ring_pop(c.layer, c.ax, c.ay, sc(18, sp), sc(96, sp), 0xff4a1a, sc(4, sp), 340, 0, 50);
  spawn_ring_pop(c.layer, c.ax, c.ay, sc(14, sp), sc(70, sp), 0xffd83a, sc(3, sp), 300, 85);
  spawn_rising_motes(c.layer, c.ax, c.ay + sc(16, sp), 7, sc(10, sp), sp, 0xff5a1a, 0xffea55, 420);
}

static void fx_07_blaze_dash(const Ctx& c) {  // Lao Hỏa: sao chổi lửa lao thẳng + bùng nổ
  int sp = scale_pct(c.w, c.h);
  spawn_projectile_stream(c.layer, c.ax, c.ay, c.tx, c.ty, 5, sc(18, sp), 0xff4a1a, 0xffd83a, 240, 35);
  spawn_ring_pop(c.layer, c.tx, c.ty, sc(14, sp), sc(78, sp), 0xff6a1a, sc(4, sp), 280, 190, 90);
  spawn_burst(c.layer, c.tx, c.ty, 6, sc(42, sp), sc(9, sp), 0xff3a1a, 0xffe050, 260, 190);
}

static void fx_08_fox_fire(const Ctx& c) {  // Hồ Ly Hỏa: 3 đốm lửa ma 3 màu bay lượn
  int sp = scale_pct(c.w, c.h);
  for (int i = 0; i < 3; i++) {
    int oy = (i - 1) * sc(20, sp);
    int sz = sc(14 + (i == 1 ? 4 : 0), sp);
    uint32_t col = i == 0 ? 0xff5a1a : (i == 1 ? 0xffea55 : 0xff60a8);
    lv_obj_t* f = fx_box(c.layer, c.ax - sz / 2, c.ay + oy - sz / 2, sz, sz, col, 245, sz / 2);
    lv_obj_set_style_border_width(f, 2, 0);
    lv_obj_set_style_border_color(f, lv_color_hex(0xffffff), 0);
    a_move(f, c.ax - sz / 2, c.ay + oy - sz / 2,
           c.tx - sz / 2 + (i - 1) * sc(10, sp), c.ty - sz / 2 + (i - 1) * sc(6, sp), 290, i * 65);
    a_fade_after(f, 255, 0, 120, i * 65 + 240);
    lv_obj_delete_delayed(f, i * 65 + 390);
  }
  spawn_burst(c.layer, c.tx, c.ty, 6, sc(36, sp), sc(8, sp), 0xff7a2a, 0xffe055, 260, 210);
}

static void fx_09_pyro_nova(const Ctx& c) {  // Pyro Nova: siêu tân tinh 3 tầng + flash + rung mạnh
  int sp = scale_pct(c.w, c.h);
  screen_flash(c.layer, c.w, c.h, 0xff5a1a, 145, 200);
  spawn_ring_pop(c.layer, c.tx, c.ty, sc(14, sp), sc(130, sp), 0xff3a1a, sc(6, sp), 380, 0, 95);
  spawn_ring_pop(c.layer, c.tx, c.ty, sc(12, sp), sc(94, sp), 0xffa020, sc(5, sp), 340, 60, 110);
  spawn_ring_pop(c.layer, c.tx, c.ty, sc(10, sp), sc(58, sp), 0xfff080, sc(4, sp), 280, 120, 140);
  spawn_burst(c.layer, c.tx, c.ty, 8, sc(62, sp), sc(12, sp), 0xff4a1a, 0xffee66, 360, 40);
  shake_arena(c.arena, sc(6, sp), 3);
}

static void fx_10_water_jet(const Ctx& c) {  // Tia Nước: chùm tia bắn liên tiếp + bắn bọt
  int sp = scale_pct(c.w, c.h);
  spawn_projectile_stream(c.layer, c.ax, c.ay, c.tx, c.ty, 6, sc(12, sp), 0x3aa0ff, 0x9ce0ff, 220, 28);
  spawn_burst(c.layer, c.tx, c.ty, 5, sc(30, sp), sc(7, sp), 0x3aa0ff, 0xffffff, 240, 170);
}

static void fx_11_bubble_veil(const Ctx& c) {  // Màng Bọt: 6 bong bóng khiên bảo vệ quanh người đánh
  int sp = scale_pct(c.w, c.h);
  static const int8_t ox[6] = {-28, 28, -22, 22, 0, 0};
  static const int8_t oy[6] = {-14, -14, 16, 16, -26, 22};
  for (int i = 0; i < 6; i++) {
    int bx = c.ax + sc(ox[i], sp), by = c.ay + sc(oy[i], sp);
    lv_obj_t* b = fx_ring(c.layer, bx, by, sc(10, sp), 0x7ad8ff, 2, 115, 0x3aa0ff);
    a_size_center(b, bx, by, sc(10, sp), sc(26 + (i % 2) * 8, sp), 340, i * 35, true);
    a_fade_after(b, 220, 0, 320, i * 35 + 80);
    lv_obj_delete_delayed(b, i * 35 + 450);
  }
}

static void fx_12_wave_lash(const Ctx& c) {  // Quật Sóng: 2 cung sóng kép quét ngang
  int sp = scale_pct(c.w, c.h);
  lv_obj_t* w1 = fx_arc(c.layer, c.tx, c.ty, sc(78, sp), 0x2a88ff, sc(8, sp), 190, 350, c.is_enemy ? 10 : -10);
  a_rot(w1, c.is_enemy ? 40 : -40, c.is_enemy ? -60 : 60, 280, 0);
  a_fade_after(w1, 255, 0, 240, 90);
  lv_obj_delete_delayed(w1, 380);
  lv_obj_t* w2 = fx_arc(c.layer, c.tx, c.ty, sc(62, sp), 0xb8f0ff, sc(4, sp), 200, 340, c.is_enemy ? 20 : -20);
  a_rot(w2, c.is_enemy ? 30 : -30, c.is_enemy ? -70 : 70, 280, 40);
  a_fade_after(w2, 240, 0, 220, 110);
  lv_obj_delete_delayed(w2, 390);
  spawn_burst(c.layer, c.tx, c.ty, 6, sc(36, sp), sc(7, sp), 0x4ab0ff, 0xffffff, 260, 80);
}

static void fx_13_rising_tide(const Ctx& c) {  // Triều Dâng: cột nước dựng đứng từ đáy sân đấu
  int sp = scale_pct(c.w, c.h);
  int cw = sc(60, sp);
  lv_obj_t* col = fx_box(c.layer, c.tx - cw / 2, c.h - 6, cw, 4, 0x2486ff, 195, sc(10, sp));
  lv_obj_set_style_border_width(col, 2, 0);
  lv_obj_set_style_border_color(col, lv_color_hex(0xa8ecff), 0);
  a_h_grow_up(col, c.tx - cw / 2, c.h - 2, cw, sc(8, sp), c.h - sc(18, sp), 260, 0);
  a_fade_after(col, 210, 0, 220, 220);
  lv_obj_delete_delayed(col, 480);
  spawn_rising_motes(c.layer, c.tx, c.ty + sc(26, sp), 7, sc(9, sp), sp, 0x7ad8ff, 0xffffff, 380);
}

static void fx_14_tsunami(const Ctx& c) {  // Sóng Thần: 3 tầng sóng quét toàn màn hình
  int sp = scale_pct(c.w, c.h);
  screen_flash(c.layer, c.w, c.h, 0x1a78ff, 115, 200);
  int wave_max_w = sc(96, sp);
  int start_x = c.is_enemy ? c.w : -wave_max_w;
  int end_x = c.is_enemy ? -wave_max_w : c.w;
  for (int i = 0; i < 3; i++) {
    int hh = c.h - sc(32 + i * 18, sp);
    if (hh < 40) hh = c.h * 2 / 3;
    int ww = sc(96 - i * 14, sp);
    uint32_t col = i == 0 ? 0x1a68d8 : (i == 1 ? 0x3aa8ff : 0xc8f4ff);
    lv_obj_t* wave = fx_box(c.layer, start_x, c.h - hh, ww, hh, col, 195 - i * 25, sc(22, sp));
    a_move(wave, start_x, c.h - hh, end_x, c.h - hh, 420, i * 45);
    lv_obj_delete_delayed(wave, i * 45 + 460);
  }
  spawn_burst(c.layer, c.tx, c.ty, 8, sc(52, sp), sc(9, sp), 0x60c8ff, 0xffffff, 340, 130);
  shake_arena(c.arena, sc(5, sp), 3);
}

static void fx_15_vine_whip(const Ctx& c) {  // Roi Dây: 2 dây leo quất chéo
  int sp = scale_pct(c.w, c.h);
  spawn_zigzag(c.layer, c.ax, c.ay + sc(10, sp), c.tx + sc(10, sp), c.ty - sc(14, sp), 4, sc(10, sp), 0x38a84a, sc(5, sp), 260, 0);
  spawn_zigzag(c.layer, c.ax, c.ay - sc(6, sp), c.tx - sc(10, sp), c.ty + sc(16, sp), 4, sc(10, sp), 0x6ee77a, sc(4, sp), 260, 70);
  spawn_burst(c.layer, c.tx, c.ty, 5, sc(26, sp), sc(6, sp), 0x4cc45a, 0xa8ff88, 250, 90);
}

static void fx_16_sleep_spore(const Ctx& c) {  // Phấn Ngủ: mây phấn vàng/tím lơ lửng
  int sp = scale_pct(c.w, c.h);
  for (int i = 0; i < 7; i++) {
    int oy = (i % 3 - 1) * sc(18, sp);
    int sz = sc(7 + (i % 2) * 3, sp);
    uint32_t col = (i % 2) ? 0xc090ff : 0xffe866;
    lv_obj_t* p = fx_box(c.layer, c.ax - sz / 2, c.ay + oy, sz, sz, col, 235, sz / 2);
    a_move(p, c.ax - sz / 2, c.ay + oy,
           c.tx - sc(22, sp) + i * sc(8, sp), c.ty + sc(18, sp) - (i % 3) * sc(10, sp), 400, i * 45);
    a_fade_after(p, 235, 0, 200, i * 45 + 240);
    lv_obj_delete_delayed(p, i * 45 + 470);
  }
}

static void fx_17_leaf_blade(const Ctx& c) {  // Lưỡi Lá: 4 lưỡi lá xanh bay nhanh + vết chém
  int sp = scale_pct(c.w, c.h);
  for (int i = 0; i < 4; i++) {
    int oy = (i - 1) * sc(16, sp) - sc(8, sp);
    int lw = sc(18, sp), lh = sc(7, sp);
    lv_obj_t* leaf = fx_box(c.layer, c.ax - lw / 2, c.ay + oy, lw, lh, (i % 2) ? 0x6ee7a0 : 0x2ec45a, 255, lh / 2);
    a_move(leaf, c.ax - lw / 2, c.ay + oy, c.tx - lw / 2 + (i % 2) * sc(12, sp), c.ty + oy / 2, 220, i * 40);
    a_fade_after(leaf, 255, 0, 100, i * 40 + 180);
    lv_obj_delete_delayed(leaf, i * 40 + 310);
  }
  spawn_slash(c.layer, c.tx - sc(20, sp), c.ty - sc(14, sp), c.tx + sc(20, sp), c.ty + sc(14, sp), 0x88ffb0, sc(3, sp), 200, 140);
}

static void fx_18_sap_drain(const Ctx& c) {  // Hút Nhựa: năng lượng chảy ngược từ địch về mình
  int sp = scale_pct(c.w, c.h);
  spawn_projectile_stream(c.layer, c.tx, c.ty, c.ax, c.ay, 6, sc(11, sp), 0x6ee7a0, 0xd8ff78, 300, 40);
  spawn_ring_pop(c.layer, c.ax, c.ay, sc(18, sp), sc(70, sp), 0x6ee7a0, sc(3, sp), 320, 220, 45);
}

static void fx_19_ancient_tree(const Ctx& c) {  // Đại Thụ Giáng: thân & tán cây rơi từ trời
  int sp = scale_pct(c.w, c.h);
  int tw = sc(28, sp), th = sc(78, sp);
  int cw = sc(76, sp), ch = sc(48, sp);
  lv_obj_t* trunk = fx_box(c.layer, c.tx - tw / 2, -th, tw, th, 0x7a4e28, 250, 4);
  lv_obj_t* crown = fx_box(c.layer, c.tx - cw / 2, -th - ch / 2, cw, ch, 0x2ea84a, 250, ch / 2);
  lv_obj_set_style_border_width(crown, 3, 0);
  lv_obj_set_style_border_color(crown, lv_color_hex(0x7ee78a), 0);
  a_move(trunk, c.tx - tw / 2, -th, c.tx - tw / 2, c.ty - th / 2, 210, 0);
  a_move(crown, c.tx - cw / 2, -th - ch / 2, c.tx - cw / 2, c.ty - th / 2 - ch / 2, 210, 0);
  a_fade_after(trunk, 250, 0, 220, 260);
  a_fade_after(crown, 250, 0, 220, 260);
  lv_obj_delete_delayed(trunk, 510);
  lv_obj_delete_delayed(crown, 510);
  spawn_ring_pop(c.layer, c.tx, c.ty + sc(16, sp), sc(16, sp), sc(108, sp), 0x6ee77a, sc(4, sp), 320, 200);
  spawn_burst(c.layer, c.tx, c.ty + sc(10, sp), 8, sc(48, sp), sc(9, sp), 0x4cc45a, 0x9b6e3a, 300, 200);
  shake_arena(c.arena, sc(6, sp), 3);
}

static void fx_20_static_quill(const Ctx& c) {  // Gai Tĩnh Điện: vòng gai + 2 tia chéo
  int sp = scale_pct(c.w, c.h);
  spawn_ring_pop(c.layer, c.tx, c.ty, sc(16, sp), sc(68, sp), 0xffd83a, sc(3, sp), 250, 0);
  spawn_zigzag(c.layer, c.tx - sc(26, sp), c.ty - sc(24, sp), c.tx + sc(26, sp), c.ty + sc(24, sp), 4, sc(8, sp), 0xfff070, sc(3, sp), 200, 20);
  spawn_zigzag(c.layer, c.tx + sc(26, sp), c.ty - sc(22, sp), c.tx - sc(26, sp), c.ty + sc(22, sp), 4, sc(8, sp), 0xffffff, sc(2, sp), 200, 60);
}

static void fx_21_charge(const Ctx& c) {  // Tích Điện: vòng thu tâm + tia sét chữ thập
  int sp = scale_pct(c.w, c.h);
  spawn_ring_pop(c.layer, c.ax, c.ay, sc(84, sp), sc(20, sp), 0xffd83a, sc(4, sp), 300, 0);
  spawn_zigzag(c.layer, c.ax - sc(30, sp), c.ay, c.ax + sc(30, sp), c.ay, 4, sc(12, sp), 0xffee55, sc(2, sp), 240, 60);
  spawn_zigzag(c.layer, c.ax, c.ay - sc(30, sp), c.ax, c.ay + sc(30, sp), 4, sc(12, sp), 0xffffff, sc(2, sp), 240, 90);
}

static void fx_22_lightning(const Ctx& c) {  // Tia Sét: sét nối thẳng 2 linh thú + flash
  int sp = scale_pct(c.w, c.h);
  screen_flash(c.layer, c.w, c.h, 0xfff29a, 85, 120);
  spawn_zigzag(c.layer, c.ax, c.ay, c.tx, c.ty, 6, sc(13, sp), 0xffd83a, sc(5, sp), 240, 0);
  spawn_zigzag(c.layer, c.ax, c.ay, c.tx, c.ty, 6, sc(8, sp), 0xffffff, sc(2, sp), 200, 20);
  spawn_burst(c.layer, c.tx, c.ty, 6, sc(36, sp), sc(7, sp), 0xffea44, 0xffffff, 240, 60);
}

static void fx_23_spike_rain(const Ctx& c) {  // Mưa Gai: 6 mũi gai điện rơi từ đỉnh màn hình
  int sp = scale_pct(c.w, c.h);
  for (int i = 0; i < 6; i++) {
    int sx = c.tx - sc(36, sp) + i * sc(14, sp);
    int ex = c.tx - sc(26, sp) + i * sc(10, sp);
    spawn_slash(c.layer, sx, 2, ex, c.ty + sc(10, sp), (i % 2) ? 0xffffff : 0xffd83a, sc(3, sp), 180, i * 45);
  }
  spawn_ring_pop(c.layer, c.tx, c.ty, sc(16, sp), sc(70, sp), 0xffea55, sc(3, sp), 280, 140);
}

static void fx_24_thunder_pillar(const Ctx& c) {  // Lôi Trụ: cột sét khổng lồ giáng thẳng
  int sp = scale_pct(c.w, c.h);
  screen_flash(c.layer, c.w, c.h, 0xfff5aa, 155, 190);
  int pw = sc(28, sp);
  lv_obj_t* pillar = fx_box(c.layer, c.tx - pw / 2, 0, pw, clamp_i(c.ty + sc(32, sp), 20, c.h), 0xfff49a, 210, 6);
  a_fade_after(pillar, 220, 0, 300, 90);
  lv_obj_delete_delayed(pillar, 420);
  spawn_zigzag(c.layer, c.tx, 0, c.tx, clamp_i(c.ty + sc(24, sp), 20, c.h), 7, sc(16, sp), 0xffd83a, sc(6, sp), 300, 0);
  spawn_zigzag(c.layer, c.tx, 0, c.tx, clamp_i(c.ty + sc(24, sp), 20, c.h), 7, sc(9, sp), 0xffffff, sc(3, sp), 260, 20);
  spawn_ring_pop(c.layer, c.tx, c.ty + sc(12, sp), sc(18, sp), sc(114, sp), 0xffd83a, sc(4, sp), 340, 40);
  spawn_burst(c.layer, c.tx, c.ty, 8, sc(56, sp), sc(9, sp), 0xffea3a, 0xffffff, 320, 40);
  shake_arena(c.arena, sc(6, sp), 3);
}

static void fx_25_rock_throw(const Ctx& c) {  // Ném Đá: 2 tảng đá bay tới + mảnh vụn
  int sp = scale_pct(c.w, c.h);
  int rw = sc(18, sp), rh = sc(16, sp);
  for (int i = 0; i < 2; i++) {
    int oy = i * sc(14, sp) - sc(7, sp);
    lv_obj_t* r = fx_box(c.layer, c.ax - rw / 2, c.ay + oy, rw, rh, i ? 0x9b7444 : 0x7c603e, 255, sc(5, sp));
    lv_obj_set_style_border_width(r, 2, 0);
    lv_obj_set_style_border_color(r, lv_color_hex(0xd0b080), 0);
    a_move(r, c.ax - rw / 2, c.ay + oy, c.tx - rw / 2 + i * sc(8, sp), c.ty - rh / 2, 250, i * 65);
    a_fade_after(r, 255, 0, 100, i * 65 + 220);
    lv_obj_delete_delayed(r, i * 65 + 350);
  }
  spawn_burst(c.layer, c.tx, c.ty, 6, sc(34, sp), sc(8, sp), 0xb98a4e, 0x7c603e, 280, 190);
}

static void fx_26_curl_up(const Ctx& c) {  // Cuộn Tròn: 2 giáp đá xoay quanh người đánh
  int sp = scale_pct(c.w, c.h);
  lv_obj_t* a1 = fx_arc(c.layer, c.ax, c.ay, sc(74, sp), 0xc8a060, sc(6, sp), 0, 140, 0);
  lv_obj_t* a2 = fx_arc(c.layer, c.ax, c.ay, sc(74, sp), 0x8a643a, sc(6, sp), 180, 320, 0);
  a_rot(a1, 0, 320, 380, 0);
  a_rot(a2, 0, 320, 380, 0);
  a_fade_after(a1, 255, 0, 180, 220);
  a_fade_after(a2, 255, 0, 180, 220);
  lv_obj_delete_delayed(a1, 430);
  lv_obj_delete_delayed(a2, 430);
}

static void fx_27_stomp(const Ctx& c) {  // Dậm Đất: chấn động + đất đá hất tung
  int sp = scale_pct(c.w, c.h);
  spawn_ring_pop(c.layer, c.tx, c.ty + sc(24, sp), sc(18, sp), sc(96, sp), 0xb98a4e, sc(5, sp), 320, 0);
  spawn_rising_motes(c.layer, c.tx, c.ty + sc(24, sp), 6, sc(10, sp), sp, 0x8a643a, 0xd4b078, 360);
  shake_arena(c.arena, sc(5, sp), 2);
}

static void fx_28_hone_scales(const Ctx& c) {  // Mài Vảy: ánh kim lóe chữ X + vòng sáng thép
  int sp = scale_pct(c.w, c.h);
  spawn_slash(c.layer, c.ax - sc(24, sp), c.ay - sc(20, sp), c.ax + sc(24, sp), c.ay + sc(20, sp), 0xd8e0e8, sc(3, sp), 220, 0);
  spawn_slash(c.layer, c.ax + sc(24, sp), c.ay - sc(16, sp), c.ax - sc(24, sp), c.ay + sc(20, sp), 0xffd86a, sc(3, sp), 220, 70);
  spawn_ring_pop(c.layer, c.ax, c.ay, sc(24, sp), sc(68, sp), 0xb9c8d8, sc(2, sp), 280, 60);
}

static void fx_29_earthquake(const Ctx& c) {  // Địa Chấn: vết nứt ngang toàn sân + rung mạnh
  int sp = scale_pct(c.w, c.h);
  screen_flash(c.layer, c.w, c.h, 0xb98a4e, 95, 160);
  int gy = clamp_i(c.ty + sc(24, sp), c.h / 2, c.h - 10);
  spawn_zigzag(c.layer, sc(16, sp), gy, c.w - sc(16, sp), gy, 7, sc(9, sp), 0x5c3e1c, sc(5, sp), 380, 0);
  spawn_zigzag(c.layer, sc(36, sp), gy - 3, c.w - sc(36, sp), gy - 3, 7, sc(6, sp), 0xe8c888, sc(2, sp), 340, 20);
  spawn_ring_pop(c.layer, c.tx, c.ty + sc(16, sp), sc(20, sp), sc(122, sp), 0xc89a58, sc(5, sp), 360, 40);
  spawn_burst(c.layer, c.tx, c.ty + sc(12, sp), 8, sc(56, sp), sc(11, sp), 0x8a643a, 0xd4b078, 360, 40);
  shake_arena(c.arena, sc(7, sp), 4);
}

static void fx_30_wind_peck(const Ctx& c) {  // Mổ Gió: 3 nhát mổ gió nhanh
  int sp = scale_pct(c.w, c.h);
  int dx = (c.tx >= c.ax) ? 1 : -1;
  for (int i = 0; i < 3; i++) {
    int oy = (i - 1) * sc(14, sp);
    spawn_slash(c.layer, c.tx - dx * sc(28, sp), c.ty + oy - sc(6, sp),
                c.tx + dx * sc(24, sp), c.ty + oy + sc(6, sp),
                i == 1 ? 0xffffff : 0x9be0d8, sc(3, sp), 200, i * 40);
  }
}

static void fx_31_tailwind(const Ctx& c) {  // Gió Thuận: 4 luồng khí lướt qua người đánh
  int sp = scale_pct(c.w, c.h);
  int dx = (c.tx >= c.ax) ? 1 : -1;
  for (int i = 0; i < 4; i++) {
    int y = c.ay - sc(24, sp) + i * sc(16, sp);
    spawn_slash(c.layer, c.ax - dx * sc(42, sp), y, c.ax + dx * sc(48, sp), y - sc(6, sp),
                (i % 2) ? 0xffffff : 0x9be0d8, sc(3, sp), 260, i * 45);
  }
  spawn_ring_pop(c.layer, c.ax, c.ay, sc(22, sp), sc(72, sp), 0x9be0d8, sc(2, sp), 300, 50);
}

static void fx_32_gale_wings(const Ctx& c) {  // Cánh Gió: đôi cánh cung gió mở rộng
  int sp = scale_pct(c.w, c.h);
  lv_obj_t* w1 = fx_arc(c.layer, c.tx, c.ty, sc(82, sp), 0x9be0d8, sc(6, sp), 120, 260, c.is_enemy ? 180 : 0);
  lv_obj_t* w2 = fx_arc(c.layer, c.tx, c.ty, sc(82, sp), 0xffffff, sc(4, sp), 300, 80, c.is_enemy ? 180 : 0);
  a_arc_expand(w1, c.tx, c.ty, sc(24, sp), sc(92, sp), 280, 0);
  a_arc_expand(w2, c.tx, c.ty, sc(24, sp), sc(92, sp), 280, 50);
  a_fade_after(w1, 255, 0, 220, 120);
  a_fade_after(w2, 255, 0, 220, 160);
  lv_obj_delete_delayed(w1, 380);
  lv_obj_delete_delayed(w2, 410);
}

static void fx_33_quick_dash(const Ctx& c) {  // Lao Nhanh: vệt tốc độ + chém sắc
  int sp = scale_pct(c.w, c.h);
  spawn_speed_lines(c.layer, c.ax, c.ay, c.tx, c.ty, 4, sp, 0xc8fff8, sc(3, sp), 180);
  spawn_slash(c.layer, c.tx - sc(22, sp), c.ty - sc(22, sp), c.tx + sc(22, sp), c.ty + sc(22, sp), 0xffffff, sc(4, sp), 180, 80);
  spawn_ring_pop(c.layer, c.tx, c.ty, sc(12, sp), sc(58, sp), 0x9be0d8, sc(3, sp), 220, 80);
}

static void fx_34_tempest(const Ctx& c) {  // Bão Táp: lốc xoáy 3 vòng + mảnh gió + rung
  int sp = scale_pct(c.w, c.h);
  screen_flash(c.layer, c.w, c.h, 0xb8fff8, 105, 180);
  for (int i = 0; i < 3; i++) {
    int sz = sc(54 + i * 24, sp);
    lv_obj_t* sw = fx_arc(c.layer, c.tx, c.ty, sz, (i % 2) ? 0xffffff : 0x7ae8dc, sc(5 - i, sp), 0, 240, i * 110);
    a_rot(sw, i * 110, i * 110 + 420, 400, i * 30);
    a_fade_after(sw, 245, 0, 200, i * 30 + 220);
    lv_obj_delete_delayed(sw, i * 30 + 450);
  }
  spawn_burst(c.layer, c.tx, c.ty, 8, sc(54, sp), sc(8, sp), 0x9be0d8, 0xffffff, 340, 60);
  shake_arena(c.arena, sc(5, sp), 3);
}

static void fx_default(const Ctx& c) {
  int sp = scale_pct(c.w, c.h);
  spawn_ring_pop(c.layer, c.tx, c.ty, sc(16, sp), sc(66, sp), 0xffffff, sc(3, sp), 260, 0);
  spawn_burst(c.layer, c.tx, c.ty, 5, sc(32, sp), sc(7, sp), 0xffd86a, 0xffffff, 260, 0);
}

static void ensure_init() {
  if (g_inited) return;
  g_inited = true;
  g_registry[0]  = fx_00_struggle;
  g_registry[1]  = fx_01_tackle;
  g_registry[2]  = fx_02_growl;
  g_registry[3]  = fx_03_recover;
  g_registry[4]  = fx_04_focus;
  g_registry[5]  = fx_05_fire_claw;
  g_registry[6]  = fx_06_heat_roar;
  g_registry[7]  = fx_07_blaze_dash;
  g_registry[8]  = fx_08_fox_fire;
  g_registry[9]  = fx_09_pyro_nova;
  g_registry[10] = fx_10_water_jet;
  g_registry[11] = fx_11_bubble_veil;
  g_registry[12] = fx_12_wave_lash;
  g_registry[13] = fx_13_rising_tide;
  g_registry[14] = fx_14_tsunami;
  g_registry[15] = fx_15_vine_whip;
  g_registry[16] = fx_16_sleep_spore;
  g_registry[17] = fx_17_leaf_blade;
  g_registry[18] = fx_18_sap_drain;
  g_registry[19] = fx_19_ancient_tree;
  g_registry[20] = fx_20_static_quill;
  g_registry[21] = fx_21_charge;
  g_registry[22] = fx_22_lightning;
  g_registry[23] = fx_23_spike_rain;
  g_registry[24] = fx_24_thunder_pillar;
  g_registry[25] = fx_25_rock_throw;
  g_registry[26] = fx_26_curl_up;
  g_registry[27] = fx_27_stomp;
  g_registry[28] = fx_28_hone_scales;
  g_registry[29] = fx_29_earthquake;
  g_registry[30] = fx_30_wind_peck;
  g_registry[31] = fx_31_tailwind;
  g_registry[32] = fx_32_gale_wings;
  g_registry[33] = fx_33_quick_dash;
  g_registry[34] = fx_34_tempest;
}

}  // namespace

bool register_effect(int skill_id, FxFn fn) {
  ensure_init();
  if (skill_id < 0 || skill_id >= kMaxSkills || !fn) return false;
  g_registry[skill_id] = fn;
  return true;
}

void reset() { g_line_idx = 0; }

void play(const Ctx& ctx, int skill_id) {
  if (!ctx.layer) return;
  ensure_init();
  FxFn fn = (skill_id >= 0 && skill_id < kMaxSkills) ? g_registry[skill_id] : nullptr;
  if (!fn) {
    // Fallback theo hệ cho các skill thần thú mới (ID 35..106)
    const SkillDef* sk = skill_def(skill_id);
    if (sk) {
      static const FxFn kTypePhys[6]   = {fx_07_blaze_dash, fx_12_wave_lash, fx_17_leaf_blade, fx_23_spike_rain, fx_27_stomp, fx_33_quick_dash};
      static const FxFn kTypeMagic[6]  = {fx_09_pyro_nova,  fx_14_tsunami,   fx_19_ancient_tree, fx_24_thunder_pillar, fx_29_earthquake, fx_34_tempest};
      static const FxFn kTypeStatus[6] = {fx_06_heat_roar,  fx_11_bubble_veil, fx_16_sleep_spore, fx_21_charge, fx_26_curl_up, fx_31_tailwind};
      if (sk->type < 6) fn = (sk->cat == 2) ? kTypeStatus[sk->type] : (sk->cat == 1) ? kTypeMagic[sk->type] : kTypePhys[sk->type];
    }
  }
  if (fn) fn(ctx);
  else fx_default(ctx);
}

void play_heal(lv_obj_t* layer, int w, int h, int cx, int cy) {
  if (!layer) return;
  int sp = scale_pct(w, h);
  spawn_ring_pop(layer, cx, cy, sc(24, sp), sc(88, sp), 0x6ee7a0, sc(3, sp), 380, 0, 40);
  spawn_rising_motes(layer, cx, cy + sc(18, sp), 6, sc(9, sp), sp, 0x6ee7a0, 0xffffff, 420);
}

void play_stat(lv_obj_t* layer, int w, int h, int cx, int cy, bool up) {
  if (!layer) return;
  int sp = scale_pct(w, h);
  uint32_t c1 = up ? 0x6ee7ff : 0xff9a3a;
  uint32_t c2 = up ? 0xffffff : 0xff4a4a;
  if (up) {
    spawn_ring_pop(layer, cx, cy + sc(10, sp), sc(66, sp), sc(26, sp), c1, sc(3, sp), 300, 0);
    spawn_rising_motes(layer, cx, cy + sc(20, sp), 5, sc(7, sp), sp, c1, c2, 360);
  } else {
    spawn_ring_pop(layer, cx, cy - sc(8, sp), sc(22, sp), sc(72, sp), c1, sc(3, sp), 300, 0);
    for (int i = 0; i < 4; i++) {
      int ox = (i - 1) * sc(16, sp) - sc(8, sp);
      lv_obj_t* m = fx_box(layer, cx + ox, cy - sc(28, sp), sc(7, sp), sc(10, sp), (i % 2) ? c2 : c1, 240, 2);
      a_move(m, cx + ox, cy - sc(28, sp), cx + ox, cy + sc(18, sp), 340, i * 40);
      a_fade_after(m, 240, 0, 320, i * 40 + 40);
      lv_obj_delete_delayed(m, i * 40 + 400);
    }
  }
}

void play_status(lv_obj_t* layer, int w, int h, int cx, int cy, const char* status) {
  if (!layer || !status) return;
  int sp = scale_pct(w, h);
  if (!strcmp(status, "burn")) {
    play_burn_dot(layer, w, h, cx, cy);
  } else if (!strcmp(status, "paralysis")) {
    spawn_zigzag(layer, cx - sc(26, sp), cy - sc(28, sp), cx + sc(22, sp), cy + sc(20, sp), 4, sc(9, sp), 0xffea55, sc(3, sp), 240, 0);
    spawn_zigzag(layer, cx + sc(24, sp), cy - sc(22, sp), cx - sc(20, sp), cy + sc(24, sp), 4, sc(8, sp), 0xffffff, sc(2, sp), 240, 60);
  } else if (!strcmp(status, "sleep")) {
    for (int i = 0; i < 3; i++) {
      int sz = sc(10 + i * 4, sp);
      lv_obj_t* z = fx_ring(layer, cx + sc(10 + i * 8, sp), cy - sc(10 + i * 12, sp), sz, 0xa8c8ff, 2, 90, 0x6a8dff);
      a_move(z, cx + sc(10 + i * 6, sp), cy - sc(6 + i * 8, sp), cx + sc(24 + i * 8, sp), cy - sc(30 + i * 10, sp), 420, i * 80);
      a_fade_after(z, 220, 0, 400, i * 80 + 40);
      lv_obj_delete_delayed(z, i * 80 + 500);
    }
  }
}

void play_burn_dot(lv_obj_t* layer, int w, int h, int cx, int cy) {
  if (!layer) return;
  int sp = scale_pct(w, h);
  spawn_rising_motes(layer, cx, cy + sc(14, sp), 5, sc(10, sp), sp, 0xff5a1a, 0xffd83a, 380);
  spawn_ring_pop(layer, cx, cy, sc(24, sp), sc(62, sp), 0xff6a2a, sc(2, sp), 300, 0, 35);
}

void play_impact(lv_obj_t* layer, lv_obj_t* arena, int w, int h, int cx, int cy, bool crit, bool super_eff) {
  if (!layer) return;
  int sp = scale_pct(w, h);
  uint32_t col = crit ? 0xffd83a : (super_eff ? 0x6ee7a0 : 0xffffff);
  spawn_ring_pop(layer, cx, cy, sc(12, sp), sc(crit ? 78 : 52, sp), col, sc(crit ? 4 : 3, sp), 240, 0, crit ? 60 : LV_OPA_TRANSP);
  spawn_burst(layer, cx, cy, crit ? 8 : 5, sc(crit ? 46 : 30, sp), sc(crit ? 8 : 6, sp), col, 0xff7a3a, 260, 0);
  if (crit) {
    screen_flash(layer, w, h, 0xffea88, 110, 140);
    shake_arena(arena, sc(5, sp), 2);
  } else if (super_eff) {
    shake_arena(arena, sc(3, sp), 1);
  }
}

}  // namespace lt::ui::skill_fx
