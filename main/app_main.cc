// Linh Thú — app chính: ghép pet_core (logic) + pet_ui (LVGL) + pet_net (WiFi/NTP/WS) + NVS.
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
#include "ui.h"
#include "audio.h"
#include "pet_core.h"
#include "config.h"  // Cấu hình runtime
#include "ap_mode.h" // AP mode
#include "sdkconfig.h"

static const char* TAG = "lt_main";
using namespace lt;
using namespace lt::config;

extern "C" const char* lt_data_hash() { return kDataHash; }

static MultiPetSave g_save;                              // nguồn sự thật, bảo vệ bằng g_mx
static PetSave g_view;                                   // bản sao con đang hoạt động cho UI (chỉ ghi dưới lvgl lock)
static int8_t g_active_pet = -1;                         // Index của con đang hoạt động

// Helper function: Lấy con đang hoạt động (hoặc con đầu tiên nếu chưa chọn)
static PetSave& active_pet() {
  if (g_active_pet >= 0 && g_active_pet < kMaxPets) {
    return g_save.pets[g_active_pet];
  }
  // Nếu chưa có con nào hoạt động, tìm con đầu tiên có thú
  for (int i = 0; i < kMaxPets; i++) {
    if (g_save.pets[i].phase != PH_NONE) {
      g_active_pet = i;
      return g_save.pets[i];
    }
  }
  // Nếu chưa có con nào, trả về con 0
  g_active_pet = 0;
  return g_save.pets[0];
}
// THỨ TỰ KHÓA BẮT BUỘC: lvgl lock → g_mx. Không bao giờ gọi ui:: khi đang giữ g_mx (sẽ deadlock với task LVGL).
static SemaphoreHandle_t g_mx;                           // bảo vệ g_pet (UI callback + net callback + game task)
static bool g_dirty; static int64_t g_last_save;
struct Lock { Lock() { xSemaphoreTake(g_mx, portMAX_DELAY); } ~Lock() { xSemaphoreGive(g_mx); } };

static void save(bool force = false) {
  int64_t now = time(nullptr); if (!force && !g_dirty && now - g_last_save < 300) return;            // ≤ 1 lần/5 phút (bảo vệ flash)
  nvs_handle_t h; if (nvs_open("lt", NVS_READWRITE, &h) != ESP_OK) return;
  nvs_set_blob(h, "save", &g_save, sizeof g_save); nvs_commit(h); nvs_close(h); g_dirty = false; g_last_save = now;
  ESP_LOGI(TAG, "Game save saved to NVS");
}

static void load() {
  nvs_handle_t h; size_t n = sizeof g_save; MultiPetSave tmp;
  // Thử load phiên bản mới (MultiPetSave)
  if (nvs_open("lt", NVS_READONLY, &h) == ESP_OK) {
    if (nvs_get_blob(h, "save", &tmp, &n) == ESP_OK && n == sizeof tmp && tmp.ver == kMultiSaveVer) { 
      g_save = tmp; nvs_close(h); 
      g_active_pet = g_save.active_pet;
      ESP_LOGI(TAG, "MultiPet save loaded: %d pets, active=%d", kMaxPets, g_active_pet); 
      return; 
    }
    // Thử load phiên bản cũ (PetSave đơn)
    PetSave old_pet;
    n = sizeof old_pet;
    if (nvs_get_blob(h, "pet", &old_pet, &n) == ESP_OK && n == sizeof old_pet && old_pet.ver == kSaveVer) { 
      // Chuyển đổi sang MultiPetSave
      memset(&g_save, 0, sizeof g_save);
      g_save.ver = kMultiSaveVer;
      g_save.pets[0] = old_pet;
      g_save.active_pet = 0;
      g_save.coins = old_pet.coins;
      memcpy(g_save.inv, old_pet.inv, sizeof old_pet.inv);
      nvs_close(h); 
      g_active_pet = 0;
      ESP_LOGI(TAG, "Converted old save to MultiPet"); 
      return; 
    }
    nvs_close(h);
  }
  // Khởi tạo game mới
  memset(&g_save, 0, sizeof g_save);
  g_save.ver = kMultiSaveVer;
  g_save.active_pet = -1;
  for (int i = 0; i < kMaxPets; i++) {
    new_game(g_save.pets[i], (uint32_t)esp_timer_get_time() ^ 0xA5A5u ^ i);
    g_save.pets[i].coins = 0; // Tinh Quang sẽ dùng chung
  }
  g_save.coins = bal::kStartCoins;
  g_active_pet = -1;
  ESP_LOGI(TAG, "Created new MultiPet game");
}

