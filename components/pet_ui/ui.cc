// Giao diện LVGL 9 tự thích ứng mọi kích cỡ LCD (lấy W/H từ lt::hal::screen_w/h). Mọi hàm public tự giữ lvgl_port_lock.
#include "ui.h"
#include "assets.h"
#include "audio.h"
#include "board.h"
#include "skill_fx.h"
#include "pet_core.h"
#include "battle_engine.h"
#include <cJSON.h>
#include <deque>
#include <stdio.h>
#include <string.h>
#include <esp_lvgl_port.h>
#include <esp_timer.h>

using namespace lt;

#ifdef LT_HAS_VI_FONT
LV_FONT_DECLARE(lt_font_vi_14);
#define LT_FONT (&lt_font_vi_14)
#else
#define LT_FONT (&lv_font_montserrat_14)
#endif

namespace lt::ui {

static const char* kLineNames[6] = {"Lửa", "Nước", "Mộc", "Điện", "Đất", "Gió"};
static const char* kNatureNames[7] = {
  "Hiền lành (Cân bằng)",
  "Dũng cảm (+ATK -SPD)",
  "Điềm tĩnh (+MAG -ATK)",
  "Nhanh nhẹn (+SPD -DEF)",
  "Kiên định (+DEF -SPD)",
  "Tinh anh (+MAG -RES)",
  "Bình thản (+RES -MAG)"
};
static const char* kStatNames[6] = {"HP", "ATK", "DEF", "MAG", "RES", "SPD"};
static const uint32_t kTypeColors[7] = {0xff7a2f, 0x3aa0ff, 0x4cc45a, 0xffd83a, 0xb98a4e, 0x9be0d8, 0xc8c8d0};
static lv_obj_t* g_kb = nullptr;
static int g_dex_type = -1;
static bool g_dex_admin = false;
static int g_admin_slot = 0;
static int g_admin_lvl = 0;  // 0 = auto theo stage

static Actions A;
static MultiPetSave* MP = nullptr;
static PetSave* P = nullptr;

// Main screen widgets
static lv_obj_t *scr = nullptr, *bgA = nullptr, *bgB = nullptr;
static lv_obj_t *shadow_obj = nullptr, *aura_obj = nullptr, *pet_img = nullptr, *pet_hit = nullptr;
static lv_obj_t *lbl_name = nullptr, *lbl_coin = nullptr, *lbl_info_pill = nullptr, *lbl_info = nullptr;
static lv_obj_t *fx_lbl = nullptr, *bars[5] = {};
static lv_obj_t *menu = nullptr, *menu_lbls[6] = {}, *toast_pill = nullptr, *toast_lbl = nullptr;
static lv_obj_t *egg_panel = nullptr, *egg_bar = nullptr, *egg_btn = nullptr, *egg_hint = nullptr;
static lv_obj_t *ovl = nullptr, *p2p_ovl = nullptr, *p2p_lbl = nullptr, *p2p_ring = nullptr;
static lv_timer_t *toast_timer = nullptr, *fx_timer = nullptr, *p2p_anim_timer = nullptr;

static char cur_bg[16] = "", cur_pose[16] = "";
static int cur_species = -1;
static int cur_phase = -1;
static int cur_active_idx = -99;
static int64_t g_action_anim_until_ms = 0;
static char g_action_pose[16] = "";
static int g_W = 320, g_H = 240;
static int g_hud_h = 38, g_menu_h = 48, g_stage_h = 154;
static int g_pet_scale = 448, g_egg_scale = 384;
static int g_base_pet_x = 104, g_base_pet_y = 56;
static int g_egg_x = 112, g_egg_y = 54;
static int g_blink_tick = 0;
static bool g_picking_for_rematch = false;

static inline int clamp_ui(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static inline int sx(int v) { return v * g_W / 320; }
static inline int sy(int v) { return v * g_H / 240; }

static void update_layout_metrics() {
  g_W = hal::screen_w() > 0 ? hal::screen_w() : 320;
  g_H = hal::screen_h() > 0 ? hal::screen_h() : 240;
  g_hud_h = clamp_ui(sy(38), 30, 46);
  g_menu_h = clamp_ui(sy(48), 36, 56);
  g_stage_h = g_H - g_hud_h - g_menu_h;
  if (g_stage_h < 80) g_stage_h = 80;

  int max_pet_px = (g_W * 48) / 100;
  int by_stage = (g_stage_h * 74) / 100;
  int pet_px = clamp_ui(by_stage < max_pet_px ? by_stage : max_pet_px, 64, 148);
  g_pet_scale = pet_px * 256 / 64;

  int egg_px = clamp_ui(pet_px * 84 / 100, 56, 128);
  g_egg_scale = egg_px * 256 / 64;

  g_base_pet_x = (g_W - pet_px) / 2;
  g_base_pet_y = g_hud_h + (g_stage_h - pet_px) / 2 - clamp_ui(sy(4), 0, 8);
  g_egg_x = (g_W - egg_px) / 2;
  g_egg_y = g_hud_h + clamp_ui((g_stage_h - 38 - egg_px) / 2, 2, 20);
}

static void fit_bg_image(lv_obj_t* img) {
  if (!img) return;
  lv_obj_set_pos(img, 0, 0);
  lv_obj_set_size(img, g_W, g_H);
  lv_image_set_pivot(img, 0, 0);
  lv_image_set_scale_x(img, (uint32_t)(g_W * 256 / 320));
  lv_image_set_scale_y(img, (uint32_t)(g_H * 256 / 240));
}

// Battle widgets
struct Battle {
  bool on = false;
  bool post = false;
  bool is_p2p = false;
  bool auto_on = false;
  int id = 0, side = 0;
  int species[2] = {1, 1}, max_hp[2] = {100, 100}, cur_hp[2] = {100, 100}, cur_sp[2] = {20, 20};
  int arena_h = 154, console_h = 86;
  int spr_scale[2] = {384, 352};
  int spr_px[2] = {96, 88};
  int base_x[2] = {28, 200}, base_y[2] = {58, 16};
  lv_obj_t *root = nullptr, *fx_layer = nullptr, *shadow[2] = {}, *img[2] = {};
  lv_obj_t *hud[2] = {}, *hp[2] = {}, *sp_bar[2] = {}, *hp_txt[2] = {}, *nm[2] = {}, *st[2] = {};
  lv_obj_t *console = nullptr, *log = nullptr, *skills[5] = {}, *flt[2] = {}, *auto_btn = nullptr, *auto_lbl = nullptr;
  lv_obj_t *end_box = nullptr, *peer_note = nullptr;
  lv_timer_t* t = nullptr;
  lv_timer_t* auto_t = nullptr;
  int pending_pp[4] = {0, 0, 0, 0};
  int pending_sp = 0;
  bool pending_end = false;
  bool end_won = false;
  int end_xp = 0, end_coins = 0;
};
static Battle bt;
struct Ev { char e[12]; int side, a, b, c; char s[16]; };
static std::deque<Ev> evq;

static int64_t now_ms() { return esp_timer_get_time() / 1000; }

// ---------- Widget helpers (KHÔNG BAO GIỜ có nền trắng mặc định từ theme LVGL!) ----------
static lv_obj_t* mk(lv_obj_t* par, int x, int y, int w, int h) {
  lv_obj_t* o = lv_obj_create(par);
  lv_obj_set_pos(o, x, y);
  lv_obj_set_size(o, w, h);
  lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_pad_all(o, 0, 0);
  lv_obj_set_style_radius(o, 0, 0);
  lv_obj_set_style_border_width(o, 0, 0);
  lv_obj_set_style_bg_opa(o, LV_OPA_TRANSP, 0);  // QUAN TRỌNG: tránh hình chữ nhật trắng mặc định
  return o;
}

static lv_obj_t* box(lv_obj_t* par, int x, int y, int w, int h, uint32_t bg, lv_opa_t opa = LV_OPA_COVER, int radius = 0) {
  lv_obj_t* o = mk(par, x, y, w, h);
  lv_obj_set_style_bg_color(o, lv_color_hex(bg), 0);
  lv_obj_set_style_bg_opa(o, opa, 0);
  lv_obj_set_style_radius(o, radius, 0);
  return o;
}

static lv_obj_t* label(lv_obj_t* par, int x, int y, const char* t, uint32_t col = 0xffffff) {
  lv_obj_t* l = lv_label_create(par);
  lv_obj_set_pos(l, x, y);
  lv_label_set_text(l, t);
  lv_obj_set_style_text_font(l, LT_FONT, 0);
  lv_obj_set_style_text_color(l, lv_color_hex(col), 0);
  return l;
}

static lv_obj_t* button(lv_obj_t* par, int x, int y, int w, int h, const char* t, lv_event_cb_t cb, void* ud,
                        uint32_t bg = 0x4a2d9c, uint32_t border = 0x9b80e8) {
  lv_obj_t* b = box(par, x, y, w, h, bg, LV_OPA_COVER, 6);
  lv_obj_set_style_border_width(b, 2, 0);
  lv_obj_set_style_border_color(b, lv_color_hex(border), 0);
  lv_obj_set_style_bg_color(b, lv_color_hex(0x6e4cd6), LV_STATE_PRESSED);
  lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, ud);
  lv_obj_t* l = label(b, 0, 0, t, 0xffffff);
  lv_obj_center(l);
  return b;
}

static const char* scene_for(int64_t now) {
  int64_t loc = now + (int64_t)bal::kUtcOffsetMin * 60;
  int mday = (int)((loc / 60) % 1440);
  if (mday < 0) mday += 1440;
  float hh = mday / 60.0f;
  return hh < 5 ? "bg_night" : hh < 8 ? "bg_dawn" : hh < 17 ? "bg_day" : hh < 19.5f ? "bg_dusk" : hh < 22 ? "bg_evening" : "bg_night";
}

static void set_pose(lv_obj_t* img, int species, const char* pose, int zoom256) {
  if (!img) return;
  const SpeciesDef* d = species_def(species);
  if (!d || d->line >= kLineCount) return;
  char n[40];
  snprintf(n, sizeof n, "%s_%d_%s", kLineKeys[d->line], d->stage, pose);
  const lv_image_dsc_t* s = assets::get(n);
  if (!s && strcmp(pose, "idle0") != 0) {
    snprintf(n, sizeof n, "%s_%d_idle0", kLineKeys[d->line], d->stage);
    s = assets::get(n);
  }
  if (s) {
    lv_image_set_src(img, s);
    lv_image_set_scale(img, zoom256);
    lv_obj_remove_flag(img, LV_OBJ_FLAG_HIDDEN);
  }
}

static void close_overlay() {
  if (ovl) {
    lv_obj_delete(ovl);
    ovl = nullptr;
    g_kb = nullptr;
  }
}

static lv_obj_t* open_overlay() {
  close_overlay();
  ovl = box(scr, 0, 0, g_W, g_H, 0x120c26, 238, 0);
  lv_obj_add_flag(ovl, LV_OBJ_FLAG_CLICKABLE);
  return ovl;
}

static lv_obj_t* back_btn(lv_obj_t* o) {
  return button(o, g_W - 60, 4, 54, 24, "Đóng", [](lv_event_t*) {
    audio::play(audio::Sfx::Tap);
    close_overlay();
  }, nullptr, 0x9c2d4a, 0xe87a98);
}

static PetSave* active_ptr() {
  if (MP) {
    if (MP->active_pet >= 0 && MP->active_pet < kMaxPets) return &MP->pets[MP->active_pet];
    return &MP->pets[0];
  }
  return P;
}

// ---------- Hiệu ứng animation mượt mà ----------
static void anim_y(lv_obj_t* o, int from, int to, uint32_t ms, uint32_t delay = 0) {
  if (!o) return;
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, o);
  lv_anim_set_values(&a, from, to);
  lv_anim_set_duration(&a, ms);
  lv_anim_set_delay(&a, delay);
  lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
  lv_anim_set_exec_cb(&a, [](void* obj, int32_t v) { lv_obj_set_y((lv_obj_t*)obj, v); });
  lv_anim_start(&a);
}

static void anim_x(lv_obj_t* o, int from, int to, uint32_t ms, uint32_t delay = 0) {
  if (!o) return;
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, o);
  lv_anim_set_values(&a, from, to);
  lv_anim_set_duration(&a, ms);
  lv_anim_set_delay(&a, delay);
  lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
  lv_anim_set_exec_cb(&a, [](void* obj, int32_t v) { lv_obj_set_x((lv_obj_t*)obj, v); });
  lv_anim_start(&a);
}

static void anim_hop(lv_obj_t* o, int base_y, int height, uint32_t ms = 220) {
  if (!o) return;
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, o);
  lv_anim_set_values(&a, base_y, base_y - height);
  lv_anim_set_duration(&a, ms / 2);
  lv_anim_set_playback_duration(&a, ms / 2);
  lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
  lv_anim_set_exec_cb(&a, [](void* obj, int32_t v) { lv_obj_set_y((lv_obj_t*)obj, v); });
  lv_anim_start(&a);
}

static void anim_shake_x(lv_obj_t* o, int base_x, int amp = 8) {
  if (!o) return;
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, o);
  lv_anim_set_values(&a, base_x - amp, base_x + amp);
  lv_anim_set_duration(&a, 65);
  lv_anim_set_playback_duration(&a, 65);
  lv_anim_set_repeat_count(&a, 2);
  lv_anim_set_user_data(&a, (void*)(intptr_t)base_x);
  lv_anim_set_exec_cb(&a, [](void* obj, int32_t v) { lv_obj_set_x((lv_obj_t*)obj, v); });
  lv_anim_set_completed_cb(&a, [](lv_anim_t* an) {
    lv_obj_set_x((lv_obj_t*)an->var, (int32_t)(intptr_t)lv_anim_get_user_data(an));
  });
  lv_anim_start(&a);
}

static void anim_flash_recolor(lv_obj_t* img, uint32_t color) {
  if (!img) return;
  lv_obj_set_style_image_recolor(img, lv_color_hex(color), 0);
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, img);
  lv_anim_set_values(&a, 200, 0);
  lv_anim_set_duration(&a, 260);
  lv_anim_set_exec_cb(&a, [](void* obj, int32_t v) {
    lv_obj_set_style_image_recolor_opa((lv_obj_t*)obj, (lv_opa_t)v, 0);
  });
  lv_anim_start(&a);
}

static void show_fx_float(const char* txt, uint32_t col, int x = 148, int y = 66) {
  if (!fx_lbl) return;
  lv_label_set_text(fx_lbl, txt);
  lv_obj_set_style_text_color(fx_lbl, lv_color_hex(col), 0);
  lv_obj_set_pos(fx_lbl, x, y);
  lv_obj_remove_flag(fx_lbl, LV_OBJ_FLAG_HIDDEN);
  lv_obj_set_style_opa(fx_lbl, 255, 0);
  anim_y(fx_lbl, y, y - 28, 700);
  if (fx_timer) { lv_timer_delete(fx_timer); fx_timer = nullptr; }
  fx_timer = lv_timer_create([](lv_timer_t* tm) {
    if (fx_lbl) lv_obj_add_flag(fx_lbl, LV_OBJ_FLAG_HIDDEN);
    fx_timer = nullptr;
    lv_timer_delete(tm);
  }, 750, nullptr);
}

