// Giao diện LVGL 9 cho LCD 320x240. Mọi hàm public tự giữ lvgl_port_lock.  CHƯA biên dịch/chạy trên phần cứng — xem docs/REVIEW.md.
#include "ui.h"
#include "assets.h"
#include "audio.h"
#include "pet_core.h"
#include <cJSON.h>
#include <deque>
#include <stdio.h>
#include <string.h>
#include <esp_lvgl_port.h>
using namespace lt;
#ifdef LT_HAS_VI_FONT
LV_FONT_DECLARE(lt_font_vi_14);
#define LT_FONT (&lt_font_vi_14)       // sinh bằng tools/make_font.sh (cần glyph tiếng Việt)
#else
#define LT_FONT (&lv_font_montserrat_14)  // LƯU Ý: Montserrat KHÔNG có dấu tiếng Việt => phải tạo font vi trước khi dùng thật
#endif
namespace lt::ui {
static const char* kLine[6] = {"fire", "water", "wood", "electric", "earth", "wind"};
static const char* kLineNames[6] = {"Lửa", "Nước", "Mộc", "Điện", "Đất", "Gió"};
static Actions A; 
static MultiPetSave* MP;  // Con trỏ đến MultiPetSave
static PetSave* P;         // Con trỏ đến con đang hoạt động (để tương thích)
static lv_obj_t *scr, *bgA, *bgB, *pet_img, *lbl_name, *lbl_coin, *lbl_info, *bars[5], *menu, *toast_lbl, *ovl;
static char cur_bg[16] = "", cur_pose[16] = "";
static int cur_species = -1;
struct Battle { bool on = false; int id = 0, side = 0; lv_obj_t *root, *img[2], *hp[2], *nm[2], *log, *skills[4], *flt[2]; int species[2], max[2]; lv_timer_t* t; };
static Battle bt;
struct Ev { char e[8]; int side, a, b, c; };
static std::deque<Ev> evq;

static lv_obj_t* mk(lv_obj_t* par, int x, int y, int w, int h) { lv_obj_t* o = lv_obj_create(par); lv_obj_set_pos(o, x, y); lv_obj_set_size(o, w, h); lv_obj_set_scrollable(o, false);
  lv_obj_set_style_pad_all(o, 0, 0); lv_obj_set_style_radius(o, 0, 0); lv_obj_set_style_border_width(o, 0, 0); return o; }
static lv_obj_t* label(lv_obj_t* par, int x, int y, const char* t, uint32_t col = 0xffffff) { lv_obj_t* l = lv_label_create(par); lv_obj_set_pos(l, x, y); lv_label_set_text(l, t);
  lv_obj_set_style_text_font(l, LT_FONT, 0); lv_obj_set_style_text_color(l, lv_color_hex(col), 0); return l; }
void show_ap_mode() {
  lvgl_port_lock(0);
  lv_obj_t* screen = lv_screen_active();
  lv_obj_clean(screen);
  lv_obj_set_style_bg_color(screen, lv_color_hex(0x120c26), 0);

  lv_obj_t* title = label(screen, 0, 20, "Chế độ cấu hình", 0xffd86a);
  lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 20);
  lv_obj_t* info = label(screen, 0, 50, "Kết nối WiFi:", 0xc9bff0);
  lv_obj_align(info, LV_ALIGN_TOP_MID, 0, 50);
  lv_obj_t* ssid = label(screen, 0, 70, "LinhThu_Config");
  lv_obj_align(ssid, LV_ALIGN_TOP_MID, 0, 70);
  lv_obj_t* password = label(screen, 0, 90, "Mật khẩu: linhthu123", 0xc9bff0);
  lv_obj_align(password, LV_ALIGN_TOP_MID, 0, 90);
  lv_obj_t* instruction = label(screen, 0, 120, "Sau đó mở:", 0xc9bff0);
  lv_obj_align(instruction, LV_ALIGN_TOP_MID, 0, 120);
  lv_obj_t* url = label(screen, 0, 140, "http://192.168.4.1", 0x6ee7a0);
  lv_obj_align(url, LV_ALIGN_TOP_MID, 0, 140);
  lv_obj_t* message = label(screen, 0, 170, "Cấu hình xong sẽ tự restart", 0x9a8fc8);
  lv_obj_align(message, LV_ALIGN_TOP_MID, 0, 170);
  lvgl_port_unlock();
}
static lv_obj_t* button(lv_obj_t* par, int x, int y, int w, int h, const char* t, lv_event_cb_t cb, void* ud, uint32_t bg = 0x4a2d9c) {
  lv_obj_t* b = mk(par, x, y, w, h); lv_obj_set_style_bg_color(b, lv_color_hex(bg), 0); lv_obj_set_style_border_width(b, 2, 0); lv_obj_set_style_border_color(b, lv_color_hex(0x000000), 0);
  lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, ud); lv_obj_t* l = label(b, 0, 0, t); lv_obj_center(l); return b; }