static const char* res_text(Result r) {
  switch (r) { 
    case R_OK: return nullptr; 
    case R_SLEEPING: return "Thú đang ngủ"; 
    case R_SICK: return "Thú đang ốm"; 
    case R_TOO_SOON: return "Nghỉ chút đã (hồi chiêu 30')"; 
    case R_NO_ENERGY: return "Hết năng lượng";
    case R_HUNGRY: return "Thú đói quá"; 
    case R_FULL: return "Thú no rồi"; 
    case R_NO_ITEM: return "Hết vật phẩm"; 
    case R_NO_COINS: return "Không đủ Tinh Quang"; 
    case R_CAP: return "Đã đạt giới hạn"; 
    default: return "Không làm được"; 
  }
}

static void report(Result r, const TickResult* tr = nullptr) {   // gọi từ callback UI (đã giữ lvgl lock)
  if (const char* t = res_text(r)) { 
    ESP_LOGI(TAG, "Action result: %s", t);
    ui::toast(t); 
    audio::play(audio::Sfx::Error); 
  }
  else if (tr && tr->evolved) { 
    ESP_LOGI(TAG, "Pet evolved!");
    ui::toast("Tiến hóa!!!"); 
    audio::play(audio::Sfx::Evolve); 
  } 
  else if (tr && tr->leveled) { 
    ESP_LOGI(TAG, "Pet leveled up to %d", active_pet().lvl);
    ui::toast("Lên cấp!"); 
    audio::play(audio::Sfx::LevelUp); 
  } 
  else if (tr && tr->n_new) { 
    ESP_LOGI(TAG, "Learned %d new skills", tr->n_new);
    ui::toast("Học skill mới!"); 
    audio::play(audio::Sfx::Happy); 
  } 
  else {
    ESP_LOGV(TAG, "Action: OK");
    audio::play(audio::Sfx::Tap); 
  }
  g_dirty = true; g_view = active_pet();
}

static void send_pet_json(char* buf, size_t n) { 
  Lock l; 
  if (!to_battle_json(active_pet(), buf, n)) buf[0] = 0; 
  ESP_LOGV(TAG, "Pet JSON: %s", buf);
}