// ---------- AP Mode UI ----------
void show_ap_mode() {
  lvgl_port_lock(0);
  update_layout_metrics();
  lv_obj_t* screen = lv_screen_active();
  lv_obj_clean(screen);
  lv_obj_set_style_bg_color(screen, lv_color_hex(0x120c26), 0);
  lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);

  int cw = g_W - 16, ch = g_H - 16;
  lv_obj_t* card = box(screen, 8, 8, cw, ch, 0x1f1542, LV_OPA_COVER, 12);
  lv_obj_set_style_border_width(card, 2, 0);
  lv_obj_set_style_border_color(card, lv_color_hex(0xffd86a), 0);

  auto line = [&](int pct_y, const char* txt, uint32_t col) {
    lv_obj_t* l = label(card, 0, 0, txt, col);
    lv_obj_align(l, LV_ALIGN_TOP_MID, 0, ch * pct_y / 100);
  };
  line(5,  "CẤU HÌNH WiFi", 0xffd86a);
  line(21, "1. Kết nối WiFi:", 0xc9bff0);
  line(33, "LinhThu_Config", 0xffffff);
  line(45, "MK: linhthu123", 0xc9bff0);
  line(60, "2. Mở trình duyệt:", 0xc9bff0);
  line(72, "http://192.168.4.1", 0x6ee7a0);
  line(85, "Lưu xong máy tự khởi động lại", 0x9a8fc8);
  lvgl_port_unlock();
}

// ---------- Mini-game huấn luyện ----------
struct Mini { int kind, idx; lv_obj_t* mark; int pos = 0, dir = 5, bar_w = 260; lv_timer_t* t = nullptr; };
static Mini* mini = nullptr;

static void minigame(int kind, int idx) {
  lv_obj_t* o = open_overlay();
  lv_obj_t* hdr = label(o, 0, 0, "Chạm khi vạch vào vùng XANH!", 0xffd86a);
  lv_obj_align(hdr, LV_ALIGN_TOP_MID, 0, g_H * 18 / 100);
  int bw = clamp_ui(g_W - 40, 160, 320);
  lv_obj_t* bar = box(o, (g_W - bw) / 2, g_H * 45 / 100, bw, 24, 0x3a2a70, LV_OPA_COVER, 6);
  int y_x = bw * 29 / 100, y_w = bw * 42 / 100;
  int g_x = bw * 42 / 100, g_w = bw * 16 / 100;
  box(bar, y_x, 0, y_w, 24, 0xc9a23a, LV_OPA_COVER, 4);
  box(bar, g_x, 0, g_w, 24, 0x4cc45a, LV_OPA_COVER, 2);
  int step = clamp_ui(bw / 52, 3, 7);
  mini = new Mini{kind, idx, box(bar, 0, -5, 6, 34, 0xffffff, LV_OPA_COVER, 3), 0, step, bw};
  mini->t = lv_timer_create([](lv_timer_t*) {
    if (!mini) return;
    mini->pos += mini->dir;
    if (mini->pos <= 0 || mini->pos >= mini->bar_w - 6) mini->dir = -mini->dir;
    lv_obj_set_x(mini->mark, mini->pos);
  }, 16, nullptr);
  lv_obj_add_event_cb(o, [](lv_event_t*) {
    if (!mini) return;
    int bw_now = mini->bar_w;
    int c = mini->pos + 3;
    int g1 = bw_now * 42 / 100, g2 = g1 + bw_now * 16 / 100;
    int y1 = bw_now * 29 / 100, y2 = y1 + bw_now * 42 / 100;
    int mult = (c >= g1 && c <= g2) ? 150 : (c >= y1 && c <= y2) ? 110 : 80;
    Mini m = *mini;
    lv_timer_delete(mini->t);
    delete mini;
    mini = nullptr;
    close_overlay();
    if (A.train) A.train(m.kind, m.idx, mult);
  }, LV_EVENT_CLICKED, nullptr);
}

static void train_menu() {
  audio::play(audio::Sfx::Tap);
  lv_obj_t* o = open_overlay();
  label(o, 8, 8, "Huấn luyện", 0xffd86a);
  back_btn(o);
  static const char* st[6] = {"Sinh lực", "Mãnh lực", "Giáp thạch", "Linh lực", "Kháng ma", "Tốc phong"};
  int gap = 4;
  int st_w = (g_W - 12 - gap * 2) / 3;
  int st_h = clamp_ui((g_H - 96) / 4, 24, 38);
  int y0 = 34;
  for (int i = 0; i < 6; i++) {
    button(o, 6 + (i % 3) * (st_w + gap), y0 + (i / 3) * (st_h + gap), st_w, st_h, st[i], [](lv_event_t* e) {
      minigame(0, (int)(intptr_t)lv_event_get_user_data(e));
    }, (void*)(intptr_t)i, 0x3b2a7d, 0x7e66d4);
  }
  int sk_lbl_y = y0 + 2 * (st_h + gap) + 4;
  label(o, 8, sk_lbl_y, "Luyện kỹ năng:", 0xffd86a);
  const PetSave* active = active_ptr();
  if (active && active->phase == PH_PET) {
    int sk_w = (g_W - 12 - gap) / 2;
    int sk_y0 = sk_lbl_y + 20;
    for (int i = 0; i < active->nslots; i++) {
      const SkillDef* s = skill_def(active->slots[i].id);
      if (!s) continue;
      char t[48];
      snprintf(t, sizeof t, "%s Lv%d", s->name, active->slots[i].m);
      button(o, 6 + (i % 2) * (sk_w + gap), sk_y0 + (i / 2) * (st_h + gap), sk_w, st_h, t, [](lv_event_t* e) {
        minigame(1, (int)(intptr_t)lv_event_get_user_data(e));
      }, (void*)(intptr_t)i, 0x245d8c, 0x5ab0f0);
    }
  }
}

static void item_menu() {
  audio::play(audio::Sfx::Tap);
  lv_obj_t* o = open_overlay();
  const PetSave* active = active_ptr();
  uint32_t coins = MP ? MP->coins : (active ? active->coins : 0);
  char t[56];
  snprintf(t, sizeof t, "Vật phẩm · %u TQ", (unsigned)coins);
  label(o, 8, 8, t, 0xffd86a);
  back_btn(o);
  int rows = (kItemCount + 1) / 2;
  int iw = (g_W - 12) / 2;
  int avail_h = g_H - 36;
  int step_y = clamp_ui(avail_h / rows, 19, 32);
  int ih = step_y - 3;
  for (int i = 1; i <= kItemCount; i++) {
    const ItemDef* d = item_def(i);
    if (!d) continue;
    uint8_t cnt = MP ? MP->inv[i] : (active ? active->inv[i] : 0);
    char b[56];
    if (cnt > 0) snprintf(b, sizeof b, "%s x%d", d->name, cnt);
    else snprintf(b, sizeof b, "%s %dđ", d->name, d->price);
    button(o, 4 + ((i - 1) % 2) * (iw + 4), 34 + ((i - 1) / 2) * step_y, iw, ih, b, [](lv_event_t* e) {
      int id = (int)(intptr_t)lv_event_get_user_data(e);
      uint8_t have = MP ? MP->inv[id] : (P ? P->inv[id] : 0);
      if (!have) {
        if (!A.buy_item || !A.buy_item(id)) return;
      }
      if (A.use_item) A.use_item(id);
      close_overlay();
      item_menu();
    }, (void*)(intptr_t)i, cnt ? 0x247a49 : 0x5e4a22, cnt ? 0x6ee7a0 : 0xd4b054);
  }
}

static void battle_menu() {
  audio::play(audio::Sfx::Tap);
  lv_obj_t* o = open_overlay();
  label(o, 8, 8, "Đấu trường", 0xffd86a);
  back_btn(o);

  int bw = g_W - 32;
  int bh = clamp_ui((g_H - 64) / 3, 30, 50);
  int gap = clamp_ui((g_H - 44 - bh * 3) / 2, 6, 16);
  int y0 = 38;

  button(o, 16, y0, bw, bh, "Đấu P2P LAN (Tự quét & ghép)", [](lv_event_t*) {
    close_overlay();
    if (A.battle) A.battle("p2p");
  }, nullptr, 0x1c7a5c, 0x52e0a8);

  button(o, 16, y0 + bh + gap, bw, bh, "Đấu PvP qua Server Local", [](lv_event_t*) {
    close_overlay();
    if (A.battle) A.battle("pvp");
  }, nullptr, 0xb87616, 0xffd86a);

  button(o, 16, y0 + 2 * (bh + gap), bw, bh, "Tập luyện với Bot (Server)", [](lv_event_t*) {
    close_overlay();
    if (A.battle) A.battle("training");
  }, nullptr, 0x3b2a7d, 0x8d72e8);
}

// Forward declarations cho menu mới
static void show_pokedex(int type_filter, bool admin_mode, int target_slot);
static void show_species_info(int species_id);
static void show_pet_detail(int idx);
static void confirm_delete_pet(int idx);
static void show_settings();
static void select_pet_menu_locked();

static uint32_t species_rarity_color(int r) {
  return (r >= 2) ? 0x6ee7ff : (r == 1) ? 0xffd86a : 0xc9bff0;
}

