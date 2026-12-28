// Linh Thú — app chính: ghép pet_core (logic + BattleEngine) + pet_ui (LVGL) + pet_net (WiFi/NTP/WS + LAN P2P) + NVS.
// Nếu chưa cấu hình, sẽ tự động chạy chế độ AP để cấu hình qua web.
#include <string.h>
#include <time.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <esp_wifi.h>
#include <esp_netif.h>
#include <esp_system.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#include <nvs_flash.h>
#include <nvs.h>
#include <cJSON.h>
#include "board.h"
#include "net.h"
#include "p2p.h"
#include "ui.h"
#include "audio.h"
#include "pet_core.h"
#include "battle_engine.h"
#include "config.h"
#include "ap_mode.h"
#include "sdkconfig.h"

static const char* TAG = "lt_main";
using namespace lt;
using namespace lt::config;

extern "C" const char* lt_data_hash() { return kDataHash; }

static MultiPetSave g_save;          // nguồn sự thật, bảo vệ bằng g_mx
static MultiPetSave g_ui_save;       // bản sao hiển thị cho UI (chỉ ghi dưới lvgl lock hoặc từ main/init)
static AppConfig g_cfg;              // cấu hình runtime (NVS)
static int8_t g_active_pet = -1;
static SemaphoreHandle_t g_mx;
static bool g_dirty = false;
static int64_t g_last_save = 0;

static void apply_runtime_settings(const AppConfig& c) {
  hal::set_backlight(c.brightness);
  hal::set_rotation_180(c.rot180 != 0);
  hal::set_lcd_mirror(c.lcd_flip_x != 0, c.lcd_flip_y != 0);
  hal::set_invert_color(c.invert_color != 0);
  hal::set_touch_flip(c.touch_flip_x != 0, c.touch_flip_y != 0);
  audio::set_volume(c.volume);
  audio::set_mute(c.muted != 0);
}

int g_battle_id = 0;
static int g_side = 0;
static bool g_battle_is_p2p = false;
static char g_last_server_mode[16] = "pvp";
struct AiStep { uint8_t state, action; };
static AiStep g_ai_log[24];
static int g_ai_log_n = 0;

struct Lock {
  Lock() { xSemaphoreTake(g_mx, portMAX_DELAY); }
  ~Lock() { xSemaphoreGive(g_mx); }
};

static PetSave& active_pet() {
  if (g_active_pet >= 0 && g_active_pet < kMaxPets) return g_save.pets[g_active_pet];
  for (int i = 0; i < kMaxPets; i++) {
    if (g_save.pets[i].phase != PH_NONE) {
      g_active_pet = i;
      g_save.active_pet = i;
      return g_save.pets[i];
    }
  }
  g_active_pet = 0;
  g_save.active_pet = 0;
  return g_save.pets[0];
}

static void ai_record_choice(int slot) {
  if (g_ai_log_n >= 24) return;
  Lock l;
  const PetSave& p = active_pet();
  BattlePetData bp = BattleEngine::from_save(p);
  int st = g_battle_is_p2p ? p2p::ai_state() : 0;
  int act = BattleEngine::ai_action_for_slot(slot, bp);
  g_ai_log[g_ai_log_n++] = {(uint8_t)st, (uint8_t)act};
}

static void ai_commit_battle(PetSave& p, bool won) {
  int rw = won ? 3 : -2;
  for (int i = 0; i < g_ai_log_n; i++) {
    ai_update(p, g_ai_log[i].state, g_ai_log[i].action, rw);
  }
  ai_finish_battle(p, won);
  g_ai_log_n = 0;
}