// ---------- hành động từ UI ----------
static const ui::Actions kActions = {
  /*use_item*/ [](int id) { 
    ESP_LOGI(TAG, "Action: use_item %d", id); 
    Lock l; Result r = use_item(active_pet(), id, time(nullptr)); report(r); 
    if (r == R_OK) audio::play(audio::Sfx::Eat); 
  },
  /*buy_item*/ [](int id) -> bool { 
    ESP_LOGI(TAG, "Action: buy_item %d", id); 
    Lock l; Result r = lt::buy_item(active_pet(), id, 1); report(r); 
    return r == R_OK; 
  },
  /*play*/ []() { 
    ESP_LOGI(TAG, "Action: play"); 
    Lock l; Result r = play(active_pet()); report(r); 
    if (r == R_OK) audio::play(audio::Sfx::Happy); 
  },
  /*train*/ [](int kind, int idx, int mult) { 
    ESP_LOGI(TAG, "Action: train kind=%d idx=%d mult=%d", kind, idx, mult); 
    Lock l; TickResult tr; 
    Result r = kind == 0 ? train_stat(active_pet(), idx, mult, time(nullptr), &tr) : train_skill(active_pet(), idx, mult, time(nullptr), &tr); 
    report(r, &tr); 
  },
  /*battle*/ [](const char* mode) {
    ESP_LOGI(TAG, "Action: battle mode=%s", mode);
    if (!net::ws_up()) { 
      ESP_LOGW(TAG, "WS not connected, cannot battle");
      ui::toast("Chưa kết nối server"); 
      return; 
    } 
    { 
      Lock l; 
      if (active_pet().phase != PH_PET) { 
        ESP_LOGW(TAG, "No pet available, cannot battle");
        ui::toast("Chưa có thú"); 
        return; 
      } 
      if (active_pet().sleeping) { 
        ESP_LOGW(TAG, "Pet is sleeping, cannot battle");
        ui::toast("Thú đang ngủ"); 
        return; 
      } 
      if (active_pet().sick) { 
        ESP_LOGW(TAG, "Pet is sick, cannot battle");
        ui::toast("Thú đang ốm"); 
        return; 
      } 
    }
    char j[400]; send_pet_json(j, sizeof j); 
    net::send_queue(mode, j, true); 
    ui::toast(!strcmp(mode, "pvp") ? "Đang tìm đối thủ…" : "Đang vào phòng tập…"); 
  },
  /*sleep_toggle*/ []() { 
    ESP_LOGI(TAG, "Action: sleep_toggle (current: %s)", active_pet().sleeping ? "sleeping" : "awake");
    Lock l; Result r = active_pet().sleeping ? wake_up(active_pet(), time(nullptr)) : put_to_sleep(active_pet()); report(r); 
  },
  /*pick_egg*/ [](int t) { 
    ESP_LOGI(TAG, "Action: pick_egg type=%d", t);
    Lock l;
    // Tìm slot trống đầu tiên
    int slot = -1;
    for (int i = 0; i < kMaxPets; i++) {
      if (g_save.pets[i].phase == PH_NONE) {
        slot = i;
        break;
      }
    }
    if (slot < 0) {
      ESP_LOGW(TAG, "No empty slot for new egg");
      ui::toast("Đã hết slot!");
      return;
    }
    start_egg(g_save.pets[slot], t, time(nullptr));
    g_save.active_pet = slot;
    g_active_pet = slot;
    g_view = g_save.pets[slot];
    g_dirty = true; 
    save(true); 
  },
  /*warm_egg*/ []() { 
    ESP_LOGI(TAG, "Action: warm_egg");
    Lock l; report(warm_egg(active_pet(), time(nullptr))); 
  },
  /*pick_skill*/ [](int slot) { 
    ESP_LOGI(TAG, "Action: pick_skill slot=%d", slot);
    extern int g_battle_id; 
    net::send_action(g_battle_id, slot); 
  },
  /*pick_pet*/ [](int index) { 
    ESP_LOGI(TAG, "Action: pick_pet index=%d", index);
    if (index < 0 || index >= kMaxPets) return;
    Lock l;
    g_save.active_pet = index;
    g_active_pet = index;
    g_view = g_save.pets[index];
    g_dirty = true;
    save(true);
    ESP_LOGI(TAG, "Selected pet %d", index);
  },
  /*select_pet_menu*/ []() { 
    ESP_LOGI(TAG, "Action: open pet selection menu");
    ui::select_pet_menu();
  },
};

int g_battle_id = 0; 
static int g_side = 0;

// ---------- tin nhắn từ server (chạy trong task WS; UI tự khóa LVGL) ----------
static void on_msg(const char* data, int len) {
  ESP_LOGV(TAG, "WS message received (%d bytes): %.*s", len, len, data);
  cJSON* m = cJSON_Parse(data); 
  if (!m) { 
    ESP_LOGE(TAG, "Failed to parse JSON"); 
    return; 
  }
  
  const char* t = cJSON_GetObjectItem(m, "t") ? cJSON_GetObjectItem(m, "t")->valuestring : "";
  ESP_LOGV(TAG, "Message type: %s", t);
  
  if (!strcmp(t, "welcome")) { 
    cJSON* ok = cJSON_GetObjectItem(m, "data_ok"); 
    if (ok && cJSON_IsFalse(ok)) {
      ESP_LOGW(TAG, "Data mismatch with server!");
      ui::toast("Dữ liệu game lệch server!");
    } else {
      ESP_LOGI(TAG, "Welcome message received, data_ok=true");
    }
  }
  else if (!strcmp(t, "match_found")) { 
    g_battle_id = cJSON_GetObjectItem(m, "battle")->valueint; 
    g_side = cJSON_GetObjectItem(m, "side")->valueint;
    ESP_LOGI(TAG, "Match found: battle=%d, side=%d", g_battle_id, g_side);
    ui::battle_begin(g_battle_id, g_side, cJSON_GetObjectItem(m, "info"), cJSON_GetObjectItem(m, "oppName")->valuestring); 
  }
  else if (!strcmp(t, "turn_request")) { 
    int pp[4] = {0, 0, 0, 0};
    cJSON* a = cJSON_GetObjectItem(m, "pp"); 
    for (int i = 0; i < 4 && i < cJSON_GetArraySize(a); i++) {
      pp[i] = cJSON_GetArrayItem(a, i)->valueint;
    }
    ESP_LOGI(TAG, "Turn request: pp=[%d,%d,%d,%d]", pp[0], pp[1], pp[2], pp[3]);
    ui::battle_ask(pp); 
  }
  else if (!strcmp(t, "turn_result")) {
    ESP_LOGV(TAG, "Turn result received");
    ui::battle_events(cJSON_GetObjectItem(m, "events"));
  }
  else if (!strcmp(t, "battle_end")) { 
    cJSON* r = cJSON_GetObjectItem(m, "reward"); 
    bool won = cJSON_IsTrue(cJSON_GetObjectItem(r, "won"));
    int xp = cJSON_GetObjectItem(r, "xp")->valueint, c = cJSON_GetObjectItem(r, "coins")->valueint;
    ESP_LOGI(TAG, "Battle end: won=%d, xp=%d, coins=%d", won, xp, c);
    { 
      Lock l; 
      TickResult tr; 
      apply_battle_result(active_pet(), xp, c, won, &tr); 
      g_dirty = true; 
      save(true); 
    } 
    ui::battle_end(won, xp, c); 
  }
  else if (!strcmp(t, "error")) { 
    cJSON* c = cJSON_GetObjectItem(m, "code");
    const char* msg = c && !strcmp(c->valuestring, "data_mismatch") ? "Dữ liệu lệch: cập nhật firmware" : "Lỗi server";
    ESP_LOGE(TAG, "Server error: %s (code: %s)", msg, c ? c->valuestring : "unknown");
    ui::toast(msg); 
  }
  cJSON_Delete(m);
}