// ---------- Hộp xác nhận xoá / thả thú ----------
static void confirm_delete_pet(int idx) {
  if (!MP || idx < 0 || idx >= kMaxPets || MP->pets[idx].phase == PH_NONE) return;
  const PetSave& pet = MP->pets[idx];
  lv_obj_t* o = open_overlay();
  int bw = clamp_ui(g_W - 36, 220, 300);
  int bh = 136;
  lv_obj_t* card = box(o, (g_W - bw) / 2, (g_H - bh) / 2, bw, bh, 0x241645, LV_OPA_COVER, 12);
  lv_obj_set_style_border_width(card, 2, 0);
  lv_obj_set_style_border_color(card, lv_color_hex(0xff5a6a), 0);

  char title[48];
  snprintf(title, sizeof title, "Thả \"%s\"?", pet.phase == PH_EGG ? "Trứng" : pet.name);
  lv_obj_t* lt1 = label(card, 0, 14, title, 0xffd86a);
  lv_obj_align(lt1, LV_ALIGN_TOP_MID, 0, 14);
  lv_obj_t* lt2 = label(card, 0, 44, "Thú trong slot này sẽ bị xoá vĩnh viễn.", 0xe0d8ff);
  lv_obj_set_width(lt2, bw - 20);
  lv_obj_set_style_text_align(lt2, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(lt2, LV_ALIGN_TOP_MID, 0, 42);

  int bbw = (bw - 36) / 2;
  button(card, 12, bh - 44, bbw, 32, "Huỷ", [](lv_event_t*) {
    audio::play(audio::Sfx::Tap);
    select_pet_menu_locked();
  }, nullptr, 0x3a2e68, 0x7c68c4);

  button(card, 24 + bbw, bh - 44, bbw, 32, "Xoá thú", [](lv_event_t* e) {
    int i = (int)(intptr_t)lv_event_get_user_data(e);
    close_overlay();
    if (A.delete_pet) A.delete_pet(i);
    select_pet_menu_locked();
  }, (void*)(intptr_t)idx, 0x8f2438, 0xff5a6a);
}

// ---------- Xem thông tin & thuộc tính thú đang nuôi ----------
static void show_pet_detail(int idx) {
  if (!MP || idx < 0 || idx >= kMaxPets || MP->pets[idx].phase != PH_PET) return;
  const PetSave& pet = MP->pets[idx];
  const SpeciesDef* sp = species_def(pet.species);
  if (!sp) return;
  int st[6];
  calc_stats(pet, st);

  lv_obj_t* o = open_overlay();
  char hdr[48];
  snprintf(hdr, sizeof hdr, "%s · Lv%d (Dạng %d)", pet.name, pet.lvl, sp->stage);
  label(o, 8, 6, hdr, species_rarity_color(sp->rarity));
  back_btn(o);

  lv_obj_t* body = lv_obj_create(o);
  lv_obj_set_pos(body, 6, 30);
  lv_obj_set_size(body, g_W - 12, g_H - 68);
  lv_obj_set_style_bg_color(body, lv_color_hex(0x1b1136), 0);
  lv_obj_set_style_border_width(body, 1, 0);
  lv_obj_set_style_border_color(body, lv_color_hex(kTypeColors[sp->type]), 0);
  lv_obj_set_style_radius(body, 8, 0);
  lv_obj_set_style_pad_all(body, 6, 0);
  lv_obj_set_flex_flow(body, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(body, 4, 0);

  // Header sprite + thông tin cơ bản
  lv_obj_t* top = box(body, 0, 0, g_W - 28, 66, 0x26194d, LV_OPA_COVER, 6);
  lv_obj_t* im = lv_image_create(top);
  set_pose(im, pet.species, "idle0", 240);
  lv_obj_set_pos(im, 2, 1);

  char line1[64], line2[64], line3[64], line4[64];
  snprintf(line1, sizeof line1, "Hệ: %s · %s", kLineNames[sp->type], species_rarity_name(sp->rarity));
  snprintf(line2, sizeof line2, "IV: %s (%d/90)", rarity_name(pet.rarity), iv_sum(pet));
  snprintf(line3, sizeof line3, "Gắn kết: %d/255 · %uW/%uL", pet.bond, pet.wins, pet.losses);
  snprintf(line4, sizeof line4, "AI IQ: %d/100 (%u trận) · Nộ đầu: %d", ai_iq(pet), pet.ai_battles, init_sp_for_species(pet.species));
  label(top, 70, 2, line1, species_rarity_color(sp->rarity));
  label(top, 70, 18, line2, 0xfff0b0);
  label(top, 70, 34, line3, 0xc9bff0);
  label(top, 70, 50, line4, 0x6ee7ff);

  label(body, 0, 0, kNatureNames[pet.nature % 7], 0x9be0d8);

  // Nội tại
  if (sp->passive && sp->passive[0]) {
    char pv[96];
    snprintf(pv, sizeof pv, "Nội tại: %s", sp->passive);
    lv_obj_t* lp = label(body, 0, 0, pv, 0xffd86a);
    lv_obj_set_width(lp, g_W - 30);
    lv_label_set_long_mode(lp, LV_LABEL_LONG_WRAP);
  }

  // Bảng 6 chỉ số (Thực | IV | TP)
  lv_obj_t* grid = box(body, 0, 0, g_W - 28, 56, 0x160e2e, LV_OPA_COVER, 6);
  int cw = (g_W - 36) / 2;
  for (int i = 0; i < 6; i++) {
    char sb[40];
    snprintf(sb, sizeof sb, "%s:%d (IV%d TP%d)", kStatNames[i], st[i], pet.iv[i], pet.tp[i]);
    label(grid, 4 + (i % 2) * cw, 4 + (i / 2) * 16, sb, 0xffffff);
  }

  // Danh sách chiêu đang mang
  for (int i = 0; i < pet.nslots; i++) {
    const SkillDef* sk = skill_def(pet.slots[i].id);
    if (!sk) continue;
    char skb[64];
    snprintf(skb, sizeof skb, "%d. %s (Pow%d M%d)", i + 1, sk->name, sk->power, pet.slots[i].m);
    label(body, 0, 0, skb, kTypeColors[sk->type < 7 ? sk->type : 6]);
  }

  // Thanh nút đáy
  int bw = (g_W - 24) / 3;
  button(o, 6, g_H - 34, bw, 28, "Chọn nuôi", [](lv_event_t* e) {
    int i = (int)(intptr_t)lv_event_get_user_data(e);
    close_overlay();
    if (A.pick_pet) A.pick_pet(i);
  }, (void*)(intptr_t)idx, 0x2f6b4a, 0x6ee7a0);

  button(o, 12 + bw, g_H - 34, bw, 28, "Xoá thú", [](lv_event_t* e) {
    int i = (int)(intptr_t)lv_event_get_user_data(e);
    confirm_delete_pet(i);
  }, (void*)(intptr_t)idx, 0x8f2438, 0xff5a6a);

  button(o, 18 + bw * 2, g_H - 34, bw, 28, "Quay lại", [](lv_event_t*) {
    select_pet_menu_locked();
  }, nullptr, 0x3a2e68, 0x7c68c4);
}

// ---------- Xem thông tin chi tiết 1 loài trong Bách khoa ----------
static void show_species_info(int species_id) {
  const SpeciesDef* sp = species_def(species_id);
  if (!sp) return;
  lv_obj_t* o = open_overlay();
  char hdr[56];
  snprintf(hdr, sizeof hdr, "#%d %s (Dạng %d)", sp->id, sp->name, sp->stage);
  label(o, 8, 6, hdr, species_rarity_color(sp->rarity));
  button(o, g_W - 64, 4, 58, 24, "Quay lại", [](lv_event_t*) {
    show_pokedex(g_dex_type, g_dex_admin, g_admin_slot);
  }, nullptr, 0x3a2e68, 0x7c68c4);

  lv_obj_t* body = box(o, 6, 32, g_W - 12, g_H - 38, 0x1b1136, LV_OPA_COVER, 8);
  lv_obj_set_style_border_width(body, 1, 0);
  lv_obj_set_style_border_color(body, lv_color_hex(kTypeColors[sp->type]), 0);

  lv_obj_t* im = lv_image_create(body);
  set_pose(im, sp->id, "idle0", 280);
  lv_obj_set_pos(im, 4, 4);

  char l1[48], l2[48], l3[48];
  snprintf(l1, sizeof l1, "Hệ: %s", kLineNames[sp->type]);
  snprintf(l2, sizeof l2, "Hiếm: %s", species_rarity_name(sp->rarity));
  int pct = hatch_chance_pct(sp->id);
  if (pct > 0) snprintf(l3, sizeof l3, "Tỉ lệ nở trứng %s: %d%%", kLineNames[sp->type], pct);
  else snprintf(l3, sizeof l3, "Tiến hóa từ dạng trước");

  label(body, 82, 8, l1, kTypeColors[sp->type]);
  label(body, 82, 26, l2, species_rarity_color(sp->rarity));
  label(body, 82, 44, l3, 0xfff0b0);
  if (sp->evolves_to > 0) {
    const SpeciesDef* nx = species_def(sp->evolves_to);
    char ev[64];
    snprintf(ev, sizeof ev, "Tiến hóa Lv%d -> %s", sp->evolve_lvl, nx ? nx->name : "?");
    label(body, 82, 62, ev, 0x6ee7a0);
  }

  // Base stats
  int bst = 0;
  for (int i = 0; i < 6; i++) bst += sp->base[i];
  char b1[64], b2[64];
  snprintf(b1, sizeof b1, "HP:%d  ATK:%d  DEF:%d", sp->base[0], sp->base[1], sp->base[2]);
  snprintf(b2, sizeof b2, "MAG:%d  RES:%d  SPD:%d  (BST:%d)", sp->base[3], sp->base[4], sp->base[5], bst);
  label(body, 10, 90, b1, 0xffffff);
  label(body, 10, 108, b2, 0xc9bff0);

  // Passive
  if (sp->passive && sp->passive[0]) {
    char pv[128];
    snprintf(pv, sizeof pv, "Nội tại: %s", sp->passive);
    lv_obj_t* lp = label(body, 10, 132, pv, 0xffd86a);
    lv_obj_set_width(lp, g_W - 32);
    lv_label_set_long_mode(lp, LV_LABEL_LONG_WRAP);
  }
}

// ---------- Bách khoa 84 loài + Tỉ lệ nở trứng + Nhánh Admin ----------
static void show_pokedex(int type_filter, bool admin_mode, int target_slot) {
  g_dex_type = type_filter;
  g_dex_admin = admin_mode;
  g_admin_slot = target_slot;

  lv_obj_t* o = open_overlay();
  char hdr[56];
  if (admin_mode) snprintf(hdr, sizeof hdr, "Admin: Slot %d (Chọn thú)", target_slot + 1);
  else snprintf(hdr, sizeof hdr, "Bách khoa (%d loài)", kSpeciesCount);
  label(o, 8, 6, hdr, admin_mode ? 0x6ee7ff : 0xffd86a);
  button(o, g_W - 60, 4, 54, 22, "Đóng", [](lv_event_t*) { close_overlay(); }, nullptr, 0x3a2e68, 0x7c68c4);

  int y = 28;
  if (admin_mode) {
    // Thanh chọn level preset cho Admin
    static const int kPresets[6] = {0, 1, 16, 36, 70, 100};
    static const char* kPLbl[6] = {"Auto", "Lv1", "Lv16", "Lv36", "Lv70", "Lv100"};
    int pw = (g_W - 12 - 5 * 2) / 6;
    for (int i = 0; i < 6; i++) {
      bool act = (g_admin_lvl == kPresets[i]);
      button(o, 6 + i * (pw + 2), y, pw, 20, kPLbl[i], [](lv_event_t* e) {
        g_admin_lvl = (int)(intptr_t)lv_event_get_user_data(e);
        show_pokedex(g_dex_type, true, g_admin_slot);
      }, (void*)(intptr_t)kPresets[i], act ? 0x2f6b4a : 0x26194d, act ? 0x6ee7a0 : 0x504096);
    }
    y += 22;
  } else {
    char odds[72];
    snprintf(odds, sizeof odds, "Tỉ lệ nở: Thường %d%% · Hiếm %d%% · Cực Hiếm %d%%",
             bal::kHatchWeightThuong, bal::kHatchWeightHiem, bal::kHatchWeightCucHiem);
    label(o, 8, y, odds, 0xfff0b0);
    y += 18;
  }

  // Thanh lọc theo hệ
  static const char* kFilt[7] = {"Tất", "Lửa", "Nước", "Mộc", "Điện", "Đất", "Gió"};
  int fw = (g_W - 12 - 6 * 2) / 7;
  for (int i = 0; i < 7; i++) {
    int tf = i - 1;
    bool act = (type_filter == tf);
    button(o, 6 + i * (fw + 2), y, fw, 20, kFilt[i], [](lv_event_t* e) {
      int t = (int)(intptr_t)lv_event_get_user_data(e);
      show_pokedex(t, g_dex_admin, g_admin_slot);
    }, (void*)(intptr_t)tf, act ? 0x4f3a9e : 0x211640, act ? 0xffd86a : 0x504096);
  }
  y += 24;

  lv_obj_t* list = lv_obj_create(o);
  lv_obj_set_pos(list, 6, y);
  lv_obj_set_size(list, g_W - 12, g_H - y - 4);
  lv_obj_set_style_bg_color(list, lv_color_hex(0x160e2e), 0);
  lv_obj_set_style_border_width(list, 1, 0);
  lv_obj_set_style_border_color(list, lv_color_hex(0x504096), 0);
  lv_obj_set_style_radius(list, 6, 0);
  lv_obj_set_style_pad_all(list, 4, 0);
  lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(list, 3, 0);

  for (int i = 0; i < kSpeciesCount; i++) {
    const SpeciesDef& s = kSpecies[i];
    if (type_filter >= 0 && s.type != type_filter) continue;
    lv_obj_t* row = box(list, 0, 0, g_W - 26, 36, 0x26194d, LV_OPA_COVER, 6);
    lv_obj_set_style_border_width(row, 1, 0);
    lv_obj_set_style_border_color(row, lv_color_hex(kTypeColors[s.type]), 0);
    lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t* im = lv_image_create(row);
    set_pose(im, s.id, "idle0", 128);
    lv_obj_set_pos(im, 2, 2);

    const char* rt = (s.rarity == 2) ? "[CH]" : (s.rarity == 1) ? "[H]" : "[T]";
    char nm[64];
    int pct = hatch_chance_pct(s.id);
    if (!admin_mode && pct > 0) snprintf(nm, sizeof nm, "%s %s (D%d · %d%%)", rt, s.name, s.stage, pct);
    else snprintf(nm, sizeof nm, "%s %s (D%d)", rt, s.name, s.stage);
    label(row, 38, 10, nm, species_rarity_color(s.rarity));

    lv_obj_add_event_cb(row, [](lv_event_t* e) {
      int sid = (int)(intptr_t)lv_event_get_user_data(e);
      audio::play(audio::Sfx::Tap);
      if (g_dex_admin) {
        close_overlay();
        if (A.admin_spawn) A.admin_spawn(g_admin_slot, sid, g_admin_lvl);
      } else {
        show_species_info(sid);
      }
    }, LV_EVENT_CLICKED, (void*)(intptr_t)s.id);
  }
}

// ---------- Menu chọn trứng ----------
static void choose_egg() {
  lv_obj_t* o = open_overlay();
  label(o, 8, 8, "Chọn trứng (80/15/5%)", 0xffd86a);
  button(o, g_W - 116, 4, 52, 24, "Tỉ lệ", [](lv_event_t*) {
    audio::play(audio::Sfx::Tap);
    show_pokedex(-1, false, 0);
  }, nullptr, 0x2f4b78, 0x6ee7ff);
  back_btn(o);
  static const char* eg[6] = {"egg_fire_idle", "egg_water_idle", "egg_wood_idle", "egg_electric_idle", "egg_earth_idle", "egg_wind_idle"};
  int cols = (g_W >= g_H) ? 3 : 2;
  int rows = (6 + cols - 1) / cols;
  int gap = 6;
  int cw = (g_W - 12 - gap * (cols - 1)) / cols;
  int ch = (g_H - 42 - gap * (rows - 1)) / rows;
  int sc = clamp_ui((ch - 26) * 256 / 64, 144, 280);
  for (int i = 0; i < 6; i++) {
    int col = i % cols, row = i / cols;
    lv_obj_t* b = box(o, 6 + col * (cw + gap), 36 + row * (ch + gap), cw, ch, 0x26194d, LV_OPA_COVER, 8);
    lv_obj_set_style_border_width(b, 2, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(kTypeColors[i]), 0);
    lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
    if (const lv_image_dsc_t* d = assets::get(eg[i])) {
      lv_obj_t* im = lv_image_create(b);
      lv_image_set_src(im, d);
      lv_image_set_scale(im, sc);
      lv_obj_align(im, LV_ALIGN_TOP_MID, 0, 2);
    }
    lv_obj_t* nm = label(b, 0, 0, kLineNames[i], 0xffffff);
    lv_obj_align(nm, LV_ALIGN_BOTTOM_MID, 0, -2);
    lv_obj_add_event_cb(b, [](lv_event_t* e) {
      int t = (int)(intptr_t)lv_event_get_user_data(e);
      audio::play(audio::Sfx::EggTap);
      close_overlay();
      if (A.pick_egg) A.pick_egg(t);
    }, LV_EVENT_CLICKED, (void*)(intptr_t)i);
  }
}

// ---------- Cài đặt Board trên LCD (không cần nạp lại firmware) ----------
static config::AppConfig g_edit_cfg;
static lv_obj_t* g_set_bl_lbl = nullptr;
static lv_obj_t* g_set_vol_lbl = nullptr;
static lv_obj_t* g_set_tz_lbl = nullptr;
static lv_obj_t* g_ta_ssid = nullptr;
static lv_obj_t* g_ta_pass = nullptr;
static lv_obj_t* g_ta_srv = nullptr;

static void close_kb() {
  if (g_kb) {
    lv_obj_delete(g_kb);
    g_kb = nullptr;
  }
}

static void pull_textareas_to_cfg() {
  if (g_ta_ssid) {
    strncpy(g_edit_cfg.wifi_ssid, lv_textarea_get_text(g_ta_ssid), sizeof(g_edit_cfg.wifi_ssid) - 1);
    g_edit_cfg.wifi_ssid[sizeof(g_edit_cfg.wifi_ssid) - 1] = 0;
  }
  if (g_ta_pass) {
    strncpy(g_edit_cfg.wifi_pass, lv_textarea_get_text(g_ta_pass), sizeof(g_edit_cfg.wifi_pass) - 1);
    g_edit_cfg.wifi_pass[sizeof(g_edit_cfg.wifi_pass) - 1] = 0;
  }
  if (g_ta_srv) {
    strncpy(g_edit_cfg.server_url, lv_textarea_get_text(g_ta_srv), sizeof(g_edit_cfg.server_url) - 1);
    g_edit_cfg.server_url[sizeof(g_edit_cfg.server_url) - 1] = 0;
  }
}

static void open_kb_for(lv_obj_t* par, lv_obj_t* ta) {
  close_kb();
  g_kb = lv_keyboard_create(par);
  lv_obj_set_size(g_kb, g_W, clamp_ui(g_H / 2, 108, 150));
  lv_obj_align(g_kb, LV_ALIGN_BOTTOM_MID, 0, 0);
  lv_keyboard_set_textarea(g_kb, ta);
  lv_obj_add_event_cb(g_kb, [](lv_event_t* e) {
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_READY || code == LV_EVENT_CANCEL) {
      pull_textareas_to_cfg();
      close_kb();
    }
  }, LV_EVENT_ALL, nullptr);
}

static lv_obj_t* make_toggle_btn(lv_obj_t* par, int x, int y, int w, int h, const char* txt, bool on, lv_event_cb_t cb) {
  return button(par, x, y, w, h, txt, cb, nullptr, on ? 0x2f6b4a : 0x2a1d4f, on ? 0x6ee7a0 : 0x6a5aa0);
}

static void show_settings() {
  close_kb();
  if (A.get_config) {
    const config::AppConfig* cur = A.get_config();
    if (cur) g_edit_cfg = *cur;
  }
  g_ta_ssid = g_ta_pass = g_ta_srv = nullptr;
  g_set_bl_lbl = g_set_vol_lbl = g_set_tz_lbl = nullptr;

  lv_obj_t* o = open_overlay();
  label(o, 8, 6, "Cài đặt Board", 0xffd86a);
  button(o, g_W - 60, 4, 54, 22, "Đóng", [](lv_event_t*) {
    close_kb();
    close_overlay();
  }, nullptr, 0x3a2e68, 0x7c68c4);

  lv_obj_t* list = lv_obj_create(o);
  lv_obj_set_pos(list, 6, 30);
  lv_obj_set_size(list, g_W - 12, g_H - 34);
  lv_obj_set_style_bg_color(list, lv_color_hex(0x160e2e), 0);
  lv_obj_set_style_border_width(list, 1, 0);
  lv_obj_set_style_border_color(list, lv_color_hex(0x504096), 0);
  lv_obj_set_style_radius(list, 8, 0);
  lv_obj_set_style_pad_all(list, 6, 0);
  lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(list, 6, 0);
  int iw = g_W - 28;

  // --- Độ sáng LCD ---
  {
    lv_obj_t* row = box(list, 0, 0, iw, 40, 0x241747, LV_OPA_COVER, 6);
    char b[32];
    snprintf(b, sizeof b, "Độ sáng LCD: %d%%", g_edit_cfg.brightness);
    g_set_bl_lbl = label(row, 8, 4, b, 0xfff0b0);
    lv_obj_t* sl = lv_slider_create(row);
    lv_obj_set_pos(sl, 10, 22);
    lv_obj_set_size(sl, iw - 20, 12);
    lv_slider_set_range(sl, 10, 100);
    lv_slider_set_value(sl, g_edit_cfg.brightness, LV_ANIM_OFF);
    lv_obj_add_event_cb(sl, [](lv_event_t* e) {
      int v = lv_slider_get_value((lv_obj_t*)lv_event_get_target(e));
      g_edit_cfg.brightness = (uint8_t)v;
      hal::set_backlight(v);
      if (g_set_bl_lbl) {
        char b2[32];
        snprintf(b2, sizeof b2, "Độ sáng LCD: %d%%", v);
        lv_label_set_text(g_set_bl_lbl, b2);
      }
    }, LV_EVENT_VALUE_CHANGED, nullptr);
  }

  // --- Âm lượng & Tắt tiếng ---
  {
    lv_obj_t* row = box(list, 0, 0, iw, 40, 0x241747, LV_OPA_COVER, 6);
    char b[32];
    snprintf(b, sizeof b, "Âm lượng: %d%%", g_edit_cfg.volume);
    g_set_vol_lbl = label(row, 8, 4, b, 0xfff0b0);
    lv_obj_t* sl = lv_slider_create(row);
    lv_obj_set_pos(sl, 10, 22);
    lv_obj_set_size(sl, iw - 20, 12);
    lv_slider_set_range(sl, 0, 100);
    lv_slider_set_value(sl, g_edit_cfg.volume, LV_ANIM_OFF);
    lv_obj_add_event_cb(sl, [](lv_event_t* e) {
      int v = lv_slider_get_value((lv_obj_t*)lv_event_get_target(e));
      g_edit_cfg.volume = (uint8_t)v;
      audio::set_volume(v);
      if (g_set_vol_lbl) {
        char b2[32];
        snprintf(b2, sizeof b2, "Âm lượng: %d%%", v);
        lv_label_set_text(g_set_vol_lbl, b2);
      }
    }, LV_EVENT_VALUE_CHANGED, nullptr);
  }

  // --- Các công tắc màn hình & âm thanh (áp dụng ngay) ---
  {
    lv_obj_t* row = box(list, 0, 0, iw, 86, 0x241747, LV_OPA_COVER, 6);
    int bw = (iw - 16) / 3;
    // Hàng 1: hiển thị LCD
    make_toggle_btn(row, 4, 4, bw, 23, g_edit_cfg.rot180 ? "Xoay180: ON" : "Xoay180: OFF", g_edit_cfg.rot180 != 0, [](lv_event_t*) {
      pull_textareas_to_cfg();
      g_edit_cfg.rot180 = g_edit_cfg.rot180 ? 0 : 1;
      hal::set_rotation_180(g_edit_cfg.rot180 != 0);
      show_settings();
    });
    make_toggle_btn(row, 8 + bw, 4, bw, 23, g_edit_cfg.lcd_flip_x ? "Gương X: ON" : "Gương X: OFF", g_edit_cfg.lcd_flip_x != 0, [](lv_event_t*) {
      pull_textareas_to_cfg();
      g_edit_cfg.lcd_flip_x = g_edit_cfg.lcd_flip_x ? 0 : 1;
      hal::set_lcd_mirror(g_edit_cfg.lcd_flip_x != 0, g_edit_cfg.lcd_flip_y != 0);
      show_settings();
    });
    make_toggle_btn(row, 12 + bw * 2, 4, bw, 23, g_edit_cfg.lcd_flip_y ? "Gương Y: ON" : "Gương Y: OFF", g_edit_cfg.lcd_flip_y != 0, [](lv_event_t*) {
      pull_textareas_to_cfg();
      g_edit_cfg.lcd_flip_y = g_edit_cfg.lcd_flip_y ? 0 : 1;
      hal::set_lcd_mirror(g_edit_cfg.lcd_flip_x != 0, g_edit_cfg.lcd_flip_y != 0);
      show_settings();
    });
    // Hàng 2: màu sắc & cảm ứng
    make_toggle_btn(row, 4, 31, bw, 23, g_edit_cfg.invert_color ? "Đảo màu: ON" : "Đảo màu: OFF", g_edit_cfg.invert_color != 0, [](lv_event_t*) {
      pull_textareas_to_cfg();
      g_edit_cfg.invert_color = g_edit_cfg.invert_color ? 0 : 1;
      hal::set_invert_color(g_edit_cfg.invert_color != 0);
      show_settings();
    });
    make_toggle_btn(row, 8 + bw, 31, bw, 23, g_edit_cfg.touch_flip_x ? "C.ứng X: ON" : "C.ứng X: OFF", g_edit_cfg.touch_flip_x != 0, [](lv_event_t*) {
      pull_textareas_to_cfg();
      g_edit_cfg.touch_flip_x = g_edit_cfg.touch_flip_x ? 0 : 1;
      hal::set_touch_flip(g_edit_cfg.touch_flip_x != 0, g_edit_cfg.touch_flip_y != 0);
      show_settings();
    });
    make_toggle_btn(row, 12 + bw * 2, 31, bw, 23, g_edit_cfg.touch_flip_y ? "C.ứng Y: ON" : "C.ứng Y: OFF", g_edit_cfg.touch_flip_y != 0, [](lv_event_t*) {
      pull_textareas_to_cfg();
      g_edit_cfg.touch_flip_y = g_edit_cfg.touch_flip_y ? 0 : 1;
      hal::set_touch_flip(g_edit_cfg.touch_flip_x != 0, g_edit_cfg.touch_flip_y != 0);
      show_settings();
    });
    // Hàng 3: âm thanh
    int bw2 = (iw - 12) / 2;
    make_toggle_btn(row, 4, 58, bw2, 23, g_edit_cfg.muted ? "Mute: ON" : "Mute: OFF", g_edit_cfg.muted != 0, [](lv_event_t*) {
      pull_textareas_to_cfg();
      g_edit_cfg.muted = g_edit_cfg.muted ? 0 : 1;
      audio::set_mute(g_edit_cfg.muted != 0);
      show_settings();
    });
    make_toggle_btn(row, 8 + bw2, 58, bw2, 23, g_edit_cfg.sleep_mute ? "Im ngủ: ON" : "Im ngủ: OFF", g_edit_cfg.sleep_mute != 0, [](lv_event_t*) {
      pull_textareas_to_cfg();
      g_edit_cfg.sleep_mute = g_edit_cfg.sleep_mute ? 0 : 1;
      show_settings();
    });
  }

  // --- Múi giờ UTC ---
  {
    lv_obj_t* row = box(list, 0, 0, iw, 30, 0x241747, LV_OPA_COVER, 6);
    char b[32];
    snprintf(b, sizeof b, "Múi giờ: UTC%+d", g_edit_cfg.tz_offset_h);
    g_set_tz_lbl = label(row, 8, 6, b, 0xffffff);
    button(row, iw - 72, 3, 30, 24, "-", [](lv_event_t*) {
      if (g_edit_cfg.tz_offset_h > -12) g_edit_cfg.tz_offset_h--;
      if (g_set_tz_lbl) {
        char b2[32];
        snprintf(b2, sizeof b2, "Múi giờ: UTC%+d", g_edit_cfg.tz_offset_h);
        lv_label_set_text(g_set_tz_lbl, b2);
      }
    }, nullptr, 0x3a2e68, 0x7c68c4);
    button(row, iw - 36, 3, 30, 24, "+", [](lv_event_t*) {
      if (g_edit_cfg.tz_offset_h < 14) g_edit_cfg.tz_offset_h++;
      if (g_set_tz_lbl) {
        char b2[32];
        snprintf(b2, sizeof b2, "Múi giờ: UTC%+d", g_edit_cfg.tz_offset_h);
        lv_label_set_text(g_set_tz_lbl, b2);
      }
    }, nullptr, 0x3a2e68, 0x7c68c4);
  }

  // --- WiFi SSID / Password / Server URL (mở bàn phím ngay trên LCD) ---
  auto add_ta = [&](const char* title, const char* val, int max_len, bool pwd) -> lv_obj_t* {
    lv_obj_t* r = box(list, 0, 0, iw, 48, 0x241747, LV_OPA_COVER, 6);
    label(r, 8, 2, title, 0x9be0d8);
    lv_obj_t* ta = lv_textarea_create(r);
    lv_obj_set_pos(ta, 6, 18);
    lv_obj_set_size(ta, iw - 12, 26);
    lv_textarea_set_one_line(ta, true);
    lv_textarea_set_max_length(ta, max_len);
    lv_textarea_set_password_mode(ta, pwd);
    lv_textarea_set_text(ta, val);
    lv_obj_set_style_pad_top(ta, 3, 0);
    lv_obj_set_style_pad_bottom(ta, 3, 0);
    lv_obj_add_event_cb(ta, [](lv_event_t* e) {
      open_kb_for(ovl, (lv_obj_t*)lv_event_get_target(e));
    }, LV_EVENT_CLICKED, nullptr);
    return ta;
  };
  g_ta_ssid = add_ta("WiFi SSID (chạm để nhập):", g_edit_cfg.wifi_ssid, 32, false);
  g_ta_pass = add_ta("WiFi Password:", g_edit_cfg.wifi_pass, 64, true);
  g_ta_srv  = add_ta("Server URL (ws://IP:8080/ws):", g_edit_cfg.server_url, 64, false);

  // --- Nút Lưu / Lưu & Reboot / AP Mode / Reboot ---
  {
    lv_obj_t* row = box(list, 0, 0, iw, 60, 0x1b1136, LV_OPA_COVER, 6);
    int bw = (iw - 12) / 2;
    button(row, 4, 4, bw, 24, "Lưu cài đặt", [](lv_event_t*) {
      pull_textareas_to_cfg();
      close_kb();
      if (A.save_config) A.save_config(g_edit_cfg, false);
      toast("Đã lưu & áp dụng!");
    }, nullptr, 0x2f6b4a, 0x6ee7a0);
    button(row, 8 + bw, 4, bw, 24, "Lưu & Reboot", [](lv_event_t*) {
      pull_textareas_to_cfg();
      close_kb();
      toast("Đang khởi động lại…");
      if (A.save_config) A.save_config(g_edit_cfg, true);
    }, nullptr, 0x2f4b78, 0x6ee7ff);
    button(row, 4, 32, bw, 24, "Vào AP Config", [](lv_event_t*) {
      close_kb();
      if (A.enter_ap_mode) A.enter_ap_mode();
    }, nullptr, 0x6b2f5a, 0xff8ae0);
    button(row, 8 + bw, 32, bw, 24, "Khởi động lại", [](lv_event_t*) {
      close_kb();
      if (A.reboot_device) A.reboot_device();
    }, nullptr, 0x7a3b2a, 0xffa86a);
  }

  // --- Thông tin thiết bị ---
  {
    char info[220] = "";
    if (A.get_sys_info) A.get_sys_info(info, sizeof info);
    lv_obj_t* boxi = box(list, 0, 0, iw, 82, 0x120c26, LV_OPA_COVER, 6);
    lv_obj_t* li = label(boxi, 6, 4, info[0] ? info : "Board info unavailable", 0xc9bff0);
    lv_obj_set_width(li, iw - 12);
    lv_label_set_long_mode(li, LV_LABEL_LONG_WRAP);
  }
}

// ---------- Menu chọn con thú ----------
static void select_pet_menu_locked() {
  if (!MP) return;
  lv_obj_t* o = open_overlay();
  label(o, 6, 8, g_picking_for_rematch ? "Chọn thú đấu lại" : "Linh Thú", 0xffd86a);
  if (!g_picking_for_rematch) {
    button(o, g_W - 212, 4, 42, 24, "Dex", [](lv_event_t*) {
      audio::play(audio::Sfx::Tap);
      show_pokedex(-1, false, 0);
    }, nullptr, 0x2f4b78, 0x6ee7ff);
#if CONFIG_LT_ADMIN_PET_SELECT
    button(o, g_W - 166, 4, 50, 24, "Admin", [](lv_event_t*) {
      audio::play(audio::Sfx::Tap);
      int slot = (MP && MP->active_pet >= 0 && MP->active_pet < kMaxPets) ? MP->active_pet : 0;
      for (int i = 0; i < kMaxPets; i++) if (MP && MP->pets[i].phase == PH_NONE) { slot = i; break; }
      show_pokedex(-1, true, slot);
    }, nullptr, 0x6b2f5a, 0xff8ae0);
#endif
    button(o, g_W - 112, 4, 48, 24, "C.đặt", [](lv_event_t*) {
      audio::play(audio::Sfx::Tap);
      show_settings();
    }, nullptr, 0x2f6b4a, 0x6ee7a0);
  }
  back_btn(o);
  int cols = (g_W >= g_H) ? 3 : 2;
  int rows = (kMaxPets + cols - 1) / cols;
  int gap = 6;
  int cw = (g_W - 12 - gap * (cols - 1)) / cols;
  int ch = (g_H - 42 - gap * (rows - 1)) / rows;
  int sc = clamp_ui((ch - 26) * 256 / 64, 144, 256);
  for (int i = 0; i < kMaxPets; i++) {
    const PetSave& pet = MP->pets[i];
    int row = i / cols, col = i % cols;
    uint32_t border = (MP->active_pet == i) ? 0xffd86a : (pet.rarity >= 2 ? 0x6ee7ff : 0x504096);
    lv_obj_t* b = box(o, 6 + col * (cw + gap), 36 + row * (ch + gap), cw, ch, pet.phase == PH_NONE ? 0x1b1236 : 0x2a1d5c, LV_OPA_COVER, 8);
    lv_obj_set_style_border_width(b, 2, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(border), 0);
    lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);

    if (pet.phase == PH_EGG) {
      static const char* eg[6] = {"egg_fire_idle", "egg_water_idle", "egg_wood_idle", "egg_electric_idle", "egg_earth_idle", "egg_wind_idle"};
      if (const lv_image_dsc_t* d = assets::get(eg[pet.egg_type % 6])) {
        lv_obj_t* im = lv_image_create(b);
        lv_image_set_src(im, d);
        lv_image_set_scale(im, sc);
        lv_obj_align(im, LV_ALIGN_TOP_MID, 0, 2);
      }
      lv_obj_t* l = label(b, 0, 0, "Trứng", 0xffd86a);
      lv_obj_align(l, LV_ALIGN_BOTTOM_MID, 0, -2);
    } else if (pet.phase == PH_PET) {
      lv_obj_t* im = lv_image_create(b);
      set_pose(im, pet.species, pet.sleeping ? "sleep" : "idle0", sc);
      lv_obj_align(im, LV_ALIGN_TOP_MID, 0, 2);
      char nm[32];
      snprintf(nm, sizeof nm, "%s Lv%d", pet.name, pet.lvl);
      lv_obj_t* l = label(b, 0, 0, nm, pet.rarity >= 2 ? 0xffd86a : 0xffffff);
      lv_obj_align(l, LV_ALIGN_BOTTOM_MID, 0, -2);
    } else {
      lv_obj_t* l = label(b, 0, 0, "+ Ấp trứng", 0x9a8fc8);
      lv_obj_center(l);
    }

    if (MP->active_pet == i) {
      box(b, cw - 14, 4, 10, 10, 0xffd86a, LV_OPA_COVER, 5);
    }
    if (pet.phase != PH_NONE && !g_picking_for_rematch) {
      button(b, 3, 3, 20, 20, "i", [](lv_event_t* e) {
        int idx = (int)(intptr_t)lv_event_get_user_data(e);
        audio::play(audio::Sfx::Tap);
        if (MP && MP->pets[idx].phase == PH_PET) show_pet_detail(idx);
        else confirm_delete_pet(idx);
      }, (void*)(intptr_t)i, 0x3b2a7d, 0x6ee7ff);
    }
    lv_obj_add_event_cb(b, [](lv_event_t* e) {
      int idx = (int)(intptr_t)lv_event_get_user_data(e);
      audio::play(audio::Sfx::Tap);
      bool for_rematch = g_picking_for_rematch;
      g_picking_for_rematch = false;
      close_overlay();
      if (MP && MP->pets[idx].phase == PH_NONE && !for_rematch) {
        choose_egg();
        return;
      }
      if (for_rematch) {
        if (MP && MP->pets[idx].phase != PH_PET) {
          toast("Hãy chọn linh thú đã nở!");
          return;
        }
        if (A.pick_pet) A.pick_pet(idx);
        if (A.battle_rematch) A.battle_rematch();
        return;
      }
      if (A.pick_pet) A.pick_pet(idx);
    }, LV_EVENT_CLICKED, (void*)(intptr_t)i);
  }
}