// Đồng bộ ví Tinh Quang & kho vật phẩm chung vào active_pet() trước khi gọi hàm pet_core
static void sync_shared_to_pet(PetSave& p) {
  p.coins = g_save.coins;
  memcpy(p.inv, g_save.inv, sizeof g_save.inv);
}
static void sync_pet_to_shared(const PetSave& p) {
  g_save.coins = p.coins;
  memcpy(g_save.inv, p.inv, sizeof g_save.inv);
}
static void sync_ui_shared() {
  g_ui_save.coins = g_save.coins;
  memcpy(g_ui_save.inv, g_save.inv, sizeof g_save.inv);
  g_ui_save.admin_pet_mask = g_save.admin_pet_mask;
  g_ui_save.active_pet = g_active_pet;
  for (int i = 0; i < kMaxPets; i++) g_ui_save.pets[i] = g_save.pets[i];
}

static bool active_pet_is_admin_created() {
  Lock l;
  return g_active_pet >= 0 && g_active_pet < kMaxPets &&
         (g_save.admin_pet_mask & (1u << g_active_pet)) != 0;
}

static void save(bool force = false) {
  int64_t now = time(nullptr);
  if (!force && !g_dirty && now - g_last_save < 300) return;
  nvs_handle_t h;
  if (nvs_open("lt", NVS_READWRITE, &h) != ESP_OK) return;
  g_save.active_pet = g_active_pet;
  nvs_set_blob(h, "save", &g_save, sizeof g_save);
  nvs_commit(h);
  nvs_close(h);
  g_dirty = false;
  g_last_save = now;
  ESP_LOGI(TAG, "Game save saved to NVS");
}

static void init_new_save() {
  memset(&g_save, 0, sizeof g_save);
  g_save.ver = kMultiSaveVer;
  g_save.active_pet = -1;
  for (int i = 0; i < kMaxPets; i++) {
    new_game(g_save.pets[i], (uint32_t)esp_timer_get_time() ^ 0xA5A5u ^ (i * 131u));
    g_save.pets[i].coins = 0;
  }
  g_save.coins = bal::kStartCoins;
  g_save.inv[1] = 3;  // 3 Quả Mọng khởi đầu
  g_save.inv[5] = 2;  // 2 Xà Phòng để tắm
  g_active_pet = -1;
  g_ui_save = g_save;
}

static void load() {
  nvs_handle_t h;
  size_t n = sizeof g_save;
  MultiPetSave tmp;
  if (nvs_open("lt", NVS_READONLY, &h) == ESP_OK) {
    if (nvs_get_blob(h, "save", &tmp, &n) == ESP_OK && n == sizeof tmp && tmp.ver == kMultiSaveVer) {
      g_save = tmp;
      nvs_close(h);
      g_active_pet = g_save.active_pet;
      // Đảm bảo có ít nhất vài vật phẩm khởi đầu nếu save cũ trống
      g_ui_save = g_save;
      ESP_LOGI(TAG, "MultiPet v%d save loaded, active=%d", kMultiSaveVer, g_active_pet);
      return;
    }
    nvs_close(h);
  }
  init_new_save();
  ESP_LOGI(TAG, "Created new MultiPet v%d game", kMultiSaveVer);
}

static const char* res_text(Result r) {
  switch (r) {
    case R_OK: return nullptr;
    case R_SLEEPING: return "Thú đang ngủ";
    case R_SICK: return "Thú đang ốm";
    case R_TOO_SOON: return "Nghỉ chút đã (30')";
    case R_NO_ENERGY: return "Hết năng lượng";
    case R_HUNGRY: return "Thú đói quá";
    case R_FULL: return "Thú no rồi";
    case R_NO_ITEM: return "Hết vật phẩm";
    case R_NO_COINS: return "Không đủ Tinh Quang";
    case R_CAP: return "Đã đạt giới hạn";
    default: return "Không làm được";
  }
}

static void report(Result r, const TickResult* tr = nullptr, bool play_ok_tap = true) {
  if (const char* t = res_text(r)) {
    ui::toast(t);
    audio::play(audio::Sfx::Error);
  } else if (tr && tr->evolved) {
    ui::toast("Tiến hóa!!!");
    ui::notify_action_anim("win", 2200);
    audio::play(audio::Sfx::Evolve);
  } else if (tr && tr->leveled) {
    ui::toast("Lên cấp!");
    ui::notify_action_anim("win", 1800);
    audio::play(audio::Sfx::LevelUp);
  } else if (tr && tr->n_new) {
    ui::toast("Học kỹ năng mới!");
    audio::play(audio::Sfx::Happy);
  } else if (play_ok_tap) {
    audio::play(audio::Sfx::Tap);
  }
  g_dirty = true;
}