static const char* scene_for(int64_t now) {
  int h = (int)(((now + (int64_t)bal::kUtcOffsetMin * 60) / 60 % 1440) / 60); int m = (int)(((now + (int64_t)bal::kUtcOffsetMin * 60) / 60) % 60); float hh = h + m / 60.f;
  return hh < 5 ? "bg_night" : hh < 8 ? "bg_dawn" : hh < 17 ? "bg_day" : hh < 19.5f ? "bg_dusk" : hh < 22 ? "bg_evening" : "bg_night"; }
static void set_pose(lv_obj_t* img, int species, const char* pose, int zoom256) {
  const SpeciesDef* d = species_def(species); if (!d) return; char n[40]; snprintf(n, sizeof n, "%s_%d_%s", kLine[d->line], d->stage, pose);
  if (const lv_image_dsc_t* s = assets::get(n)) { lv_image_set_src(img, s); lv_image_set_scale(img, zoom256); } }
static void close_overlay() { if (ovl) { lv_obj_delete(ovl); ovl = nullptr; } }
static lv_obj_t* open_overlay() {
  using namespace lt::ui;
  close_overlay(); ovl = mk(scr, 0, 0, 320, 240); lv_obj_set_style_bg_color(ovl, lv_color_hex(0x120c26), 0); lv_obj_set_style_bg_opa(ovl, 230, 0); return ovl; 
}
static lv_obj_t* back_btn(lv_obj_t* o) {
  using namespace lt::ui;
  return button(o, 262, 4, 54, 26, "Đóng", [](lv_event_t*) { 
    using namespace lt::ui;
    close_overlay(); 
  }, nullptr, 0x9c2d4a); 
}