void select_pet_menu() {
  lvgl_port_lock(0);
  select_pet_menu_locked();
  lvgl_port_unlock();
}

void set_picking_for_rematch(bool on) { g_picking_for_rematch = on; }

// ---------- Thẻ kết quả nở trứng (hiện rõ độ hiếm & chỉ số random!) ----------
void show_hatch_result(const PetSave& p) {
  lvgl_port_lock(0);
  lv_obj_t* o = open_overlay();
  uint32_t rc = (p.rarity >= 3) ? 0x6ee7ff : (p.rarity == 2) ? 0xffd86a : (p.rarity == 1) ? 0x6ee7a0 : 0xd0d0e0;
  int cw = g_W - 20, ch = g_H - 18;
  lv_obj_t* card = box(o, 10, 9, cw, ch, 0x1e1442, LV_OPA_COVER, 12);
  lv_obj_set_style_border_width(card, 3, 0);
  lv_obj_set_style_border_color(card, lv_color_hex(rc), 0);

  char title[64];
  snprintf(title, sizeof title, "%s%s NỞ RỒI!", p.rarity >= 2 ? "[*] " : "", p.name);
  lv_obj_t* tl = label(card, 0, 0, title, rc);
  lv_obj_align(tl, LV_ALIGN_TOP_MID, 0, 6);

  char rar[48];
  snprintf(rar, sizeof rar, "Phẩm chất: %s (IV %d/90)", rarity_name(p.rarity), iv_sum(p));
  lv_obj_t* rl = label(card, 0, 0, rar, rc);
  lv_obj_align(rl, LV_ALIGN_TOP_MID, 0, 24);

  int spr_sc = clamp_ui(ch * 35 / 100 * 256 / 64, 192, 320);
  lv_obj_t* im = lv_image_create(card);
  set_pose(im, p.species, "win", spr_sc);
  lv_obj_set_pos(im, 8, 44);
  anim_hop(im, 44, 8, 380);

  static const char* sn[6] = {"HP", "ATK", "DEF", "MAG", "RES", "SPD"};
  int st[6]; calc_stats(p, st);
  int stat_x = cw >= 260 ? 96 : 82;
  int col_w = (cw - stat_x - 8) / 2;
  for (int i = 0; i < 6; i++) {
    int col = i / 3, row = i % 3;
    char b[32];
    snprintf(b, sizeof b, "%s:%d", sn[i], st[i]);
    uint32_t c = (p.iv[i] >= 12) ? 0x6ee7a0 : (p.iv[i] <= 4) ? 0xff8080 : 0xffffff;
    label(card, stat_x + col * col_w, 50 + row * clamp_ui(ch / 9, 18, 24), b, c);
  }
  const char* note = (p.rarity >= 2) ? "Thú Đặc Biệt!" : (iv_sum(p) < 30 ? "Hãy chăm luyện tập!" : "Sẵn sàng phiêu lưu!");
  lv_obj_t* nl = label(card, 0, 0, note, 0xc9bff0);
  lv_obj_align(nl, LV_ALIGN_BOTTOM_MID, 0, -40);

  button(card, (cw - 116) / 2, ch - 36, 116, 28, "Nuôi ngay!", [](lv_event_t*) {
    audio::play(audio::Sfx::Happy);
    close_overlay();
  }, nullptr, 0x247a49, 0x6ee7a0);

  const SpeciesDef* d = species_def(p.species);
  if (p.rarity >= 2) audio::play(audio::Sfx::Special);
  else audio::play(audio::Sfx::Hatch);
  if (d) audio::play_cry(d->type, d->stage);
  lvgl_port_unlock();
}