static void send_pet_json(char* buf, size_t n) {
  Lock l;
  if (!to_battle_json(active_pet(), buf, n)) buf[0] = 0;
}

static bool get_ready_battle_pet(BattlePetData& out, const char** err_msg) {
  Lock l;
  const PetSave& p = active_pet();
  if (p.phase != PH_PET) { if (err_msg) *err_msg = "Chưa có linh thú đã nở!"; return false; }
  if (p.sleeping) { if (err_msg) *err_msg = "Thú đang ngủ — hãy đánh thức!"; return false; }
  if (p.sick) { if (err_msg) *err_msg = "Thú đang ốm — dùng Thuốc Bổ!"; return false; }
  out = BattleEngine::from_save(p);
  return true;
}

static void trigger_p2p_seek() {
  if (ui::in_battle()) {
    ui::toast("Đang trong trận đấu!");
    return;
  }
  if (p2p::state() == p2p::State::Seeking || p2p::state() == p2p::State::Handshake) {
    p2p::stop_search();
    return;
  }
  if (active_pet_is_admin_created()) {
    ui::toast("Thú Admin không thể đấu PvP!");
    audio::play(audio::Sfx::Error);
    return;
  }
  BattlePetData bp;
  const char* err = nullptr;
  if (!get_ready_battle_pet(bp, &err)) {
    ui::toast(err ? err : "Không thể ghép đấu");
    audio::play(audio::Sfx::Error);
    return;
  }
  p2p::start_seek(bp);
}