// ---------- mini-game canh nhịp: chạm khi vạch chạy qua vùng giữa ----------
struct Mini { int kind, idx; lv_obj_t* mark; int pos = 0, dir = 4; lv_timer_t* t = nullptr; };
static Mini* mini;
static void minigame(int kind, int idx) {
  using namespace lt::ui;
  lv_obj_t* o = open_overlay(); label(o, 70, 40, "Chạm khi vạch vào vùng xanh!"); 
  lv_obj_t* bar = mk(o, 30, 110, 260, 22); lv_obj_set_style_bg_color(bar, lv_color_hex(0x3a2a70), 0);
  lv_obj_t* z1 = mk(bar, 80, 0, 100, 22); lv_obj_set_style_bg_color(z1, lv_color_hex(0xc9a23a), 0); 
  lv_obj_t* z2 = mk(bar, 110, 0, 40, 22); lv_obj_set_style_bg_color(z2, lv_color_hex(0x4cc45a), 0);
  mini = new Mini{kind, idx, mk(bar, 0, -4, 6, 30)}; lv_obj_set_style_bg_color(mini->mark, lv_color_hex(0xffffff), 0);
  mini->t = lv_timer_create([](lv_timer_t*) { 
    using namespace lt::ui;
    mini->pos += mini->dir; if (mini->pos <= 0 || mini->pos >= 254) mini->dir = -mini->dir; lv_obj_set_x(mini->mark, mini->pos); 
  }, 16, nullptr);
  lv_obj_add_event_cb(o, [](lv_event_t*) {
    using namespace lt::ui;
    if (!mini) return;
    int c = mini->pos + 3, mult = (c >= 110 && c <= 150) ? 150 : (c >= 80 && c <= 180) ? 110 : 80;
    Mini m = *mini; lv_timer_delete(mini->t); delete mini; mini = nullptr;
    close_overlay();
    if (A.train) A.train(m.kind, m.idx, mult);
  }, LV_EVENT_CLICKED, nullptr);
}
static void train_menu() {
  using namespace lt::ui;
  lv_obj_t* o = open_overlay(); label(o, 8, 8, "Huấn luyện", 0xffd86a); back_btn(o);
  static const char* st[6] = {"Sinh lực", "Mãnh lực", "Giáp thạch", "Linh lực", "Kháng ma", "Tốc phong"};
  for (int i = 0; i < 6; i++) button(o, 8 + (i % 3) * 104, 40 + (i / 3) * 40, 100, 34, st[i], [](lv_event_t* e) { 
    using namespace lt::ui;
    minigame(0, (int)(intptr_t)lv_event_get_user_data(e)); 
  }, (void*)(intptr_t)i);
  label(o, 8, 128, "Luyện skill:", 0xffd86a);
  const PetSave* active = MP ? &MP->pets[MP->active_pet] : P;
  for (int i = 0; i < active->nslots; i++) { 
    const SkillDef* s = skill_def(active->slots[i].id); 
    char t[48]; snprintf(t, sizeof t, "%s lv%d", s->name, active->slots[i].m);
    button(o, 8 + (i % 2) * 156, 150 + (i / 2) * 40, 150, 34, t, [](lv_event_t* e) { 
      using namespace lt::ui;
      minigame(1, (int)(intptr_t)lv_event_get_user_data(e)); 
    }, (void*)(intptr_t)i, 0x2d6a9c); 
  }
}
static void item_menu() {   // kho + cửa hàng: chạm vật phẩm có sẵn = dùng; chưa có = mua 1
  using namespace lt::ui;
  lv_obj_t* o = open_overlay(); 
  const PetSave* active = MP ? &MP->pets[MP->active_pet] : P;
  char t[48]; snprintf(t, sizeof t, "Vật phẩm  (%u Tinh Quang)", (unsigned)(MP ? MP->coins : active->coins)); 
  label(o, 8, 8, t, 0xffd86a); back_btn(o);
  for (int i = 1; i <= kItemCount; i++) { 
    const ItemDef* d = item_def(i); 
    const PetSave* active = MP ? &MP->pets[MP->active_pet] : P;
    uint8_t inv_count = MP ? MP->pets[MP->active_pet].inv[i] : active->inv[i];
    char b[56]; snprintf(b, sizeof b, "%s x%d", d->name, inv_count); 
    if (!inv_count) snprintf(b, sizeof b, "%s %dđ", d->name, d->price);
    button(o, 4 + ((i - 1) % 2) * 158, 36 + ((i - 1) / 2) * 30, 154, 26, b, [](lv_event_t* e) { 
      using namespace lt::ui;
      int id = (int)(intptr_t)lv_event_get_user_data(e);
      const PetSave* active = MP ? &MP->pets[MP->active_pet] : P;
      if (!active->inv[id]) { if (!A.buy_item || !A.buy_item(id)) return; } 
      if (A.use_item) A.use_item(id); 
      close_overlay(); item_menu(); 
    }, (void*)(intptr_t)i, inv_count ? 0x2d9c5a : 0x6a5a2d); 
  }
}
static void battle_menu() {
  using namespace lt::ui;
  lv_obj_t* o = open_overlay(); label(o, 8, 8, "Đấu trường", 0xffd86a); back_btn(o);
  button(o, 40, 60, 240, 44, "Đấu PvP (ghép người chơi)", [](lv_event_t*) { 
    using namespace lt::ui;
    close_overlay(); if (A.battle) A.battle("pvp"); 
  }, nullptr, 0xc98a1a);
  button(o, 40, 120, 240, 44, "Tập luyện với bot", [](lv_event_t*) { 
    using namespace lt::ui;
    close_overlay(); if (A.battle) A.battle("training"); 
  }, nullptr);
}