static void on_connect() { 
  ESP_LOGI(TAG, "WebSocket connected, sending hello...");
  char j[400]; 
  send_pet_json(j, sizeof j); 
  net::send_hello(j[0] ? j : nullptr);
}

// ---------- AP mode UI display ----------
static void show_ap_mode_ui() {
  ESP_LOGI(TAG, "Displaying AP mode UI on LCD");
  ui::show_ap_mode();
  ESP_LOGI(TAG, "AP mode UI displayed on LCD");
}

// ---------- task game: 1 giây/lần ----------
static void game_task(void*) {
  ESP_LOGI(TAG, "Game task started");
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(1000));
    int64_t now = time(nullptr); 
    TickResult r;
    PetSave snap;
    {
      Lock l;
      if (net::time_valid()) {                                       // chưa có giờ thật => KHÔNG tính (tránh decay sai)
        // Tick tất cả các con
        for (int i = 0; i < kMaxPets; i++) {
          if (g_save.pets[i].phase != PH_NONE) {
            TickResult tr = tick(g_save.pets[i], now);
            if (tr.minutes) g_dirty = true;
            // Nếu con đang hoạt động có sự kiện, lưu lại
            if (i == g_active_pet) r = tr;
          }
        }
        if (g_dirty) save();
      } else {
        ESP_LOGV(TAG, "Time not valid yet, skipping tick");
      }
      if (g_active_pet >= 0 && g_active_pet < kMaxPets) {
        snap = g_save.pets[g_active_pet];
      } else {
        snap = g_save.pets[0];
      }
    }                                                                // nhả g_mx TRƯỚC khi đụng UI
    if (r.hatched) { 
      ESP_LOGI(TAG, "Egg hatched!");
      ui::toast("Trứng nở rồi!"); 
      audio::play(audio::Sfx::Happy); 
    }
    if (r.evolved) { 
      ESP_LOGI(TAG, "Pet evolved!");
      ui::toast("Tiến hóa!!!"); 
      audio::play(audio::Sfx::Evolve); 
    } else if (r.leveled) { 
      ESP_LOGI(TAG, "Pet leveled up!");
      ui::toast("Lên cấp!"); 
      audio::play(audio::Sfx::LevelUp); 
    }
    if (r.got_sick) { 
      ESP_LOGI(TAG, "Pet got sick!");
      ui::toast("Thú bị ốm!");
    }
    
    // Log network status periodically
    static int counter = 0;
    if (++counter >= 10) {
      counter = 0;
      ESP_LOGI(TAG, "Status: WiFi=%d, WS=%d, Pet=phase%d lvl%d", 
               net::wifi_up(), net::ws_up(), snap.phase, snap.lvl);
    }
    
    ui::refresh(now, net::wifi_up(), net::ws_up(), snap);
  }
}