// ---------- Màn hình tự quét đối thủ P2P LAN (không cần nút BOOT) ----------
void show_p2p_overlay(bool visible, const char* msg) {
  lvgl_port_lock(0);
  if (!visible) {
    if (p2p_anim_timer) { lv_timer_delete(p2p_anim_timer); p2p_anim_timer = nullptr; }
    if (p2p_ovl) { lv_obj_delete(p2p_ovl); p2p_ovl = nullptr; p2p_lbl = nullptr; p2p_ring = nullptr; }
    lvgl_port_unlock();
    return;
  }
  int cy_ring = g_H * 41 / 100;
  if (!p2p_ovl) {
    p2p_ovl = box(scr, 0, 0, g_W, g_H, 0x0e1828, 242, 0);
    lv_obj_add_flag(p2p_ovl, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t* t = label(p2p_ovl, 0, 0, "GHÉP ĐẤU P2P (LAN)", 0x52e0a8);
    lv_obj_align(t, LV_ALIGN_TOP_MID, 0, clamp_ui(sy(14), 6, 22));

    int r0 = clamp_ui(sy(72), 48, 86);
    p2p_ring = box(p2p_ovl, g_W / 2 - r0 / 2, cy_ring - r0 / 2, r0, r0, 0x1c7a5c, 120, r0 / 2);
    lv_obj_set_style_border_width(p2p_ring, 3, 0);
    lv_obj_set_style_border_color(p2p_ring, lv_color_hex(0x52e0a8), 0);
    lv_obj_t* dot = box(p2p_ring, r0 / 2 - 9, r0 / 2 - 9, 18, 18, 0xffd86a, LV_OPA_COVER, 9);
    (void)dot;

    p2p_lbl = label(p2p_ovl, 0, 0, msg ? msg : "Đang tự quét đối thủ...", 0xffffff);
    lv_obj_align(p2p_lbl, LV_ALIGN_TOP_MID, 0, g_H * 64 / 100);
    lv_obj_t* sub = label(p2p_ovl, 0, 0, "2 máy cùng chọn Đấu P2P LAN", 0x9bd8c8);
    lv_obj_align(sub, LV_ALIGN_TOP_MID, 0, g_H * 73 / 100);

    button(p2p_ovl, (g_W - 104) / 2, g_H - 36, 104, 28, "Hủy tìm", [](lv_event_t*) {
      audio::play(audio::Sfx::Tap);
      if (A.p2p_cancel) A.p2p_cancel();
    }, nullptr, 0x9c2d4a, 0xe87a98);

    p2p_anim_timer = lv_timer_create([](lv_timer_t*) {
      static int phase = 0;
      if (!p2p_ring) return;
      phase = (phase + 1) % 6;
      int base_sz = clamp_ui(sy(52), 34, 62);
      int sz = base_sz + phase * clamp_ui(sy(9), 6, 12);
      int cy_now = g_H * 41 / 100;
      lv_obj_set_size(p2p_ring, sz, sz);
      lv_obj_set_style_radius(p2p_ring, sz / 2, 0);
      lv_obj_set_pos(p2p_ring, g_W / 2 - sz / 2, cy_now - sz / 2);
      lv_obj_set_style_bg_opa(p2p_ring, 150 - phase * 22, 0);
      if (phase == 0) audio::play(audio::Sfx::P2pSeek);
    }, 260, nullptr);
  } else if (p2p_lbl && msg) {
    lv_label_set_text(p2p_lbl, msg);
    lv_obj_align(p2p_lbl, LV_ALIGN_TOP_MID, 0, g_H * 64 / 100);
  }
  lvgl_port_unlock();
}

void update_p2p_status(const char* msg) {
  lvgl_port_lock(0);
  if (p2p_lbl && msg) {
    lv_label_set_text(p2p_lbl, msg);
    lv_obj_align(p2p_lbl, LV_ALIGN_TOP_MID, 0, g_H * 64 / 100);
  }
  lvgl_port_unlock();
}

// ---------- Khởi tạo màn hình chính ----------
void init(const Actions& a, MultiPetSave* mp) {
  A = a; MP = mp; P = nullptr;
  assets::init();
  update_layout_metrics();

  lvgl_port_lock(0);
  scr = lv_screen_active();
  lv_obj_set_style_bg_color(scr, lv_color_hex(0x120c26), 0);
  lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
  lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

  // Nền cảnh theo giờ (tự co giãn theo W x H)
  bgA = lv_image_create(scr); fit_bg_image(bgA);
  bgB = lv_image_create(scr); fit_bg_image(bgB); lv_obj_set_style_opa(bgB, 0, 0);

  // Vòng sáng cho thú đặc biệt + bóng dưới chân
  int pet_px = g_pet_scale * 64 / 256;
  int aura_w = pet_px + 24, aura_h = pet_px + 14;
  aura_obj = box(scr, g_base_pet_x - 12, g_base_pet_y - 4, aura_w, aura_h, 0xffd86a, 0, aura_w / 2);
  lv_obj_set_style_border_width(aura_obj, 2, 0);
  lv_obj_set_style_border_color(aura_obj, lv_color_hex(0xffd86a), 0);
  lv_obj_add_flag(aura_obj, LV_OBJ_FLAG_HIDDEN);

  int sh_w = pet_px * 3 / 4, sh_h = clamp_ui(pet_px / 6, 12, 20);
  shadow_obj = box(scr, (g_W - sh_w) / 2, g_base_pet_y + pet_px - sh_h / 2 - 4, sh_w, sh_h, 0x000000, 95, sh_h / 2);
  lv_obj_add_flag(shadow_obj, LV_OBJ_FLAG_HIDDEN);

  // Sprite thú / trứng
  pet_img = lv_image_create(scr);
  lv_obj_set_pos(pet_img, g_base_pet_x, g_base_pet_y);
  lv_image_set_pivot(pet_img, 0, 0);

  // Vùng chạm rộng để gõ trứng / vuốt ve thú thật nhạy
  pet_hit = mk(scr, g_base_pet_x - 14, g_hud_h + 4, pet_px + 28, g_stage_h - 8);
  lv_obj_add_flag(pet_hit, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(pet_hit, [](lv_event_t*) {
    if (bt.on || p2p_ovl || ovl) return;
    const PetSave* active = active_ptr();
    if (!active) return;
    if (active->phase == PH_EGG) {
      anim_shake_x(pet_img, g_base_pet_x, 9);
      if (A.knock_egg) A.knock_egg();
    } else if (active->phase == PH_PET) {
      if (!active->sleeping) {
        anim_hop(pet_img, g_base_pet_y, clamp_ui(sy(16), 10, 22), 260);
        show_fx_float("Yêu!", 0xff6b9d, g_W / 2 - 14, g_base_pet_y);
        const SpeciesDef* d = species_def(active->species);
        if (d) audio::play_cry(d->type, d->stage);
        if (A.pet_touch) A.pet_touch();
      } else {
        toast("Thú đang ngủ say…");
      }
    }
  }, LV_EVENT_CLICKED, nullptr);

  // Pill trạng thái (đói / ngủ / ốm) + hiệu ứng bay lên
  lbl_info_pill = box(scr, 6, g_hud_h + 2, clamp_ui(g_W * 56 / 100, 140, 210), 20, 0x120c26, 180, 6);
  lv_obj_add_flag(lbl_info_pill, LV_OBJ_FLAG_HIDDEN);
  lbl_info = label(lbl_info_pill, 6, 2, "", 0xffd86a);
  fx_lbl = label(scr, g_W / 2, g_base_pet_y, "", 0xffd86a);
  lv_obj_add_flag(fx_lbl, LV_OBJ_FLAG_HIDDEN);

  // Thanh ấp trứng & nút "Gõ trứng" (chỉ hiện khi phase == PH_EGG)
  int ep_w = g_W - 16;
  int ep_h = 34;
  egg_panel = box(scr, 8, g_H - g_menu_h - ep_h - 4, ep_w, ep_h, 0x120c26, 210, 8);
  lv_obj_set_style_border_width(egg_panel, 1, 0);
  lv_obj_set_style_border_color(egg_panel, lv_color_hex(0xffd86a), 0);
  int eb_btn_w = clamp_ui(ep_w * 30 / 100, 72, 92);
  int eb_bar_w = ep_w - eb_btn_w - 22;
  egg_bar = lv_bar_create(egg_panel);
  lv_obj_set_pos(egg_bar, 8, 6);
  lv_obj_set_size(egg_bar, eb_bar_w, 10);
  lv_bar_set_range(egg_bar, 0, 100);
  lv_obj_set_style_bg_color(egg_bar, lv_color_hex(0x3a2a60), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(egg_bar, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_bg_color(egg_bar, lv_color_hex(0xffa83a), LV_PART_INDICATOR);
  egg_hint = label(egg_panel, 8, 17, "Chờ lâu: chỉ số cao!", 0xc9bff0);
  egg_btn = button(egg_panel, ep_w - eb_btn_w - 6, 4, eb_btn_w, 26, "Gõ trứng", [](lv_event_t*) {
    if (bt.on || p2p_ovl || ovl) return;
    anim_shake_x(pet_img, g_egg_x, 10);
    if (A.knock_egg) A.knock_egg();
  }, nullptr, 0xc96a1a, 0xffd86a);
  lv_obj_add_flag(egg_panel, LV_OBJ_FLAG_HIDDEN);

  // Top HUD (tự co giãn theo g_W x g_hud_h)
  lv_obj_t* hud = box(scr, 0, 0, g_W, g_hud_h, 0x120c26, 205, 0);
  lv_obj_set_style_border_width(hud, 1, 0);
  lv_obj_set_style_border_side(hud, LV_BORDER_SIDE_BOTTOM, 0);
  lv_obj_set_style_border_color(hud, lv_color_hex(0x5c48a8), 0);

  lbl_name = label(hud, 6, 2, "Linh Thú", 0xffffff);
  lbl_coin = label(hud, g_W - (MP ? 142 : 96), 2, "", 0xffd86a);
  if (MP) {
    button(hud, g_W - 50, 2, 46, 19, "Thú", [](lv_event_t*) {
      if (bt.on) return;
      g_picking_for_rematch = false;
      select_pet_menu_locked();
    }, nullptr, 0x4a2d9c, 0xa892f0);
  }

  static const uint32_t bc[5] = {0xff7a4a, 0xffd83a, 0x5aa5ff, 0x6ee7ff, 0x6ee7a0};
  int bar_gap = 4;
  int bar_w = (g_W - 12 - bar_gap * 4) / 5;
  int bar_y = g_hud_h - 11;
  for (int i = 0; i < 5; i++) {
    bars[i] = lv_bar_create(hud);
    lv_obj_set_pos(bars[i], 6 + i * (bar_w + bar_gap), bar_y);
    lv_obj_set_size(bars[i], bar_w, 7);
    lv_bar_set_range(bars[i], 0, 1000);
    lv_obj_set_style_radius(bars[i], 3, LV_PART_MAIN);
    lv_obj_set_style_radius(bars[i], 3, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(bars[i], lv_color_hex(0x2a1f4a), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(bars[i], LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(bars[i], lv_color_hex(bc[i]), LV_PART_INDICATOR);
  }

  // Bottom 6 Action Slots (tự chia đều theo g_W)
  menu = box(scr, 0, g_H - g_menu_h, g_W, g_menu_h, 0x120c26, 225, 0);
  lv_obj_set_style_border_width(menu, 1, 0);
  lv_obj_set_style_border_side(menu, LV_BORDER_SIDE_TOP, 0);
  lv_obj_set_style_border_color(menu, lv_color_hex(0x6e56c2), 0);

  static const char* ic[6] = {"icon_food", "icon_play", "icon_train", "icon_battle", "icon_sleep", "icon_bath"};
  static const char* menu_labels[6] = {"Túi", "Chơi", "Tập", "Đấu", "Ngủ", "Tắm"};
  static const uint32_t slot_border[6] = {0xe88a54, 0xffd84a, 0x5aa5ff, 0xff5a6a, 0x9b80e8, 0x6ee7ff};

  int m_gap = 2;
  int slot_w = (g_W - 6 - m_gap * 5) / 6;
  int slot_h = g_menu_h - 6;
  for (int i = 0; i < 6; i++) {
    lv_obj_t* b = box(menu, 3 + i * (slot_w + m_gap), 3, slot_w, slot_h, 0x2a1d5c, LV_OPA_COVER, 6);
    lv_obj_set_style_border_width(b, 2, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(slot_border[i]), 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x5239a8), LV_STATE_PRESSED);
    lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);

    if (slot_h >= 38) {
      lv_obj_t* im = lv_image_create(b);
      if (const lv_image_dsc_t* d = assets::get(ic[i])) {
        lv_image_set_src(im, d);
        lv_image_set_scale(im, 256);
      }
      lv_obj_align(im, LV_ALIGN_TOP_MID, 0, 2);
      lv_obj_t* lbl = label(b, 0, 0, menu_labels[i], 0xffffff);
      lv_obj_align(lbl, LV_ALIGN_BOTTOM_MID, 0, -1);
      menu_lbls[i] = lbl;
    } else {
      lv_obj_t* lbl = label(b, 0, 0, menu_labels[i], 0xffffff);
      lv_obj_center(lbl);
      menu_lbls[i] = lbl;
    }

    lv_obj_add_event_cb(b, [](lv_event_t* e) {
      if (bt.on || p2p_ovl) return;
      switch ((int)(intptr_t)lv_event_get_user_data(e)) {
        case 0: item_menu(); break;
        case 1: if (A.play) A.play(); break;
        case 2: train_menu(); break;
        case 3: battle_menu(); break;
        case 4: if (A.sleep_toggle) A.sleep_toggle(); break;
        case 5: if (A.use_item) A.use_item(5); break;
      }
    }, LV_EVENT_CLICKED, (void*)(intptr_t)i);
  }

  // Toast pill
  int tw = clamp_ui(g_W - 28, 180, 300);
  toast_pill = box(scr, (g_W - tw) / 2, g_H - g_menu_h - 32, tw, 26, 0x1a1038, 240, 8);
  lv_obj_set_style_border_width(toast_pill, 1, 0);
  lv_obj_set_style_border_color(toast_pill, lv_color_hex(0xffd86a), 0);
  toast_lbl = label(toast_pill, 0, 0, "", 0xffd86a);
  lv_obj_center(toast_lbl);
  lv_obj_add_flag(toast_pill, LV_OBJ_FLAG_HIDDEN);

  lvgl_port_unlock();
}

void notify_action_anim(const char* pose, int duration_ms) {
  lvgl_port_lock(0);
  strncpy(g_action_pose, pose, sizeof(g_action_pose) - 1);
  g_action_anim_until_ms = now_ms() + duration_ms;
  if (P && P->phase == PH_PET && !bt.on) {
    if (!strcmp(pose, "eat")) {
      anim_hop(pet_img, g_base_pet_y, 8, 200);
      show_fx_float("Ngon!", 0xffa85a, 140, 56);
    } else if (!strcmp(pose, "happy")) {
      anim_hop(pet_img, g_base_pet_y, 18, 300);
      show_fx_float("Vui!", 0xffd86a, 146, 54);
    } else if (!strcmp(pose, "bath")) {
      anim_shake_x(pet_img, g_base_pet_x, 5);
      show_fx_float("Sạch!", 0x6ee7ff, 142, 54);
    } else if (!strcmp(pose, "win")) {
      anim_hop(pet_img, g_base_pet_y, 20, 320);
      show_fx_float("Tuyệt!", 0xffd86a, 140, 50);
    }
    set_pose(pet_img, P->species, strcmp(pose, "bath") == 0 ? "happy" : pose, g_pet_scale);
    strncpy(cur_pose, pose, 15);
  }
  lvgl_port_unlock();
}

// ---------- Cập nhật màn hình chính (1 giây/lần) ----------
void refresh(int64_t now, bool wifi, bool ws, const PetSave& snap) {
  if (!MP && !P) return;
  lvgl_port_lock(0);
  int act_idx = MP ? MP->active_pet : 0;
  if (MP) {
    if (act_idx < 0 || act_idx >= kMaxPets) act_idx = 0;
    P = &MP->pets[act_idx];
    *P = snap;
  } else if (P) {
    *P = snap;
  }

  if (!bt.on && P) {
    // 1. Cập nhật background theo giờ
    const char* s = scene_for(now);
    if (strcmp(s, cur_bg) != 0) {
      if (const lv_image_dsc_t* d = assets::get(s)) {
        if (!cur_bg[0]) {
          lv_image_set_src(bgA, d);
          lv_obj_set_style_opa(bgB, 0, 0);
        } else {
          lv_image_set_src(bgB, d);
          lv_obj_set_style_opa(bgB, 0, 0);
          lv_anim_t a; lv_anim_init(&a); lv_anim_set_var(&a, bgB);
          lv_anim_set_values(&a, 0, 255); lv_anim_set_duration(&a, 1600);
          lv_anim_set_exec_cb(&a, [](void* o, int32_t v) { lv_obj_set_style_opa((lv_obj_t*)o, (lv_opa_t)v, 0); });
          lv_anim_set_user_data(&a, (void*)d);
          lv_anim_set_completed_cb(&a, [](lv_anim_t* an) {
            lv_image_set_src(bgA, (const lv_image_dsc_t*)lv_anim_get_user_data(an));
            lv_obj_set_style_opa(bgB, 0, 0);
          });
          lv_anim_start(&a);
        }
      }
      strncpy(cur_bg, s, 15);
    }

    // Reset cache pose khi chuyển phase hoặc đổi thú
    if (cur_phase != P->phase || cur_active_idx != act_idx) {
      cur_phase = P->phase;
      cur_active_idx = act_idx;
      cur_species = -1;
      cur_pose[0] = 0;
    }

    if (P->phase == PH_NONE) {
      if (!ovl && !p2p_ovl) choose_egg();
      lv_label_set_text(lbl_name, "Chọn trứng");
      lv_obj_add_flag(pet_img, LV_OBJ_FLAG_HIDDEN);
      lv_obj_add_flag(shadow_obj, LV_OBJ_FLAG_HIDDEN);
      lv_obj_add_flag(aura_obj, LV_OBJ_FLAG_HIDDEN);
      lv_obj_add_flag(egg_panel, LV_OBJ_FLAG_HIDDEN);
      lv_obj_add_flag(lbl_info_pill, LV_OBJ_FLAG_HIDDEN);
    }
    else if (P->phase == PH_EGG) {
      lv_obj_remove_flag(pet_img, LV_OBJ_FLAG_HIDDEN);
      lv_obj_remove_flag(shadow_obj, LV_OBJ_FLAG_HIDDEN);
      lv_obj_add_flag(aura_obj, LV_OBJ_FLAG_HIDDEN);
      lv_obj_remove_flag(egg_panel, LV_OBJ_FLAG_HIDDEN);

      static const char* eg[6] = {"fire", "water", "wood", "electric", "earth", "wind"};
      int crack = calc_egg_crack(*P);
      const char* est = (crack >= 2) ? "crack" : ((now % 3 == 0) ? "wobble_l" : (now % 3 == 1) ? "wobble_r" : "idle");
      char n[40];
      snprintf(n, sizeof n, "egg_%s_%s", eg[P->egg_type % 6], est);
      if (const lv_image_dsc_t* d = assets::get(n)) {
        lv_image_set_src(pet_img, d);
        lv_image_set_scale(pet_img, g_egg_scale);
        lv_obj_set_pos(pet_img, g_egg_x, g_egg_y);
      }

      int total_s = P->hatch_total_s ? P->hatch_total_s : bal::kHatchSeconds;
      int pct = (total_s - (P->hatch_left_s > 0 ? P->hatch_left_s : 0)) * 100 / total_s;
      int wait_pct = P->incubate_s * 100 / total_s;
      lv_bar_set_value(egg_bar, pct, LV_ANIM_ON);

      char t[64];
      snprintf(t, sizeof t, "Trứng %s · %d:%02d", kLineNames[P->egg_type % 6],
               (int)(P->hatch_left_s / 60), (int)(P->hatch_left_s % 60));
      lv_label_set_text(lbl_name, t);

      char h[64];
      snprintf(h, sizeof h, "Nứt %d/3 · Chờ %d%%", crack, wait_pct);
      lv_label_set_text(egg_hint, h);

      lv_label_set_text(lbl_info, wait_pct >= 60 ? "Trứng rất khỏe!" : "Ấp lâu -> chỉ số cao");
      lv_obj_remove_flag(lbl_info_pill, LV_OBJ_FLAG_HIDDEN);
      for (int i = 0; i < 5; i++) lv_bar_set_value(bars[i], 0, LV_ANIM_OFF);
      if (menu_lbls[4]) lv_label_set_text(menu_lbls[4], "Ngủ");
    }
    else {
      // Phase == PH_PET: luôn HIỂN THỊ rõ linh thú + bóng + aura nếu thú đặc biệt!
      lv_obj_remove_flag(pet_img, LV_OBJ_FLAG_HIDDEN);
      lv_obj_remove_flag(shadow_obj, LV_OBJ_FLAG_HIDDEN);
      lv_obj_add_flag(egg_panel, LV_OBJ_FLAG_HIDDEN);

      if (P->rarity >= 2) {
        lv_obj_remove_flag(aura_obj, LV_OBJ_FLAG_HIDDEN);
        uint32_t ac = (P->rarity >= 3) ? 0x6ee7ff : 0xffd86a;
        lv_obj_set_style_border_color(aura_obj, lv_color_hex(ac), 0);
        lv_obj_set_style_bg_color(aura_obj, lv_color_hex(ac), 0);
        lv_obj_set_style_bg_opa(aura_obj, (now % 2) ? 45 : 20, 0);
      } else {
        lv_obj_add_flag(aura_obj, LV_OBJ_FLAG_HIDDEN);
      }

      int hunger = need_pts(*P, N_HUNGER);
      int happy  = need_pts(*P, N_HAPPY);
      int energy = need_pts(*P, N_ENERGY);
      int clean  = need_pts(*P, N_CLEAN);
      bool all_great = (hunger > 700 && happy > 700 && clean > 700 && energy > 500 && !P->sick);

      // Xác định pose sinh động
      const char* pose = "idle0";
      if (now_ms() < g_action_anim_until_ms && g_action_pose[0]) {
        pose = (strcmp(g_action_pose, "bath") == 0) ? "happy" : g_action_pose;
      } else if (P->sleeping) {
        pose = "sleep";
        if (now % 3 == 0) show_fx_float("Zzz", 0xa8c8ff, 186, 62);
      } else if (P->sick || hunger < 200 || happy < 150 || clean < 150) {
        pose = "sad";
        if (now % 4 == 0 && hunger < 200) show_fx_float("Đói!", 0xff9a5a, 134, 56);
        else if (now % 4 == 2 && clean < 150) show_fx_float("Bẩn!", 0x8fd3ff, 134, 56);
      } else if (energy < 180) {
        pose = (now % 2) ? "blink" : "sad";
      } else {
        g_blink_tick = (g_blink_tick + 1) % 6;
        if (g_blink_tick == 4) pose = "blink";
        else if (all_great && (now % 4 == 0)) pose = "happy";
        else pose = (now % 2) ? "idle1" : "idle0";
      }

      if (cur_species != P->species || strcmp(cur_pose, pose) != 0) {
        set_pose(pet_img, P->species, pose, g_pet_scale);
        cur_species = P->species;
        strncpy(cur_pose, pose, 15);
      }
      // Thở / nhấp nhô mượt mà
      if (!P->sleeping && now_ms() >= g_action_anim_until_ms) {
        int bob = (now % 2) ? 3 : 0;
        lv_obj_set_pos(pet_img, g_base_pet_x, g_base_pet_y - bob);
      } else if (P->sleeping) {
        int bob = (now % 2) ? 1 : 0;
        lv_obj_set_pos(pet_img, g_base_pet_x, g_base_pet_y + 4 - bob);
      }

      char nm[48];
      snprintf(nm, sizeof nm, "%s%s Lv%d", P->rarity >= 2 ? "*" : "", P->name, P->lvl);
      lv_label_set_text(lbl_name, nm);

      for (int i = 0; i < 5; i++) lv_bar_set_value(bars[i], need_pts(*P, i), LV_ANIM_OFF);

      char st[64] = "";
      if (P->sleeping) snprintf(st, sizeof st, "Đang ngủ…");
      else if (P->sick) snprintf(st, sizeof st, "Ốm · cần Thuốc Bổ!");
      else if (hunger < 200) snprintf(st, sizeof st, "Bụng đói meo…");
      else if (clean < 150) snprintf(st, sizeof st, "Cần tắm rửa!");
      else if (happy < 150) snprintf(st, sizeof st, "Hơi buồn… chơi đi!");
      else if (energy < 180) snprintf(st, sizeof st, "Mệt · cho đi ngủ");
      else if (all_great) snprintf(st, sizeof st, "%s · Rất vui!", rarity_name(P->rarity));
      if (st[0]) {
        lv_label_set_text(lbl_info, st);
        lv_obj_remove_flag(lbl_info_pill, LV_OBJ_FLAG_HIDDEN);
      } else {
        lv_obj_add_flag(lbl_info_pill, LV_OBJ_FLAG_HIDDEN);
      }
      if (menu_lbls[4]) lv_label_set_text(menu_lbls[4], P->sleeping ? "Dậy" : "Ngủ");
    }

    uint32_t coins = MP ? MP->coins : P->coins;
    char c[28];
    snprintf(c, sizeof c, "%u TQ %s%s", (unsigned)coins, wifi ? "W" : "-", ws ? "S" : "-");
    lv_label_set_text(lbl_coin, c);

    audio::set_mute(P->sleeping);
    lv_obj_set_style_bg_opa(menu, P->sleeping ? 160 : 225, 0);
  }
  lvgl_port_unlock();
}

void toast(const char* m) {
  lvgl_port_lock(0);
  if (!toast_pill || !toast_lbl) { lvgl_port_unlock(); return; }
  lv_label_set_text(toast_lbl, m);
  lv_obj_center(toast_lbl);
  lv_obj_remove_flag(toast_pill, LV_OBJ_FLAG_HIDDEN);
  if (toast_timer) { lv_timer_delete(toast_timer); toast_timer = nullptr; }
  toast_timer = lv_timer_create([](lv_timer_t* tm) {
    if (toast_pill) lv_obj_add_flag(toast_pill, LV_OBJ_FLAG_HIDDEN);
    toast_timer = nullptr;
    lv_timer_delete(tm);
  }, 2200, nullptr);
  lvgl_port_unlock();
}

bool in_battle() { return bt.on; }
bool in_post_battle() { return bt.on && bt.post; }

// ---------- Sàn đấu (rõ nét, màu tối chuẩn, animation mượt, có rematch & đổi thú!) ----------
namespace {

static void bt_update_hp(int sc, int hp) {
  if (hp < 0) hp = 0;
  bt.cur_hp[sc] = hp;
  if (bt.hp[sc]) {
    lv_bar_set_value(bt.hp[sc], hp, LV_ANIM_ON);
    int pct = bt.max_hp[sc] > 0 ? hp * 100 / bt.max_hp[sc] : 0;
    uint32_t col = pct > 50 ? 0x4cc45a : pct > 25 ? 0xffc83a : 0xff4a4a;
    lv_obj_set_style_bg_color(bt.hp[sc], lv_color_hex(col), LV_PART_INDICATOR);
  }
  if (bt.hp_txt[sc]) {
    char b[24];
    snprintf(b, sizeof b, "%d/%d", hp, bt.max_hp[sc]);
    lv_label_set_text(bt.hp_txt[sc], b);
  }
}

static void bt_update_sp(int sc, int sp) {
  if (sp < 0) sp = 0;
  if (sp > 100) sp = 100;
  bt.cur_sp[sc] = sp;
  if (bt.sp_bar[sc]) {
    lv_bar_set_value(bt.sp_bar[sc], sp, LV_ANIM_ON);
    uint32_t col = (sp >= 70) ? 0x6ee7ff : (sp >= 45) ? 0xffd83a : 0x5b7cfa;
    lv_obj_set_style_bg_color(bt.sp_bar[sc], lv_color_hex(col), LV_PART_INDICATOR);
  }
}

static bool g_auto_battle = false;

static void bt_sync_auto_btn() {
  if (!bt.auto_btn || !bt.auto_lbl) return;
  lv_label_set_text(bt.auto_lbl, g_auto_battle ? "Tự:ON" : "Tự:OFF");
  lv_obj_set_style_bg_color(bt.auto_btn, lv_color_hex(g_auto_battle ? 0x1c7a5c : 0x3a2e68), 0);
  lv_obj_set_style_border_color(bt.auto_btn, lv_color_hex(g_auto_battle ? 0x6ee7a0 : 0x8d72e8), 0);
}

static void bt_text(const char* t) {
  if (bt.log) lv_label_set_text(bt.log, t);
}

static void bt_float(int sc, const char* txt, uint32_t col) {
  if (!bt.flt[sc]) return;
  int x = bt.base_x[sc] + bt.spr_px[sc] / 4;
  int y = bt.base_y[sc] + 4;
  lv_label_set_text(bt.flt[sc], txt);
  lv_obj_set_style_text_color(bt.flt[sc], lv_color_hex(col), 0);
  lv_obj_set_pos(bt.flt[sc], x, y);
  lv_obj_remove_flag(bt.flt[sc], LV_OBJ_FLAG_HIDDEN);
  anim_y(bt.flt[sc], y, y - 22, 650);
}

static void bt_clear_skills() {
  for (int i = 0; i < 5; i++) {
    if (bt.skills[i]) { lv_obj_delete(bt.skills[i]); bt.skills[i] = nullptr; }
  }
}

static void bt_show_end_panel() {
  bt.post = true;
  bt_clear_skills();
  if (bt.end_box) { lv_obj_delete(bt.end_box); bt.end_box = nullptr; }

  int eh = bt.console_h - 20;
  bt.end_box = mk(bt.console, 0, 20, g_W, eh);
  char msg[80];
  if (bt.end_won) snprintf(msg, sizeof msg, "CHIẾN THẮNG!  +%d XP  +%d TQ", bt.end_xp, bt.end_coins);
  else snprintf(msg, sizeof msg, "THẤT BẠI…  +%d XP  +%d TQ", bt.end_xp, bt.end_coins);
  lv_obj_t* r = label(bt.end_box, 0, 0, msg, bt.end_won ? 0xffd86a : 0xff8080);
  lv_obj_align(r, LV_ALIGN_TOP_MID, 0, 0);

  bt.peer_note = label(bt.end_box, 0, 0, bt.is_p2p ? "Chọn hành động (P2P LAN):" : "Chọn hành động:", 0xc9bff0);
  lv_obj_align(bt.peer_note, LV_ALIGN_TOP_MID, 0, eh >= 60 ? 16 : 14);

  int gap = 5;
  int bw = (g_W - 12 - gap * 2) / 3;
  int bh = clamp_ui(eh - 34, 22, 28);
  int by = eh - bh - 2;

  button(bt.end_box, 6, by, bw, bh, "Đấu lại", [](lv_event_t*) {
    audio::play(audio::Sfx::Rematch);
    if (bt.peer_note) lv_label_set_text(bt.peer_note, "Đang gửi yêu cầu đấu lại…");
    if (A.battle_rematch) A.battle_rematch();
  }, nullptr, 0x1c7a5c, 0x52e0a8);

  button(bt.end_box, 6 + bw + gap, by, bw, bh, "Đổi thú", [](lv_event_t*) {
    audio::play(audio::Sfx::Tap);
    if (A.battle_switch_pet) A.battle_switch_pet();
  }, nullptr, 0x2d6a9c, 0x6aa5ff);

  button(bt.end_box, 6 + 2 * (bw + gap), by, bw, bh, "Về nhà", [](lv_event_t*) {
    audio::play(audio::Sfx::Tap);
    if (A.battle_leave) A.battle_leave();
  }, nullptr, 0x9c2d4a, 0xe87a98);
}

static void bt_step(lv_timer_t*) {
  if (!bt.on) return;
  if (evq.empty()) {
    if (bt.pending_end && !bt.post) {
      bt.pending_end = false;
      bt_show_end_panel();
    }
    return;
  }
  Ev e = evq.front();
  evq.pop_front();
  char t[96];
  int sc = (e.side == bt.side) ? 0 : 1;

  auto cx = [](int s) { return bt.base_x[s] + bt.spr_px[s] / 2; };
  auto cy = [](int s) { return bt.base_y[s] + bt.spr_px[s] / 2; };

  if (!strcmp(e.e, "use")) {
    const SkillDef* k = skill_def(e.a);
    snprintf(t, sizeof t, "%s dùng %s!", sc ? "Đối thủ" : "Bạn", k ? k->name : (e.a == 0 ? "Vùng Vẫy" : "?"));
    bt_text(t);
    set_pose(bt.img[sc], bt.species[sc], "attack", bt.spr_scale[sc]);
    int dx = sc ? -sx(34) : sx(34);
    int dy = sc ? sy(10) : -sy(10);
    anim_x(bt.img[sc], bt.base_x[sc], bt.base_x[sc] + dx, 140);
    anim_y(bt.img[sc], bt.base_y[sc], bt.base_y[sc] + dy, 140);
    anim_x(bt.img[sc], bt.base_x[sc] + dx, bt.base_x[sc], 160, 170);
    anim_y(bt.img[sc], bt.base_y[sc] + dy, bt.base_y[sc], 160, 170);
    skill_fx::Ctx fxc = {bt.fx_layer, bt.root, g_W, bt.arena_h, cx(sc), cy(sc), cx(1 - sc), cy(1 - sc), sc == 1};
    skill_fx::play(fxc, e.a);
    audio::play(audio::Sfx::Attack);
  }
  else if (!strcmp(e.e, "hit")) {
    bt_update_hp(sc, e.b);
    snprintf(t, sizeof t, "-%d HP%s%s", e.a,
             e.c & 1 ? " CHÍ MẠNG!" : "",
             e.c & 2 ? " Khắc hệ!" : e.c & 4 ? " Giảm dmg" : "");
    bt_text(t);
    char fb[24];
    snprintf(fb, sizeof fb, "-%d%s", e.a, (e.c & 1) ? "!" : "");
    bt_float(sc, fb, (e.c & 1) ? 0xffd83a : 0xff5a5a);
    set_pose(bt.img[sc], bt.species[sc], "hurt", bt.spr_scale[sc]);
    anim_shake_x(bt.img[sc], bt.base_x[sc], (e.c & 1) ? 11 : 7);
    anim_flash_recolor(bt.img[sc], 0xff2a2a);
    skill_fx::play_impact(bt.fx_layer, bt.root, g_W, bt.arena_h, cx(sc), cy(sc), (e.c & 1) != 0, (e.c & 2) != 0);
    audio::play((e.c & 1) ? audio::Sfx::Crit : audio::Sfx::Hit);
  }
  else if (!strcmp(e.e, "sp")) {
    bt_update_sp(sc, e.a);
  }
  else if (!strcmp(e.e, "miss")) {
    bt_text("Đòn đánh trượt!");
    bt_float(1 - sc, "TRƯỢT!", 0xc8c8d8);
    set_pose(bt.img[sc], bt.species[sc], "idle0", bt.spr_scale[sc]);
    audio::play(audio::Sfx::Miss);
  }
  else if (!strcmp(e.e, "heal")) {
    bt_update_hp(sc, e.b);
    bt_float(sc, "+HP", 0x6ee7a0);
    bt_text(sc ? "Đối thủ hồi máu!" : "Bạn hồi máu!");
    anim_flash_recolor(bt.img[sc], 0x4cc45a);
    skill_fx::play_heal(bt.fx_layer, g_W, bt.arena_h, cx(sc), cy(sc));
    audio::play(audio::Sfx::Heal);
  }
  else if (!strcmp(e.e, "recoil") || !strcmp(e.e, "dot")) {
    bt_update_hp(sc, e.b);
    bt_float(sc, !strcmp(e.e, "dot") ? "BỎNG!" : "DỘI!", 0xff8a3a);
    anim_shake_x(bt.img[sc], bt.base_x[sc], 5);
    if (!strcmp(e.e, "dot")) skill_fx::play_burn_dot(bt.fx_layer, g_W, bt.arena_h, cx(sc), cy(sc));
    else skill_fx::play_impact(bt.fx_layer, bt.root, g_W, bt.arena_h, cx(sc), cy(sc), false, false);
    audio::play(audio::Sfx::Hit);
  }
  else if (!strcmp(e.e, "stat")) {
    bool up = (e.a > 0);
    bt_float(sc, up ? "+CAP" : "-CAP", up ? 0x6ee7ff : 0xffa040);
    snprintf(t, sizeof t, "%s %s %s", sc ? "Đối thủ" : "Bạn", up ? "tăng" : "giảm", e.s);
    bt_text(t);
    skill_fx::play_stat(bt.fx_layer, g_W, bt.arena_h, cx(sc), cy(sc), up);
    audio::play(up ? audio::Sfx::Buff : audio::Sfx::Debuff);
  }
  else if (!strcmp(e.e, "status")) {
    if (bt.st[sc]) {
      const char* lb = !strcmp(e.s, "burn") ? "BỎNG" : !strcmp(e.s, "paralysis") ? "TÊ" : "NGỦ";
      uint32_t col = !strcmp(e.s, "burn") ? 0xff6a2a : !strcmp(e.s, "paralysis") ? 0xffd83a : 0x8aa8ff;
      lv_label_set_text(bt.st[sc], lb);
      lv_obj_set_style_text_color(bt.st[sc], lv_color_hex(col), 0);
      lv_obj_remove_flag(bt.st[sc], LV_OBJ_FLAG_HIDDEN);
    }
    skill_fx::play_status(bt.fx_layer, g_W, bt.arena_h, cx(sc), cy(sc), e.s);
    audio::play(audio::Sfx::Debuff);
  }
  else if (!strcmp(e.e, "skip")) {
    bt_text(e.a ? "Bị tê liệt, mất lượt!" : "Đang ngủ gục…");
    set_pose(bt.img[sc], bt.species[sc], e.a ? "sad" : "sleep", bt.spr_scale[sc]);
    audio::play(audio::Sfx::Error);
  }
  else if (!strcmp(e.e, "wake")) {
    if (bt.st[sc]) lv_obj_add_flag(bt.st[sc], LV_OBJ_FLAG_HIDDEN);
    bt_text("Đã tỉnh giấc!");
    audio::play(audio::Sfx::Wake);
  }
  else if (!strcmp(e.e, "faint")) {
    bt_text(sc ? "Đối thủ gục ngã!" : "Linh thú gục ngã!");
    anim_y(bt.img[sc], bt.base_y[sc], bt.base_y[sc] + 24, 420);
    lv_obj_set_style_opa(bt.img[sc], 85, 0);
    audio::play(audio::Sfx::Faint);
  }
  else if (!strcmp(e.e, "end")) {
    int win_sc = (e.side == bt.side) ? 0 : 1;
    set_pose(bt.img[win_sc], bt.species[win_sc], "win", bt.spr_scale[win_sc]);
    anim_hop(bt.img[win_sc], bt.base_y[win_sc], 14, 340);
  }
  else if (!strcmp(e.e, "turn")) {
    for (int i = 0; i < 2; i++) {
      if (bt.cur_hp[i] > 0) set_pose(bt.img[i], bt.species[i], "idle0", bt.spr_scale[i]);
    }
  }
}

}  // namespace

void battle_close() {
  lvgl_port_lock(0);
  if (bt.auto_t) { lv_timer_delete(bt.auto_t); bt.auto_t = nullptr; }
  if (bt.t) { lv_timer_delete(bt.t); bt.t = nullptr; }
  if (bt.root) { lv_obj_delete(bt.root); bt.root = nullptr; }
  bt.fx_layer = nullptr;
  skill_fx::reset();
  memset(bt.skills, 0, sizeof bt.skills);
  bt.auto_btn = nullptr;
  bt.auto_lbl = nullptr;
  bt.end_box = nullptr;
  bt.peer_note = nullptr;
  bt.on = false;
  bt.post = false;
  bt.pending_end = false;
  evq.clear();
  cur_species = -1;
  cur_pose[0] = 0;
  lvgl_port_unlock();
}

void battle_begin(int id, int side, cJSON* info, const char* opp, bool is_p2p) {
  lvgl_port_lock(0);
  close_overlay();
  if (p2p_anim_timer) { lv_timer_delete(p2p_anim_timer); p2p_anim_timer = nullptr; }
  if (p2p_ovl) { lv_obj_delete(p2p_ovl); p2p_ovl = nullptr; p2p_lbl = nullptr; p2p_ring = nullptr; }

  if (bt.auto_t) { lv_timer_delete(bt.auto_t); bt.auto_t = nullptr; }
  if (bt.t) { lv_timer_delete(bt.t); bt.t = nullptr; }
  if (bt.root) { lv_obj_delete(bt.root); bt.root = nullptr; }
  bt.fx_layer = nullptr;
  skill_fx::reset();

  bt = Battle{};
  bt.on = true;
  bt.is_p2p = is_p2p;
  bt.auto_on = g_auto_battle;
  bt.id = id;
  bt.side = side;
  bt.console_h = clamp_ui(sy(86), 64, 100);
  bt.arena_h = g_H - bt.console_h;
  if (bt.arena_h < 90) bt.arena_h = 90;

  int ref = g_W < bt.arena_h * 2 ? g_W : bt.arena_h * 2;
  int my_px = clamp_ui(ref * 30 / 100, 58, 118);
  int opp_px = clamp_ui(my_px * 90 / 100, 52, 106);
  bt.spr_px[0] = my_px;
  bt.spr_px[1] = opp_px;
  bt.spr_scale[0] = my_px * 256 / 64;
  bt.spr_scale[1] = opp_px * 256 / 64;
  bt.base_x[0] = clamp_ui(sx(20), 6, 36);
  bt.base_y[0] = bt.arena_h - my_px - 2;
  bt.base_x[1] = g_W - opp_px - clamp_ui(sx(20), 6, 36);
  bt.base_y[1] = clamp_ui(sy(10), 4, 20);
  evq.clear();

  // Nền sàn đấu tự co giãn theo g_W x g_H
  bt.root = box(scr, 0, 0, g_W, g_H, 0x160f2e, LV_OPA_COVER, 0);
  if (const lv_image_dsc_t* d = assets::get("bg_arena")) {
    lv_obj_t* b = lv_image_create(bt.root);
    lv_image_set_src(b, d);
    fit_bg_image(b);
  }

  int hud_w = clamp_ui(g_W * 48 / 100, 110, 200);
  int hud_h = clamp_ui(bt.arena_h * 29 / 100, 36, 46);
  for (int sc = 0; sc < 2; sc++) {
    cJSON* item = cJSON_GetArrayItem(info, sc == 0 ? side : 1 - side);
    bt.species[sc] = item && cJSON_GetObjectItem(item, "species") ? cJSON_GetObjectItem(item, "species")->valueint : 1;
    bt.max_hp[sc]  = item && cJSON_GetObjectItem(item, "max") ? cJSON_GetObjectItem(item, "max")->valueint : 100;
    bt.cur_hp[sc]  = item && cJSON_GetObjectItem(item, "hp") ? cJSON_GetObjectItem(item, "hp")->valueint : bt.max_hp[sc];
    int lvl = item && cJSON_GetObjectItem(item, "lvl") ? cJSON_GetObjectItem(item, "lvl")->valueint : 1;

    // Bóng dưới chân mỗi thú
    int sh_w = bt.spr_px[sc] * 3 / 4;
    int sh_h = clamp_ui(bt.spr_px[sc] / 6, 10, 16);
    bt.shadow[sc] = box(bt.root, bt.base_x[sc] + (bt.spr_px[sc] - sh_w) / 2,
                        bt.base_y[sc] + bt.spr_px[sc] - sh_h, sh_w, sh_h, 0x000000, 110, sh_h / 2);

    // Sprite thú
    bt.img[sc] = lv_image_create(bt.root);
    lv_obj_set_pos(bt.img[sc], bt.base_x[sc], bt.base_y[sc]);
    lv_image_set_pivot(bt.img[sc], 0, 0);
    set_pose(bt.img[sc], bt.species[sc], "idle0", bt.spr_scale[sc]);

    // Thẻ HUD tối bán trong suốt (đối thủ trên-trái, mình dưới-phải)
    int hx = sc ? 4 : g_W - hud_w - 4;
    int hy = sc ? 4 : bt.arena_h - hud_h - 4;
    bt.hud[sc] = box(bt.root, hx, hy, hud_w, hud_h, 0x120c26, 225, 8);
    lv_obj_set_style_border_width(bt.hud[sc], 2, 0);
    lv_obj_set_style_border_color(bt.hud[sc], lv_color_hex(sc ? 0xff6a6a : 0x52e0a8), 0);

    const PetSave* act = active_ptr();
    const char* my_name = (act && act->phase == PH_PET) ? act->name : "Bạn";
    char nm[48];
    snprintf(nm, sizeof nm, "%s Lv%d", sc ? (opp ? opp : "Địch") : my_name, lvl);
    bt.nm[sc] = label(bt.hud[sc], 5, 2, nm, 0xffffff);

    bt.st[sc] = label(bt.hud[sc], hud_w - 44, 2, "", 0xffd83a);
    lv_obj_add_flag(bt.st[sc], LV_OBJ_FLAG_HIDDEN);

    bt.hp[sc] = lv_bar_create(bt.hud[sc]);
    lv_obj_set_pos(bt.hp[sc], 5, hud_h - 22);
    lv_obj_set_size(bt.hp[sc], hud_w - 12, 6);
    lv_bar_set_range(bt.hp[sc], 0, bt.max_hp[sc] > 0 ? bt.max_hp[sc] : 1);
    lv_obj_set_style_radius(bt.hp[sc], 3, LV_PART_MAIN);
    lv_obj_set_style_radius(bt.hp[sc], 3, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(bt.hp[sc], lv_color_hex(0x2b2048), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(bt.hp[sc], LV_OPA_COVER, LV_PART_MAIN);

    bt.sp_bar[sc] = lv_bar_create(bt.hud[sc]);
    lv_obj_set_pos(bt.sp_bar[sc], 5, hud_h - 14);
    lv_obj_set_size(bt.sp_bar[sc], hud_w - 68, 4);
    lv_bar_set_range(bt.sp_bar[sc], 0, 100);
    lv_obj_set_style_radius(bt.sp_bar[sc], 2, LV_PART_MAIN);
    lv_obj_set_style_radius(bt.sp_bar[sc], 2, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(bt.sp_bar[sc], lv_color_hex(0x1f1938), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(bt.sp_bar[sc], LV_OPA_COVER, LV_PART_MAIN);

    bt.hp_txt[sc] = label(bt.hud[sc], hud_w - 60, hud_h - 16, "", 0xd8d0f0);
    bt_update_hp(sc, bt.cur_hp[sc]);
    int init_sp = item && cJSON_GetObjectItem(item, "sp") ? cJSON_GetObjectItem(item, "sp")->valueint : init_sp_for_species(bt.species[sc]);
    bt_update_sp(sc, init_sp);

    bt.flt[sc] = label(bt.root, bt.base_x[sc] + 12, bt.base_y[sc], "", 0xffd83a);
    lv_obj_add_flag(bt.flt[sc], LV_OBJ_FLAG_HIDDEN);
  }

  // Lớp hiệu ứng skill (tự co giãn theo g_W x bt.arena_h, dưới HUD / số sát thương / console)
  bt.fx_layer = mk(bt.root, 0, 0, g_W, bt.arena_h);
  lv_obj_remove_flag(bt.fx_layer, LV_OBJ_FLAG_CLICKABLE);
  skill_fx::reset();
  for (int sc = 0; sc < 2; sc++) {
    if (bt.hud[sc]) lv_obj_move_foreground(bt.hud[sc]);
    if (bt.flt[sc]) lv_obj_move_foreground(bt.flt[sc]);
  }

  // Console điều khiển phía dưới
  bt.console = box(bt.root, 0, bt.arena_h, g_W, bt.console_h, 0x120c26, 240, 0);
  lv_obj_set_style_border_width(bt.console, 2, 0);
  lv_obj_set_style_border_side(bt.console, LV_BORDER_SIDE_TOP, 0);
  lv_obj_set_style_border_color(bt.console, lv_color_hex(is_p2p ? 0x52e0a8 : 0xffd86a), 0);

  bt.log = label(bt.console, 6, 2, is_p2p ? "Đấu LAN P2P bắt đầu!" : "Trận đấu bắt đầu!", 0xffd86a);

  bt.auto_btn = box(bt.console, g_W - 60, 2, 54, 17, g_auto_battle ? 0x1c7a5c : 0x3a2e68, LV_OPA_COVER, 4);
  lv_obj_set_style_border_width(bt.auto_btn, 1, 0);
  lv_obj_set_style_border_color(bt.auto_btn, lv_color_hex(g_auto_battle ? 0x6ee7a0 : 0x8d72e8), 0);
  lv_obj_add_flag(bt.auto_btn, LV_OBJ_FLAG_CLICKABLE);
  bt.auto_lbl = label(bt.auto_btn, 0, 0, g_auto_battle ? "Tự:ON" : "Tự:OFF", 0xffffff);
  lv_obj_center(bt.auto_lbl);
  lv_obj_add_event_cb(bt.auto_btn, [](lv_event_t*) {
    g_auto_battle = !g_auto_battle;
    bt.auto_on = g_auto_battle;
    bt_sync_auto_btn();
    audio::play(audio::Sfx::Tap);
    if (g_auto_battle && bt.on && !bt.post && bt.skills[0] != nullptr) {
      int sl = A.auto_pick_slot ? A.auto_pick_slot(bt.pending_pp, bt.pending_sp) : -2;
      bt_clear_skills();
      bt_text(sl == -2 ? "Tự đấu: Đánh thường!" : "Tự đấu: Tung chiêu!");
      if (A.pick_skill) A.pick_skill(sl);
    }
  }, LV_EVENT_CLICKED, nullptr);

  bt.t = lv_timer_create(bt_step, 560, nullptr);

  audio::play(audio::Sfx::MatchFound);
  if (const SpeciesDef* d = species_def(bt.species[0])) audio::play_cry(d->type, d->stage);
  lvgl_port_unlock();
}

void set_auto_battle(bool on) {
  lvgl_port_lock(0);
  g_auto_battle = on;
  bt.auto_on = on;
  bt_sync_auto_btn();
  lvgl_port_unlock();
}

bool is_auto_battle() { return g_auto_battle; }

void battle_ask(const int pp[4], int my_sp, int opp_sp) {
  lvgl_port_lock(0);
  if (!bt.on || !bt.console) { lvgl_port_unlock(); return; }
  bt_clear_skills();
  if (bt.auto_t) { lv_timer_delete(bt.auto_t); bt.auto_t = nullptr; }
  bt_update_sp(0, my_sp);
  bt_update_sp(1, opp_sp);
  for (int i = 0; i < 4; i++) bt.pending_pp[i] = pp[i];
  bt.pending_sp = my_sp;

  const PetSave* active = active_ptr();
  if (!active) { lvgl_port_unlock(); return; }

  // Nếu bật chế độ Tự đấu: tự chọn chiêu sau 450ms (đủ nhìn animation)
  if (g_auto_battle) {
    bt_text("AI đang chọn đòn…");
    bt.auto_t = lv_timer_create([](lv_timer_t* tm) {
      bt.auto_t = nullptr;
      lv_timer_delete(tm);
      if (!bt.on || bt.post || !g_auto_battle) return;
      int sl = A.auto_pick_slot ? A.auto_pick_slot(bt.pending_pp, bt.pending_sp) : -2;
      bt_clear_skills();
      bt_text(sl == -2 ? "Tự đấu: Đánh thường!" : "Tự đấu: Tung chiêu!");
      if (A.pick_skill) A.pick_skill(sl);
    }, 450, nullptr);
    lvgl_port_unlock();
    return;
  }

  int gap = 3;
  int basic_w = clamp_ui(g_W * 24 / 100, 62, 86);
  int area_w = g_W - basic_w - 10;
  int sw = (area_w - gap) / 2;
  int sh = clamp_ui((bt.console_h - 24 - gap) / 2, 19, 32);
  int y0 = 20;

  for (int i = 0; i < active->nslots; i++) {
    const SkillDef* s = skill_def(active->slots[i].id);
    if (!s) continue;
    int cost = skill_sp_cost(s);
    bool can_use = (pp[i] > 0 && my_sp >= cost);
    char t[48];
    if (my_sp < cost) snprintf(t, sizeof t, "%s %dSP", s->name, cost);
    else snprintf(t, sizeof t, "%s (%d)", s->name, pp[i]);
    uint32_t bg = can_use ? 0x2f2066 : 0x252036;
    uint32_t bd = can_use ? kTypeColors[s->type % 7] : 0x555066;
    bt.skills[i] = button(bt.console, 4 + (i % 2) * (sw + gap), y0 + (i / 2) * (sh + gap), sw, sh, t, [](lv_event_t* e) {
      int sl = (int)(intptr_t)lv_event_get_user_data(e);
      audio::play(audio::Sfx::Tap);
      bt_clear_skills();
      bt_text("Đang chờ đối thủ chọn đòn…");
      if (A.pick_skill) A.pick_skill(sl);
    }, (void*)(intptr_t)i, bg, bd);
    if (!can_use) lv_obj_clear_flag(bt.skills[i], LV_OBJ_FLAG_CLICKABLE);
  }
  // Nút Đánh thường luôn sẵn sàng (tích +30 Nộ)
  bt.skills[4] = button(bt.console, 6 + area_w, y0, basic_w, sh * 2 + gap, "Đánh\n+30SP", [](lv_event_t*) {
    audio::play(audio::Sfx::Tap);
    bt_clear_skills();
    bt_text("Đánh thường tích Nộ…");
    if (A.pick_skill) A.pick_skill(kSlotBasic);
  }, nullptr, 0x1c6b54, 0x6ee7a0);
  lvgl_port_unlock();
}

void battle_events(cJSON* arr) {
  lvgl_port_lock(0);
  cJSON* evj;
  cJSON_ArrayForEach(evj, arr) {
    Ev v = {};
    const char* t = cJSON_GetStringValue(cJSON_GetObjectItem(evj, "e"));
    if (!t) continue;
    strncpy(v.e, t, sizeof(v.e) - 1);
    auto num = [&](const char* k) { cJSON* x = cJSON_GetObjectItem(evj, k); return cJSON_IsNumber(x) ? x->valueint : 0; };
    v.side = num("side");
    if (!strcmp(t, "use")) v.a = num("skill");
    else if (!strcmp(t, "hit")) {
      v.a = num("dmg");
      v.b = num("hp");
      cJSON* ef = cJSON_GetObjectItem(evj, "eff");
      double d = ef ? ef->valuedouble : 1.0;
      v.c = (cJSON_IsTrue(cJSON_GetObjectItem(evj, "crit")) ? 1 : 0) | (d > 1.05 ? 2 : d < 0.95 ? 4 : 0);
    }
    else if (!strcmp(t, "heal") || !strcmp(t, "recoil") || !strcmp(t, "dot")) v.b = num("hp");
    else if (!strcmp(t, "sp")) v.a = num("sp");
    else if (!strcmp(t, "stat")) {
      v.a = num("n");
      const char* st = cJSON_GetStringValue(cJSON_GetObjectItem(evj, "stat"));
      if (st) strncpy(v.s, st, sizeof(v.s) - 1);
    }
    else if (!strcmp(t, "status")) {
      const char* st = cJSON_GetStringValue(cJSON_GetObjectItem(evj, "status"));
      if (st) strncpy(v.s, st, sizeof(v.s) - 1);
    }
    else if (!strcmp(t, "skip")) {
      const char* why = cJSON_GetStringValue(cJSON_GetObjectItem(evj, "why"));
      v.a = (why && !strcmp(why, "paralysis")) ? 1 : 0;
    }
    else if (!strcmp(t, "end")) {
      v.side = num("winner");
    }
    evq.push_back(v);
  }
  lvgl_port_unlock();
}

void battle_end(bool won, int xp, int coins, bool is_p2p) {
  lvgl_port_lock(0);
  if (!bt.on) { lvgl_port_unlock(); return; }
  bt.end_won = won;
  bt.end_xp = xp;
  bt.end_coins = coins;
  bt.is_p2p = is_p2p;
  bt.pending_end = true;
  audio::play(won ? audio::Sfx::Win : audio::Sfx::Lose);
  if (evq.empty()) {
    bt.pending_end = false;
    bt_show_end_panel();
  }
  lvgl_port_unlock();
}

void battle_peer_note(const char* msg) {
  lvgl_port_lock(0);
  if (bt.peer_note && msg) lv_label_set_text(bt.peer_note, msg);
  lvgl_port_unlock();
}

}  // namespace lt::ui