// ---------- Hành động từ UI ----------
static const ui::Actions kActions = {
  /*use_item*/ [](int id) {
    Result r;
    {
      Lock l;
      PetSave& p = active_pet();
      sync_shared_to_pet(p);
      r = use_item(p, id, time(nullptr));
      sync_pet_to_shared(p);
      sync_ui_shared();
    }
    if (r == R_OK) {
      g_dirty = true;
      const ItemDef* it = item_def(id);
      if (id == 5) { audio::play(audio::Sfx::Bath); ui::notify_action_anim("bath", 1500); ui::toast("Thơm tho sạch sẽ!"); }
      else if (id == 6) { audio::play(audio::Sfx::Play); ui::notify_action_anim("happy", 1500); ui::toast("Vui quá đi!"); }
      else if (id == 7) { audio::play(audio::Sfx::Heal); ui::notify_action_anim("happy", 1500); ui::toast("Khỏe lại rồi!"); }
      else if (it && it->kind == 0) { audio::play(audio::Sfx::Eat); ui::notify_action_anim("eat", 1500); }
      else { audio::play(audio::Sfx::Buff); ui::notify_action_anim("happy", 1200); }
    } else {
      report(r);
    }
  },
  /*buy_item*/ [](int id) -> bool {
    Result r;
    {
      Lock l;
      PetSave& p = active_pet();
      sync_shared_to_pet(p);
      r = lt::buy_item(p, id, 1);
      sync_pet_to_shared(p);
      sync_ui_shared();
    }
    report(r);
    return r == R_OK;
  },
  /*play*/ []() {
    Result r;
    {
      Lock l;
      r = play(active_pet());
      sync_ui_shared();
    }
    if (r == R_OK) {
      g_dirty = true;
      audio::play(audio::Sfx::Play);
      ui::notify_action_anim("happy", 1600);
    } else {
      report(r);
    }
  },
  /*train*/ [](int kind, int idx, int mult) {
    TickResult tr;
    Result r;
    {
      Lock l;
      r = kind == 0 ? train_stat(active_pet(), idx, mult, time(nullptr), &tr)
                    : train_skill(active_pet(), idx, mult, time(nullptr), &tr);
      sync_ui_shared();
    }
    if (r == R_OK) {
      if (!tr.leveled && !tr.evolved) ui::notify_action_anim("win", 1300);
      if (mult >= 150) ui::toast("Xuất sắc! x1.5 XP");
      else if (mult >= 110) ui::toast("Tốt! x1.1 XP");
    }
    report(r, &tr, r == R_OK && !tr.leveled && !tr.evolved);
  },
  /*battle*/ [](const char* mode) {
    if (!strcmp(mode, "p2p")) {
      trigger_p2p_seek();
      return;
    }
    if (!strcmp(mode, "pvp") && active_pet_is_admin_created()) {
      ui::toast("Thú Admin không thể đấu PvP!");
      audio::play(audio::Sfx::Error);
      return;
    }
    if (!net::ws_up()) {
      ui::toast("Chưa kết nối server local");
      audio::play(audio::Sfx::Error);
      return;
    }
    BattlePetData bp;
    const char* err = nullptr;
    if (!get_ready_battle_pet(bp, &err)) {
      ui::toast(err ? err : "Không thể đấu");
      audio::play(audio::Sfx::Error);
      return;
    }
    strncpy(g_last_server_mode, mode, sizeof(g_last_server_mode) - 1);
    g_battle_is_p2p = false;
    char j[400];
    send_pet_json(j, sizeof j);
    net::send_queue(mode, j, true);
    audio::play(audio::Sfx::P2pSeek);
    ui::toast(!strcmp(mode, "pvp") ? "Đang tìm đối thủ server…" : "Đang vào phòng tập bot…");
  },
  /*sleep_toggle*/ []() {
    Result r;
    bool now_sleeping = false;
    {
      Lock l;
      PetSave& p = active_pet();
      if (p.sleeping) {
        r = wake_up(p, time(nullptr));
        now_sleeping = false;
      } else {
        r = put_to_sleep(p);
        now_sleeping = true;
      }
      sync_ui_shared();
    }
    if (r == R_OK) {
      g_dirty = true;
      audio::play_force(now_sleeping ? audio::Sfx::Sleep : audio::Sfx::Wake);
      ui::toast(now_sleeping ? "Chúc bé ngủ ngon…" : "Chào buổi sáng!");
    } else {
      report(r);
    }
  },
  /*pick_egg*/ [](int t) {
    {
      Lock l;
      int slot = -1;
      for (int i = 0; i < kMaxPets; i++) {
        if (g_save.pets[i].phase == PH_NONE) { slot = i; break; }
      }
      if (slot < 0) {
        ui::toast("Đã hết 6 slot!");
        return;
      }
      start_egg(g_save.pets[slot], t, time(nullptr));
      g_save.active_pet = slot;
      g_active_pet = slot;
      sync_ui_shared();
      g_dirty = true;
      save(true);
    }
    audio::play(audio::Sfx::EggTap);
    ui::toast("Gõ trứng để nở nhanh!");
  },
  /*knock_egg*/ []() {
    TickResult tr;
    int old_crack = 0, new_crack = 0;
    PetSave snap;
    Result r;
    {
      Lock l;
      PetSave& p = active_pet();
      old_crack = p.egg_crack;
      r = knock_egg(p, time(nullptr), &tr);
      new_crack = p.egg_crack;
      snap = p;
      sync_ui_shared();
      if (r == R_OK) g_dirty = true;
    }
    if (r != R_OK) return;
    if (tr.hatched) {
      save(true);
      ui::show_hatch_result(snap);
    } else if (new_crack > old_crack) {
      audio::play(audio::Sfx::EggCrack);
      ui::toast("Rắc! Trứng sắp nứt thêm!");
    } else {
      audio::play(audio::Sfx::EggTap);
    }
  },
  /*pick_skill*/ [](int slot) {
    ai_record_choice(slot);
    if (g_battle_is_p2p) p2p::send_action(slot);
    else net::send_action(g_battle_id, slot);
  },
  /*auto_pick_slot*/ [](const int pp[4], int my_sp) -> int {
    int8_t q_copy[12][4] = {};
    PetSave snap;
    { Lock l; snap = active_pet(); memcpy(q_copy, snap.ai_q, sizeof q_copy); }
    if (g_battle_is_p2p) return p2p::auto_pick(q_copy);
    // Server battle fallback: chọn chiêu mạnh nhất đủ PP/SP theo Q-table
    int best = kSlotBasic;
    double best_s = 18.0 + (my_sp < 45 ? 16.0 : 0.0) + q_copy[0][0] * 0.5;
    BattlePetData bp = BattleEngine::from_save(snap);
    for (int i = 0; i < snap.nslots; i++) {
      if (pp[i] <= 0) continue;
      const SkillDef* sk = skill_def(snap.slots[i].id);
      if (!sk || my_sp < skill_sp_cost(sk)) continue;
      int act = BattleEngine::ai_action_for_slot(i, bp);
      double s = (sk->cat == 2 ? 22.0 : sk->power * (1.0 + 0.08 * snap.slots[i].m)) + q_copy[0][act] * 0.5;
      if (s > best_s) { best_s = s; best = i; }
    }
    return best;
  },
  /*pick_pet*/ [](int index) {
    if (index < 0 || index >= kMaxPets) return;
    {
      Lock l;
      g_save.active_pet = index;
      g_active_pet = index;
      sync_ui_shared();
      g_dirty = true;
      save(true);
    }
    audio::play(audio::Sfx::Tap);
  },
  /*delete_pet*/ [](int index) {
    if (index < 0 || index >= kMaxPets) return;
    bool ok = false;
    {
      Lock l;
      ok = release_pet(g_save, index);
      if (ok) {
        g_active_pet = g_save.active_pet;
        sync_ui_shared();
        g_dirty = true;
        save(true);
      }
    }
    if (ok) {
      audio::play(audio::Sfx::Tap);
      ui::toast("Đã thả linh thú.");
    }
  },
  /*admin_spawn*/ [](int slot, int species_id, int lvl) {
    if (slot < 0 || slot >= kMaxPets) {
      Lock l;
      slot = (g_save.active_pet >= 0 && g_save.active_pet < kMaxPets) ? g_save.active_pet : 0;
    }
    PetSave snap;
    bool ok = false;
    {
      Lock l;
      ok = admin_spawn_pet(g_save.pets[slot], species_id, lvl, time(nullptr));
      if (ok) {
        g_save.admin_pet_mask |= (uint8_t)(1u << slot);
        g_save.active_pet = (int8_t)slot;
        g_active_pet = slot;
        sync_ui_shared();
        snap = g_save.pets[slot];
        g_dirty = true;
        save(true);
      }
    }
    if (ok) {
      audio::play(audio::Sfx::Special);
      char msg[48];
      snprintf(msg, sizeof msg, "[Admin] %s Lv%d!", snap.name, snap.lvl);
      ui::toast(msg);
    }
  },
  /*select_pet_menu*/ []() {
    ui::select_pet_menu();
  },
  /*pet_touch*/ []() {
    // Phản hồi vuốt ve thân thiện
    ui::notify_action_anim("happy", 900);
  },
  /*p2p_cancel*/ []() {
    p2p::stop_search();
  },
  /*battle_rematch*/ []() {
    if (active_pet_is_admin_created() &&
        (g_battle_is_p2p || !strcmp(g_last_server_mode, "pvp"))) {
      ui::toast("Thú Admin không thể đấu PvP!");
      audio::play(audio::Sfx::Error);
      return;
    }
    if (g_battle_is_p2p) {
      BattlePetData bp;
      const char* err = nullptr;
      if (!get_ready_battle_pet(bp, &err)) {
        ui::toast(err ? err : "Thú chưa sẵn sàng!");
        return;
      }
      p2p::request_rematch(bp);
    } else {
      ui::battle_close();
      if (!net::ws_up()) { ui::toast("Chưa kết nối server"); return; }
      char j[400];
      send_pet_json(j, sizeof j);
      net::send_queue(g_last_server_mode, j, true);
      ui::toast("Đang ghép trận mới…");
    }
  },
  /*battle_switch_pet*/ []() {
    ui::set_picking_for_rematch(true);
    ui::select_pet_menu();
  },
  /*battle_leave*/ []() {
    if (g_battle_is_p2p) p2p::leave_session();
    g_battle_is_p2p = false;
    ui::battle_close();
  },
  /*get_config*/ []() -> const AppConfig* {
    return &g_cfg;
  },
  /*save_config*/ [](const AppConfig& c, bool reboot) {
    g_cfg = c;
    config::save(&g_cfg);
    apply_runtime_settings(g_cfg);
    if (reboot) {
      { Lock l; save(true); }
      vTaskDelay(pdMS_TO_TICKS(150));
      esp_restart();
    }
  },
  /*enter_ap_mode*/ []() {
    { Lock l; save(true); }
    config::force_ap_next_boot();
    vTaskDelay(pdMS_TO_TICKS(150));
    esp_restart();
  },
  /*reboot_device*/ []() {
    { Lock l; save(true); }
    vTaskDelay(pdMS_TO_TICKS(150));
    esp_restart();
  },
  /*get_sys_info*/ [](char* buf, size_t cap) {
    int up_s = (int)(esp_timer_get_time() / 1000000LL);
    int rssi = 0;
    wifi_ap_record_t ap;
    if (net::wifi_up() && esp_wifi_sta_get_ap_info(&ap) == ESP_OK) rssi = ap.rssi;
    snprintf(buf, cap,
             "Board: %s (%dx%d)\n"
             "Data hash: %s\n"
             "WiFi: %s (RSSI %d dBm)\n"
             "Server: %s\n"
             "Free heap: %lu KB | Uptime: %dm%02ds",
             hal::board().id, hal::screen_w(), hal::screen_h(),
             kDataHash,
             net::wifi_up() ? g_cfg.wifi_ssid : "Offline", rssi,
             net::ws_up() ? "Online" : "Offline",
             (unsigned long)(esp_get_free_heap_size() / 1024),
             up_s / 60, up_s % 60);
  },
};