extern "C" void app_main(void) {
  ESP_LOGI(TAG, "========================================");
  ESP_LOGI(TAG, "LINH THU - Starting...");
  ESP_LOGI(TAG, "========================================");
  
  // 1. Khởi tạo NVS
  ESP_LOGI(TAG, "Initializing NVS flash...");
  esp_err_t e = nvs_flash_init(); 
  if (e == ESP_ERR_NVS_NO_FREE_PAGES || e == ESP_ERR_NVS_NEW_VERSION_FOUND) { 
    ESP_LOGW(TAG, "NVS needs erase, erasing...");
    nvs_flash_erase(); 
    nvs_flash_init(); 
  } else if (e != ESP_OK) {
    ESP_LOGE(TAG, "nvs_flash_init failed: %d (%s)", e, esp_err_to_name(e));
    return;
  }
  ESP_LOGI(TAG, "NVS flash initialized");
  
  // 2. Load cấu hình
  ESP_LOGI(TAG, "Loading configuration from NVS...");
  AppConfig cfg;
  bool has_config = config::load(&cfg);
  
  if (has_config) {
    ESP_LOGI(TAG, "Configuration loaded: ssid='%s', server='%s', configured=%d", 
             cfg.wifi_ssid, cfg.server_url, cfg.configured);
  } else {
    ESP_LOGW(TAG, "No configuration found in NVS");
  }
  
  // 3. Nếu chưa cấu hình, khởi động AP mode
  if (!has_config || !cfg.configured) {
    ESP_LOGI(TAG, "No valid configuration, starting AP mode");
    
    // Khởi tạo LCD trước
    ESP_LOGI(TAG, "Initializing LCD for AP mode...");
    if (!hal::init_display_and_touch()) { 
      ESP_LOGE(TAG, "LCD init failed in AP mode!"); 
      return; 
    }
    ESP_LOGI(TAG, "LCD initialized successfully");
    
    audio::init();
    ESP_LOGI(TAG, "Audio initialized");
    
    // Hiển thị UI AP mode
    show_ap_mode_ui();
    
    // Khởi động AP mode
    ESP_LOGI(TAG, "Starting WiFi AP (SSID: LinhThu_Config, Pass: linhthu123)...");
    if (!start_ap_mode("LinhThu_Config", "linhthu123")) {
      ESP_LOGE(TAG, "Failed to start AP mode!");
      return;
    }
    ESP_LOGI(TAG, "AP mode started successfully");
    ESP_LOGI(TAG, "========================================");
    ESP_LOGI(TAG, "AP MODE ACTIVE - Open http://192.168.4.1");
    ESP_LOGI(TAG, "========================================");
    
    // Đợi mãi mãi (cho đến khi user cấu hình và reboot)
    while (1) {
      vTaskDelay(pdMS_TO_TICKS(1000));
    }
    return; // Never reached
  }
  
  // 4. Có cấu hình, chạy chế độ bình thường
  ESP_LOGI(TAG, "Configuration found, starting normal mode");
  ESP_LOGI(TAG, "WiFi SSID: '%s', Server: '%s'", cfg.wifi_ssid, cfg.server_url);
  
  g_mx = xSemaphoreCreateMutex(); 
  if (g_mx == nullptr) {
    ESP_LOGE(TAG, "Failed to create mutex!");
    return;
  }
  
  load();
  
  // Khởi tạo hardware
  ESP_LOGI(TAG, "Initializing hardware...");
  if (!hal::init_display_and_touch()) { 
    ESP_LOGE(TAG, "LCD init failed!"); 
    return; 
  }
  ESP_LOGI(TAG, "Hardware initialized");
  
  audio::init();
  
  // Chuyển g_view trỏ đến con đang hoạt động
  if (g_active_pet >= 0 && g_active_pet < kMaxPets) {
    g_view = g_save.pets[g_active_pet];
  }
  ui::init(kActions, &g_save);
  ESP_LOGI(TAG, "UI initialized");
  
  // Sử dụng config từ NVS thay cho CONFIG_*
  ESP_LOGI(TAG, "Starting network with config from NVS...");
  net::start(cfg.wifi_ssid, cfg.wifi_pass, cfg.server_url, on_msg, on_connect);
  
  xTaskCreate(game_task, "game", 6144, nullptr, 5, nullptr);
  ESP_LOGI(TAG, "Game task created");
  
  ESP_LOGI(TAG, "========================================");
  ESP_LOGI(TAG, "NORMAL MODE ACTIVE");
  ESP_LOGI(TAG, "WiFi: %s", cfg.wifi_ssid);
  ESP_LOGI(TAG, "Server: %s", cfg.server_url);
  ESP_LOGI(TAG, "========================================");
}