// ---------- màn hình chính ----------
// Overload cho MultiPetSave
void init(const Actions& a, MultiPetSave* mp) {
  using namespace lt::ui;
  A = a; MP = mp; P = nullptr; assets::init();
  lvgl_port_lock(0);
  scr = lv_screen_active(); lv_obj_set_style_bg_color(scr, lv_color_hex(0x000000), 0); lv_obj_set_scrollable(scr, false);
  bgA = lv_image_create(scr); lv_obj_set_pos(bgA, 0, 0); bgB = lv_image_create(scr); lv_obj_set_pos(bgB, 0, 0); lv_obj_set_style_opa(bgB, 0, 0);
  pet_img = lv_image_create(scr); lv_obj_set_pos(pet_img, 96, 72); lv_image_set_pivot(pet_img, 0, 0);
  lv_obj_t* hud = mk(scr, 0, 0, 320, 36); lv_obj_set_style_bg_color(hud, lv_color_hex(0x120c26), 0); lv_obj_set_style_bg_opa(hud, 170, 0);
  lbl_name = label(hud, 4, 2, ""); lbl_coin = label(hud, 230, 22, "", 0xffd86a); lbl_info = label(scr, 4, 40, "", 0xffffff);
  static const uint32_t bc[5] = {0xe8744a, 0xffd83a, 0x6aa5ff, 0x8fd3ff, 0x6ee7a0};
  for (int i = 0; i < 5; i++) { bars[i] = lv_bar_create(hud); lv_obj_set_pos(bars[i], 4 + i * 62, 22); lv_obj_set_size(bars[i], 56, 8); lv_bar_set_range(bars[i], 0, 1000); lv_obj_set_style_bg_color(bars[i], lv_color_hex(bc[i]), LV_PART_INDICATOR); }
  menu = mk(scr, 0, 202, 320, 38); lv_obj_set_style_bg_color(menu, lv_color_hex(0x120c26), 0); lv_obj_set_style_bg_opa(menu, 200, 0);
  static const char* ic[6] = {"icon_food", "icon_play", "icon_train", "icon_battle", "icon_sleep", "icon_bath"};
  static const char* menu_labels[6] = {"Vật phẩm", "Chơi", "Luyện", "Đấu", "Ngủ", "Tắm"};
  for (int i = 0; i < 6; i++) { 
    lv_obj_t* b = mk(menu, 4 + i * 52, 3, 48, 32); 
    lv_obj_set_style_bg_color(b, lv_color_hex(0x2a1d5c), 0); 
    lv_obj_set_style_border_width(b, 2, 0); 
    lv_obj_set_style_border_color(b, lv_color_hex(0x4a3a8c), 0);
    lv_obj_t* im = lv_image_create(b); 
    if (auto* d = assets::get(ic[i])) { lv_image_set_src(im, d); lv_image_set_scale(im, 384); } 
    lv_obj_center(im);
    lv_obj_t* lbl = label(b, 0, 24, menu_labels[i], 0xffffff); 
    lv_obj_set_style_text_font(lbl, LT_FONT, 0);
    lv_obj_add_event_cb(b, [](lv_event_t* e) { 
      using namespace lt::ui;
      if (bt.on) return; 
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
  toast_lbl = label(scr, 60, 180, "", 0xffd86a);
  
  // Nút chọn con (nếu có MultiPetSave)
  if (MP) {
    lv_obj_t* pet_btn = button(scr, 250, 2, 66, 32, "↑ Chọn", [](lv_event_t*) { 
      using namespace lt::ui;
      if (A.select_pet_menu) A.select_pet_menu(); 
    }, nullptr, 0x4a2d9c);
    lv_obj_set_style_text_font(pet_btn, LT_FONT, 0);
    lv_label_set_text(lv_obj_get_child(pet_btn, 0), "↑ Chọn");
  }
  
  lv_obj_add_event_cb(pet_img, [](lv_event_t*) { 
    using namespace lt::ui;
    const PetSave* active = MP ? &MP->pets[MP->active_pet] : P;
    if (active && active->phase == PH_EGG && A.warm_egg) A.warm_egg(); 
  }, LV_EVENT_CLICKED, nullptr); 
  
  const PetSave* active = MP ? &MP->pets[MP->active_pet] : P;
  if (active) lv_obj_set_clickable(pet_img, true);
  lvgl_port_unlock();
}

// Overload cũ cho PetSave đơn
void init(const Actions& a, PetSave* pet) {
  using namespace lt::ui;
  A = a; P = pet; MP = nullptr; assets::init();
  lvgl_port_lock(0);
  scr = lv_screen_active(); lv_obj_set_style_bg_color(toast_lbl, lv_color_hex(0x120c26), 0); lv_obj_set_style_bg_opa(toast_lbl, 220, 0);
  
  // Nút chọn con (nếu có MultiPetSave)
  if (MP) {
    lv_obj_t* pet_btn = button(scr, 250, 2, 66, 32, "↑ Chọn", [](lv_event_t*) { 
      using namespace lt::ui;
      if (A.select_pet_menu) A.select_pet_menu(); 
    }, nullptr, 0x4a2d9c);
    lv_obj_set_style_text_font(pet_btn, LT_FONT, 0);
    lv_label_set_text(lv_obj_get_child(pet_btn, 0), "↑ Chọn");
  }
  
  lv_obj_add_event_cb(pet_img, [](lv_event_t*) { 
    using namespace lt::ui;
    const PetSave* active = MP ? &MP->pets[MP->active_pet] : P;
    if (active && active->phase == PH_EGG && A.warm_egg) A.warm_egg(); 
  }, LV_EVENT_CLICKED, nullptr); 
  
  const PetSave* active = MP ? &MP->pets[MP->active_pet] : P;
  if (active) lv_obj_set_clickable(pet_img, true);
  lvgl_port_unlock();
}

// ---------- Menu chọn con thú (tối đa 6 con) ----------
void select_pet_menu() {
  using namespace lt::ui;
  lv_obj_t* o = open_overlay(); 
  label(o, 80, 8, "Chọn con thú", 0xffd86a); 
  back_btn(o);
  
  for (int i = 0; i < kMaxPets; i++) {
    const PetSave& pet = MP->pets[i];
    int row = i / 3;
    int col = i % 3;
    lv_obj_t* b = mk(o, 8 + col * 104, 40 + row * 70, 98, 64);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x2a1d5c), 0);
    lv_obj_set_style_border_width(b, 2, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(0x4a3a8c), 0);
    
    // Hiển thị hình thú hoặc trứng
    lv_obj_t* im = lv_image_create(b);
    if (pet.phase == PH_EGG) {
      static const char* eg[6] = {"egg_fire_idle", "egg_water_idle", "egg_wood_idle", "egg_electric_idle", "egg_earth_idle", "egg_wind_idle"};
      if (auto* d = assets::get(eg[pet.egg_type])) {
        lv_image_set_src(im, d); 
        lv_image_set_scale(im, 384);
      }
    } else if (pet.phase == PH_PET) {
      set_pose(im, pet.species, pet.sleeping ? "sleep" : "idle0", 384);
    }
    lv_obj_align(im, LV_ALIGN_TOP_MID, 0, 4);
    
    // Hiển thị tên và level
    char name[32];
    if (pet.phase == PH_NONE) {
      snprintf(name, sizeof name, "Trống");
    } else if (pet.phase == PH_EGG) {
      snprintf(name, sizeof name, "Trứng %s", kLineNames[pet.egg_type]);
    } else {
      snprintf(name, sizeof name, "%s Lv%d", pet.name, pet.lvl);
    }
    label(b, 49, 48, name, 0xffffff);
    
    // Đánh dấu con đang hoạt động
    if (MP->active_pet == i) {
      lv_obj_t* mark = mk(b, 80, 2, 16, 16);
      lv_obj_set_style_bg_color(mark, lv_color_hex(0xffd86a), 0);
      lv_obj_set_style_radius(mark, 8, 0);
    }
    
    lv_obj_add_event_cb(b, [](lv_event_t* e) {
      using namespace lt::ui;
      int idx = (int)(intptr_t)lv_event_get_user_data(e);
      close_overlay();
      if (A.pick_pet) A.pick_pet(idx);
    }, LV_EVENT_CLICKED, (void*)(intptr_t)i);
  }
}

static void choose_egg() {
  using namespace lt::ui;
  lv_obj_t* o = open_overlay(); label(o, 40, 12, "Chọn slot để ấp trứng", 0xffd86a);
  back_btn(o);
  static const char* nm[6] = {"Lửa", "Nước", "Mộc", "Điện", "Đất", "Gió"};
  static const char* eg[6] = {"egg_fire_idle", "egg_water_idle", "egg_wood_idle", "egg_electric_idle", "egg_earth_idle", "egg_wind_idle"};
  
  for (int i = 0; i < 6; i++) {
    lv_obj_t* b = mk(o, 8 + (i % 3) * 104, 44 + (i / 3) * 96, 98, 90); 
    lv_obj_set_style_bg_color(b, lv_color_hex(0x2a1d5c), 0); 
    
    // Hiển thị trứng hoặc trống
    if (MP && MP->pets[i].phase == PH_EGG) {
      lv_obj_t* im = lv_image_create(b); 
      if (auto* d = assets::get(eg[MP->pets[i].egg_type])) {
        lv_image_set_src(im, d); 
        lv_obj_align(im, LV_ALIGN_TOP_MID, 0, 0);
      }
      label(b, 34, 68, nm[MP->pets[i].egg_type]);
    } else if (MP && MP->pets[i].phase == PH_PET) {
      // Slot đã có thú
      lv_obj_set_style_bg_color(b, lv_color_hex(0x444444), 0);
      label(b, 20, 30, "Đã có");
      label(b, 20, 50, "thú");
    } else {
      // Slot trống
      lv_obj_t* im = lv_image_create(b); 
      if (auto* d = assets::get(eg[i])) {
        lv_image_set_src(im, d); 
        lv_obj_align(im, LV_ALIGN_TOP_MID, 0, 0);
        lv_obj_set_style_opa(im, 100, 0);
      }
      label(b, 34, 68, nm[i]);
    }
    
    lv_obj_add_event_cb(b, [](lv_event_t* e) { 
      int t = (int)(intptr_t)lv_event_get_user_data(e); 
      close_overlay(); 
      if (A.pick_egg) A.pick_egg(t); 
    }, LV_EVENT_CLICKED, (void*)(intptr_t)i);
  }
}
void refresh(int64_t now, bool wifi, bool ws, const PetSave& snap) {
  using namespace lt::ui;
  if (!P && !MP) return;
  lvgl_port_lock(0); 
  if (P) *P = snap;
  if (MP) {
    // Tìm con đang hoạt động
    if (MP->active_pet >= 0 && MP->active_pet < kMaxPets) {
      P = &MP->pets[MP->active_pet];
      *P = snap;
    }
  }
  if (!bt.on) {
    const char* s = scene_for(now);
    if (strcmp(s, cur_bg) != 0) {
      if (const lv_image_dsc_t* d = assets::get(s)) {
        if (!cur_bg[0]) { lv_image_set_src(bgA, d); lv_obj_set_style_opa(bgB, 0, 0); }          // lần đầu: đặt thẳng
        else {                                                                                 // đổi giờ: bgB mờ dần đè lên bgA (2 giây), xong thì chép sang bgA
          lv_image_set_src(bgB, d); lv_obj_set_style_opa(bgB, 0, 0);
          lv_anim_t a; lv_anim_init(&a); lv_anim_set_var(&a, bgB); lv_anim_set_values(&a, 0, 255); lv_anim_set_duration(&a, 2000);
          lv_anim_set_exec_cb(&a, [](void* o, int32_t v) { lv_obj_set_style_opa((lv_obj_t*)o, (lv_opa_t)v, 0); });
          lv_anim_set_user_data(&a, (void*)d);
          lv_anim_set_completed_cb(&a, [](lv_anim_t* an) { lv_image_set_src(bgA, (const lv_image_dsc_t*)lv_anim_get_user_data(an)); lv_obj_set_style_opa(bgB, 0, 0); });
          lv_anim_start(&a);
        }
      }
      strncpy(cur_bg, s, 15);
    }
    if (P->phase == PH_NONE) { if (!ovl) choose_egg(); lv_label_set_text(lbl_name, "Chưa có trứng"); }
    else if (P->phase == PH_EGG) {
      static const char* eg[6] = {"fire", "water", "wood", "electric", "earth", "wind"}; char n[32]; bool wob = (now % 2) == 0 && P->hatch_left_s < 120;
      snprintf(n, sizeof n, "egg_%s_%s", eg[P->egg_type], wob ? "wobble_l" : "idle"); if (auto* d = assets::get(n)) { lv_image_set_src(pet_img, d); lv_image_set_scale(pet_img, 512); }
      char t[64]; snprintf(t, sizeof t, "Trứng · nở sau %d:%02d (chạm để giữ ấm)", (int)(P->hatch_left_s / 60), (int)(P->hatch_left_s % 60)); lv_label_set_text(lbl_name, t);
    } else {
      const char* pose = P->sleeping ? "sleep" : P->sick ? "sad" : need_pts(*P, N_HUNGER) < 200 || need_pts(*P, N_HAPPY) < 150 ? "sad" : (now % 2 ? "idle1" : "idle0");
      if (cur_species != P->species || strcmp(cur_pose, pose) != 0) { set_pose(pet_img, P->species, pose, 512); cur_species = P->species; strncpy(cur_pose, pose, 15); }
      char t[80]; snprintf(t, sizeof t, "%s  Lv%d", P->name, P->lvl); lv_label_set_text(lbl_name, t);
      for (int i = 0; i < 5; i++) lv_bar_set_value(bars[i], need_pts(*P, i), LV_ANIM_OFF);
      snprintf(t, sizeof t, "%s%s", P->sleeping ? "đang ngủ  " : "", P->sick ? "ốm — cần Thuốc Bổ" : ""); lv_label_set_text(lbl_info, t);
    }
    // Hiển thị Tinh Quang chung từ MultiPetSave
    uint32_t display_coins = (MP ? MP->coins : P->coins);
    char c[24]; snprintf(c, sizeof c, "%u TQ %s%s", (unsigned)display_coins, wifi ? "W" : "-", ws ? "S" : "-"); lv_label_set_text(lbl_coin, c);
    audio::set_mute(P->sleeping); if (P->sleeping) lv_obj_set_style_bg_opa(menu, 120, 0); else lv_obj_set_style_bg_opa(menu, 200, 0);
  }
  lvgl_port_unlock();
}
void toast(const char* m) {
  using namespace lt::ui;
  lvgl_port_lock(0); lv_label_set_text(toast_lbl, m); lv_obj_set_hidden(toast_lbl, false);
  lv_timer_t* t = lv_timer_create([](lv_timer_t* timer) { 
    using namespace lt::ui;
    lv_obj_set_hidden(toast_lbl, true); lv_timer_delete(timer); 
  }, 2200, nullptr); (void)t; lvgl_port_unlock(); 
}
bool in_battle() { return bt.on; }

// ---------- trận đấu: hiển thị event từ server (board không tự tính) ----------
namespace {
using namespace lt::ui;

static void bt_hp(int s, int hp) { if (hp < 0) hp = 0; lv_bar_set_value(bt.hp[s], hp, LV_ANIM_ON); }
static void bt_text(const char* t) { lv_label_set_text(bt.log, t); }
static void bt_step(lv_timer_t*) {
  if (evq.empty()) return;
  Ev e = evq.front(); evq.pop_front(); char t[96];
  // side trong event là "side của match" (0/1); đổi sang vị trí màn hình: thú của mình luôn ở bên trái
  int sc = (e.side == bt.side) ? 0 : 1;
  if (!strcmp(e.e, "use")) { const SkillDef* k = skill_def(e.a); snprintf(t, sizeof t, "%s dùng %s!", sc ? "Đối thủ" : "Bạn", k ? k->name : "?"); bt_text(t); set_pose(bt.img[sc], bt.species[sc], "attack", 384); }
  else if (!strcmp(e.e, "hit")) { bt_hp(sc, e.b); snprintf(t, sizeof t, "-%d HP%s%s", e.a, e.c & 1 ? " Chí mạng!" : "", e.c & 2 ? " Hiệu quả cao!" : e.c & 4 ? " Không hiệu quả" : ""); bt_text(t); set_pose(bt.img[sc], bt.species[sc], "hurt", 384); audio::play((e.c & 1) ? audio::Sfx::Crit : audio::Sfx::Hit); }
  else if (!strcmp(e.e, "miss")) { bt_text("Trượt!"); set_pose(bt.img[sc], bt.species[sc], "idle0", 384); }
  else if (!strcmp(e.e, "heal") || !strcmp(e.e, "recoil") || !strcmp(e.e, "dot")) bt_hp(sc, e.b);
  else if (!strcmp(e.e, "skip")) { bt_text(e.a ? "Bị tê liệt!" : "Đang ngủ gục…"); }
  else if (!strcmp(e.e, "faint")) { lv_obj_set_style_opa(bt.img[sc], 80, 0); audio::play(audio::Sfx::Faint); }
  else if (!strcmp(e.e, "turn")) { for (int i = 0; i < 2; i++) set_pose(bt.img[i], bt.species[i], "idle0", 384); }
}
}  // namespace

void battle_begin(int id, int side, cJSON* info, const char* opp) {
  lvgl_port_lock(0); 
  using namespace lt::ui;
  close_overlay(); bt.on = true; bt.id = id; bt.side = side; evq.clear();
  bt.root = mk(scr, 0, 0, 320, 240); if (auto* d = assets::get("bg_arena")) { lv_obj_t* b = lv_image_create(bt.root); lv_image_set_src(b, d); }
  for (int sc = 0; sc < 2; sc++) {
    cJSON* i = cJSON_GetArrayItem(info, sc == 0 ? side : 1 - side); bt.species[sc] = cJSON_GetObjectItem(i, "species")->valueint; bt.max[sc] = cJSON_GetObjectItem(i, "max")->valueint;
    bt.img[sc] = lv_image_create(bt.root); lv_obj_set_pos(bt.img[sc], sc ? 190 : 30, sc ? 80 : 110); lv_image_set_pivot(bt.img[sc], 0, 0); set_pose(bt.img[sc], bt.species[sc], "idle0", 384);
    bt.hp[sc] = lv_bar_create(bt.root); lv_obj_set_pos(bt.hp[sc], sc ? 190 : 20, sc ? 12 : 200); lv_obj_set_size(bt.hp[sc], 110, 8); lv_bar_set_range(bt.hp[sc], 0, bt.max[sc]); lv_bar_set_value(bt.hp[sc], cJSON_GetObjectItem(i, "hp")->valueint, LV_ANIM_OFF);
    char t[40]; const char* my_name = (MP && MP->active_pet >= 0) ? MP->pets[MP->active_pet].name : (P ? P->name : "Bạn");
    snprintf(t, sizeof t, "%s Lv%d", sc ? opp : my_name, cJSON_GetObjectItem(i, "lvl")->valueint); 
    label(bt.root, sc ? 190 : 20, sc ? 0 : 186, t);
  }
  audio::play(audio::cry_for_type(species_def(bt.species[0])->type)); bt.log = label(bt.root, 8, 160, "Trận đấu bắt đầu!", 0xffd86a); bt.t = lv_timer_create(bt_step, 420, nullptr);
  for (int i = 0; i < 4; i++) bt.skills[i] = nullptr;
  lvgl_port_unlock();
}
void battle_ask(const int pp[4]) {
  lvgl_port_lock(0);
  using namespace lt::ui;
  for (int i = 0; i < 4; i++) if (bt.skills[i]) { lv_obj_delete(bt.skills[i]); bt.skills[i] = nullptr; }
  const PetSave* active = MP ? &MP->pets[MP->active_pet] : P;
  bool any = false; for (int i = 0; i < active->nslots; i++) if (pp[i] > 0) any = true;
  for (int i = 0; i < active->nslots; i++) { const SkillDef* s = skill_def(active->slots[i].id); char t[48]; snprintf(t, sizeof t, "%s %d", s->name, pp[i]);
    bt.skills[i] = button(bt.root, 4 + (i % 2) * 158, 212 - (1 - i / 2) * 0 + (i / 2) * 0, 154, 26, t, [](lv_event_t* e) { 
      using namespace lt::ui;
      int sl = (int)(intptr_t)lv_event_get_user_data(e); 
      for (int k = 0; k < 4; k++) if (bt.skills[k]) { lv_obj_delete(bt.skills[k]); bt.skills[k] = nullptr; } 
      if (A.pick_skill) A.pick_skill(sl); 
    }, (void*)(intptr_t)i, pp[i] > 0 ? 0x4a2d9c : 0x444444);
    lv_obj_set_y(bt.skills[i], 180 + (i / 2) * 30); }
  if (!any) { bt.skills[0] = button(bt.root, 80, 200, 160, 28, "Vùng Vẫy", [](lv_event_t*) { 
    using namespace lt::ui;
    if (A.pick_skill) A.pick_skill(-1); 
  }, nullptr, 0x9c2d4a); }
  lvgl_port_unlock();
}
void battle_events(cJSON* arr) {
  lvgl_port_lock(0);
  using namespace lt::ui;
  cJSON* event_json; cJSON_ArrayForEach(event_json, arr) { 
    Ev v = {}; 
    cJSON* e_obj = cJSON_GetObjectItem(event_json, "e");
    const char* t = e_obj ? e_obj->valuestring : ""; 
    strncpy(v.e, t, 7); 
    v.side = cJSON_IsNumber(cJSON_GetObjectItem(event_json, "side")) ? cJSON_GetObjectItem(event_json, "side")->valueint : 0;
    auto num = [&](const char* k) { cJSON* x = cJSON_GetObjectItem(event_json, k); return cJSON_IsNumber(x) ? x->valueint : 0; };
    if (!strcmp(t, "use")) v.a = num("skill"); 
    else if (!strcmp(t, "hit")) { 
      v.a = num("dmg"); v.b = num("hp"); 
      cJSON* eff_obj = cJSON_GetObjectItem(event_json, "eff");
      double ef = eff_obj ? eff_obj->valuedouble : 1.0; 
      v.c = (cJSON_IsTrue(cJSON_GetObjectItem(event_json, "crit")) ? 1 : 0) | (ef > 1 ? 2 : ef < 1 ? 4 : 0); 
    }
    else if (!strcmp(t, "heal") || !strcmp(t, "recoil") || !strcmp(t, "dot")) v.b = num("hp"); 
    else if (!strcmp(t, "skip")) {
      cJSON* why_obj = cJSON_GetObjectItem(event_json, "why");
      v.a = why_obj && !strcmp(why_obj->valuestring, "paralysis");
    }
    evq.push_back(v); 
  }
  lvgl_port_unlock();
}
void battle_end(bool won, int xp, int coins) {
  lvgl_port_lock(0);
  using namespace lt::ui;
  audio::play(won ? audio::Sfx::Win : audio::Sfx::Lose); 
  char t[96]; snprintf(t, sizeof t, "%s  +%d XP  +%d TQ", won ? "THẮNG!" : "Thua rồi…", xp, coins); 
  bt_text(t);
  lv_timer_t* z = lv_timer_create([](lv_timer_t* z) { 
    using namespace lt::ui;
    if (!evq.empty()) return; 
    lv_timer_delete(z); lv_timer_delete(bt.t); lv_obj_delete(bt.root); bt.on = false; cur_species = -1; 
  }, 2500, nullptr); (void)z;
  lvgl_port_unlock();
}
}  // namespace lt::ui