// ---------- Callbacks LAN P2P ----------
static const p2p::Callbacks kP2pCb = {
  /*on_state*/ [](p2p::State st, const char* msg) {
    if (st == p2p::State::Seeking || st == p2p::State::Handshake) {
      ui::show_p2p_overlay(true, msg);
    } else if (st == p2p::State::Idle) {
      ui::show_p2p_overlay(false, nullptr);
      if (msg && msg[0]) ui::toast(msg);
      if (g_battle_is_p2p && ui::in_battle()) {
        g_battle_is_p2p = false;
        ui::battle_close();
      }
    }
  },
  /*on_match_found*/ [](int bid, int side, const char* info_json, const char* opp_name) {
    g_battle_is_p2p = true;
    g_battle_id = bid;
    g_side = side;
    g_ai_log_n = 0;
    cJSON* info = cJSON_Parse(info_json);
    if (info) {
      ui::battle_begin(bid, side, info, opp_name, true);
      cJSON_Delete(info);
    }
  },
  /*on_turn_request*/ [](const int pp[4], int my_sp, int opp_sp) {
    ui::battle_ask(pp, my_sp, opp_sp);
  },
  /*on_turn_result*/ [](const char* events_json) {
    cJSON* ev = cJSON_Parse(events_json);
    if (ev) {
      ui::battle_events(ev);
      cJSON_Delete(ev);
    }
  },
  /*on_battle_end*/ [](bool won, int xp, int coins, bool is_p2p) {
    {
      Lock l;
      PetSave& p = active_pet();
      sync_shared_to_pet(p);
      TickResult tr;
      apply_battle_result(p, xp, coins, won, &tr);
      ai_commit_battle(p, won);
      sync_pet_to_shared(p);
      sync_ui_shared();
      g_dirty = true;
      save(true);
    }
    ui::battle_end(won, xp, coins, is_p2p);
  },
  /*on_peer_status*/ [](const char* msg) {
    if (ui::in_post_battle()) ui::battle_peer_note(msg);
    else if (msg) ui::toast(msg);
  },
};

// ---------- Tin nhắn từ Server WebSocket ----------
static void on_msg(const char* data, int len) {
  cJSON* m = cJSON_Parse(data);
  if (!m) return;
  const char* t = cJSON_GetStringValue(cJSON_GetObjectItem(m, "t"));
  if (!t) { cJSON_Delete(m); return; }

  if (!strcmp(t, "welcome")) {
    cJSON* ok = cJSON_GetObjectItem(m, "data_ok");
    if (ok && cJSON_IsFalse(ok)) ui::toast("Dữ liệu game lệch server!");
  } else if (!strcmp(t, "match_found")) {
    g_battle_is_p2p = false;
    g_ai_log_n = 0;
    g_battle_id = cJSON_GetObjectItem(m, "battle")->valueint;
    g_side = cJSON_GetObjectItem(m, "side")->valueint;
    const char* opp = cJSON_GetStringValue(cJSON_GetObjectItem(m, "oppName"));
    ui::battle_begin(g_battle_id, g_side, cJSON_GetObjectItem(m, "info"), opp ? opp : "Đối thủ", false);
  } else if (!strcmp(t, "turn_request")) {
    int pp[4] = {0, 0, 0, 0};
    cJSON* a = cJSON_GetObjectItem(m, "pp");
    for (int i = 0; i < 4 && a && i < cJSON_GetArraySize(a); i++) pp[i] = cJSON_GetArrayItem(a, i)->valueint;
    int my_sp = 100, opp_sp = 100;
    cJSON* spj = cJSON_GetObjectItem(m, "sp");
    if (spj && cJSON_GetArraySize(spj) >= 2) {
      my_sp = cJSON_GetArrayItem(spj, g_side)->valueint;
      opp_sp = cJSON_GetArrayItem(spj, 1 - g_side)->valueint;
    }
    ui::battle_ask(pp, my_sp, opp_sp);
  } else if (!strcmp(t, "turn_result")) {
    ui::battle_events(cJSON_GetObjectItem(m, "events"));
  } else if (!strcmp(t, "battle_end")) {
    cJSON* r = cJSON_GetObjectItem(m, "reward");
    bool won = cJSON_IsTrue(cJSON_GetObjectItem(r, "won"));
    int xp = cJSON_GetObjectItem(r, "xp")->valueint;
    int c = cJSON_GetObjectItem(r, "coins")->valueint;
    {
      Lock l;
      PetSave& p = active_pet();
      sync_shared_to_pet(p);
      TickResult tr;
      apply_battle_result(p, xp, c, won, &tr);
      ai_commit_battle(p, won);
      sync_pet_to_shared(p);
      sync_ui_shared();
      g_dirty = true;
      save(true);
    }
    ui::battle_end(won, xp, c, false);
  } else if (!strcmp(t, "error")) {
    const char* code = cJSON_GetStringValue(cJSON_GetObjectItem(m, "code"));
    ui::toast(code && !strcmp(code, "data_mismatch") ? "Dữ liệu lệch server" : "Lỗi server");
  }
  cJSON_Delete(m);
}

static void on_connect() {
  char j[400];
  send_pet_json(j, sizeof j);
  net::send_hello(j[0] ? j : nullptr);
}

// ---------- Task nút vật lý tùy chọn (chỉ bật nếu board profile có boot_btn >= 0) ----------
static void boot_btn_task(void*) {
  hal::init_boot_button();
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(50));
    if (hal::boot_button_pressed()) {
      ESP_LOGI(TAG, "Optional button pressed -> toggle LAN P2P auto-scan!");
      audio::play(audio::Sfx::Tap);
      trigger_p2p_seek();
    }
  }
}

// ---------- Task game: 1 giây/lần ----------
static void game_task(void*) {
  ESP_LOGI(TAG, "Game task started");
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(1000));
    int64_t now = time(nullptr);
    TickResult r = {};
    PetSave snap;
    bool hatched_now = false;
    {
      Lock l;
      for (int i = 0; i < kMaxPets; i++) {
        if (g_save.pets[i].phase == PH_EGG) {
          // Đếm ngược trứng từng giây kể cả khi chưa đồng bộ NTP!
          TickResult er;
          tick_egg_second(g_save.pets[i], now, &er);
          if (er.hatched) {
            g_dirty = true;
            if (i == g_active_pet) { r = er; hatched_now = true; }
          }
        } else if (g_save.pets[i].phase == PH_PET && net::time_valid()) {
          TickResult tr = tick(g_save.pets[i], now);
          if (tr.minutes) g_dirty = true;
          if (i == g_active_pet) r = tr;
        }
      }
      if (g_dirty) save();
      sync_ui_shared();
      snap = (g_active_pet >= 0 && g_active_pet < kMaxPets) ? g_save.pets[g_active_pet] : g_save.pets[0];
    }

    if (hatched_now) {
      save(true);
      ui::show_hatch_result(snap);
    } else if (r.evolved) {
      ui::toast("Tiến hóa!!!");
      ui::notify_action_anim("win", 2200);
      audio::play(audio::Sfx::Evolve);
    } else if (r.leveled) {
      ui::toast("Lên cấp!");
      ui::notify_action_anim("win", 1800);
      audio::play(audio::Sfx::LevelUp);
    } else if (r.got_sick) {
      ui::toast("Thú bị ốm!");
      audio::play(audio::Sfx::Error);
    }

    ui::refresh(now, net::wifi_up(), net::ws_up(), snap);
  }
}

extern "C" void app_main(void) {
  ESP_LOGI(TAG, "=== LINH THU STARTING ===");

  esp_err_t e = nvs_flash_init();
  if (e == ESP_ERR_NVS_NO_FREE_PAGES || e == ESP_ERR_NVS_NEW_VERSION_FOUND) {
    nvs_flash_erase();
    nvs_flash_init();
  } else if (e != ESP_OK) {
    ESP_LOGE(TAG, "nvs_flash_init failed: %s", esp_err_to_name(e));
    return;
  }

  bool has_config = config::load(&g_cfg);

  if (!has_config || !g_cfg.configured) {
    if (!hal::init_display_and_touch()) { ESP_LOGE(TAG, "LCD init failed!"); return; }
    audio::init();
    apply_runtime_settings(g_cfg);
    ui::show_ap_mode();
    start_ap_mode("LinhThu_Config", "linhthu123");
    while (1) vTaskDelay(pdMS_TO_TICKS(1000));
    return;
  }

  g_mx = xSemaphoreCreateMutex();
  load();

  if (!hal::init_display_and_touch()) { ESP_LOGE(TAG, "LCD init failed!"); return; }
  audio::init();
  apply_runtime_settings(g_cfg);
  ui::init(kActions, &g_ui_save);

  net::start(g_cfg.wifi_ssid, g_cfg.wifi_pass, g_cfg.server_url, on_msg, on_connect);
  p2p::start(kP2pCb);

  if (hal::board().btn.boot_btn >= 0) {
    xTaskCreate(boot_btn_task, "boot_btn", 3072, nullptr, 6, nullptr);
  }
  xTaskCreate(game_task, "game", 6144, nullptr, 5, nullptr);

  ESP_LOGI(TAG, "NORMAL MODE ACTIVE | Board=%s (%dx%d) | WiFi=%s | Server=%s | P2P=UDP:42110 (auto-scan)",
           hal::board().id, hal::screen_w(), hal::screen_h(), g_cfg.wifi_ssid, g_cfg.server_url);
}
