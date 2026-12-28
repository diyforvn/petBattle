#include "p2p.h"
#include "net.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <cJSON.h>
#include <esp_log.h>
#include <esp_random.h>
#include <esp_timer.h>
#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#include <lwip/inet.h>
#include <lwip/sockets.h>

static const char* TAG = "lt_p2p";
static constexpr uint16_t kPort = 42110;
static constexpr int64_t kSeekTimeoutMs = 35000;
static constexpr int64_t kPeerTimeoutMs = 12000;

namespace lt::p2p {
namespace {

Callbacks g_cb = {};
SemaphoreHandle_t g_mx = nullptr;
int g_sock = -1;

volatile State g_st = State::Idle;
bool g_is_host = false;
int g_bid = 0;
int g_side = 0;
uint32_t g_seed = 0;
char g_peer_id[32] = "";
char g_peer_name[24] = "";
struct sockaddr_in g_peer_addr = {};
int64_t g_seek_start_ms = 0;
int64_t g_st_since_ms = 0;
int64_t g_last_tx_ms = 0;
int64_t g_last_rx_ms = 0;
int64_t g_last_ping_ms = 0;
int g_last_turn_sent = -1;

BattlePetData g_my_pet = {};
BattlePetData g_peer_pet = {};
BattleEngine g_engine;

bool g_my_rematch = false;
bool g_peer_rematch = false;
bool g_guest_move_sent = false;
int g_guest_move_slot = kSlotPending;
int g_guest_move_turn = -1;
int g_guest_sp[2] = {20, 20};

char g_last_start_pkt[1024] = "";
char g_last_res_pkt[1400] = "";
char g_last_end_pkt[256] = "";
char g_last_req_pkt[220] = "";
int g_last_req_turn = -1;
bool g_got_start_ack = false;
bool g_got_res_ack = false;
int g_guest_last_res_turn = 0;

static int64_t now_ms() { return esp_timer_get_time() / 1000; }

static void set_state_locked(State s, const char* msg) {
  g_st = s;
  g_st_since_ms = now_ms();
  // Tắt tiết kiệm điện WiFi khi đang dò/đấu để UDP mượt, không trễ
  esp_wifi_set_ps((s == State::Idle) ? WIFI_PS_MIN_MODEM : WIFI_PS_NONE);
  if (g_cb.on_state) {
    // Lưu ý: caller nên đảm bảo callback không gọi ngược lại vào g_mx
    g_cb.on_state(s, msg);
  }
}

static void send_raw(const struct sockaddr_in& to, const char* data, int len) {
  if (g_sock < 0 || !data || len <= 0) return;
  sendto(g_sock, data, len, 0, (const struct sockaddr*)&to, sizeof(to));
}

static void send_broadcast(const char* data) {
  struct sockaddr_in bcast = {};
  bcast.sin_family = AF_INET;
  bcast.sin_port = htons(kPort);
  bcast.sin_addr.s_addr = htonl(INADDR_BROADCAST);
  send_raw(bcast, data, (int)strlen(data));
}

static void send_peer(const char* data) {
  if (g_peer_addr.sin_addr.s_addr == 0) return;
  send_raw(g_peer_addr, data, (int)strlen(data));
}

static void send_seek_bcast() {
  char pj[420];
  if (!BattleEngine::to_json(g_my_pet, pj, sizeof pj)) return;
  char pkt[560];
  snprintf(pkt, sizeof pkt, "{\"p\":\"lt\",\"t\":\"seek\",\"id\":\"%s\",\"pet\":%s}", net::device_id(), pj);
  send_broadcast(pkt);
}

static void send_offer() {
  char pj[420];
  if (!BattleEngine::to_json(g_my_pet, pj, sizeof pj)) return;
  char pkt[600];
  snprintf(pkt, sizeof pkt, "{\"p\":\"lt\",\"t\":\"offer\",\"id\":\"%s\",\"bid\":%d,\"seed\":%u,\"pet\":%s}",
           net::device_id(), g_bid, (unsigned)g_seed, pj);
  send_peer(pkt);
}

static void send_accept() {
  char pj[420];
  if (!BattleEngine::to_json(g_my_pet, pj, sizeof pj)) return;
  char pkt[580];
  snprintf(pkt, sizeof pkt, "{\"p\":\"lt\",\"t\":\"accept\",\"id\":\"%s\",\"bid\":%d,\"pet\":%s}",
           net::device_id(), g_bid, pj);
  send_peer(pkt);
}

static void host_begin_battle() {
  g_engine.init(g_my_pet, g_peer_pet, g_seed);
  g_is_host = true;
  g_side = 0;
  g_my_rematch = g_peer_rematch = false;
  g_got_start_ack = false;
  g_got_res_ack = true;
  g_last_turn_sent = -1;
  g_last_req_turn = -1;
  g_last_res_pkt[0] = 0;
  g_last_end_pkt[0] = 0;

  char info[384];
  g_engine.info_json(info, sizeof info);
  snprintf(g_last_start_pkt, sizeof g_last_start_pkt,
           "{\"p\":\"lt\",\"t\":\"start\",\"id\":\"%s\",\"bid\":%d,\"seed\":%u,\"opp\":\"%s\",\"info\":%s}",
           net::device_id(), g_bid, (unsigned)g_seed, g_my_pet.name, info);
  send_peer(g_last_start_pkt);

  strncpy(g_peer_name, g_peer_pet.name, sizeof(g_peer_name) - 1);
  g_last_rx_ms = now_ms();
  g_last_tx_ms = now_ms();
  set_state_locked(State::InBattle, "Đã ghép đấu!");

  if (g_cb.on_match_found) {
    g_cb.on_match_found(g_bid, 0, info, g_peer_name);
  }
  // Host chuẩn bị turn_req đầu tiên cho cả 2
  int pp0[4], pp1[4];
  g_engine.get_pp(0, pp0);
  g_engine.get_pp(1, pp1);
  g_last_req_turn = 1;
  snprintf(g_last_req_pkt, sizeof g_last_req_pkt,
           "{\"p\":\"lt\",\"t\":\"req\",\"bid\":%d,\"turn\":1,\"pp\":[%d,%d,%d,%d],\"hp\":[%d,%d],\"sp\":[%d,%d]}",
           g_bid, pp1[0], pp1[1], pp1[2], pp1[3], g_engine.get_hp(0), g_engine.get_hp(1), g_engine.get_sp(0), g_engine.get_sp(1));
  send_peer(g_last_req_pkt);
  if (g_cb.on_turn_request) g_cb.on_turn_request(pp0, g_engine.get_sp(0), g_engine.get_sp(1));
}

static void host_resolve_if_ready() {
  if (!g_is_host || g_st != State::InBattle || !g_engine.ready()) return;
  char ev[1200];
  size_t n = g_engine.resolve_turn_json(ev, sizeof ev);
  if (n == 0) return;

  int t = g_engine.turn();
  g_last_turn_sent = t;
  g_got_res_ack = false;
  snprintf(g_last_res_pkt, sizeof g_last_res_pkt,
           "{\"p\":\"lt\",\"t\":\"res\",\"bid\":%d,\"turn\":%d,\"events\":%s}", g_bid, t, ev);
  send_peer(g_last_res_pkt);
  if (g_cb.on_turn_result) g_cb.on_turn_result(ev);

  if (g_engine.over()) {
    int w = g_engine.winner();
    int xp0 = (int)(bal::kSessionsBase * (w == 0 ? 1.5 : 0.6)) * (g_my_pet.lvl > 0 ? g_my_pet.lvl : 1);
    int xp1 = (int)(bal::kSessionsBase * (w == 1 ? 1.5 : 0.6)) * (g_peer_pet.lvl > 0 ? g_peer_pet.lvl : 1);
    if (xp0 > (int)session_xp(g_my_pet.lvl) * 2) xp0 = (int)session_xp(g_my_pet.lvl) * 2;
    if (xp1 > (int)session_xp(g_peer_pet.lvl) * 2) xp1 = (int)session_xp(g_peer_pet.lvl) * 2;
    int c0 = (w == 0) ? (20 + g_peer_pet.lvl * 2) : 5;
    int c1 = (w == 1) ? (20 + g_my_pet.lvl * 2) : 5;
    snprintf(g_last_end_pkt, sizeof g_last_end_pkt,
             "{\"p\":\"lt\",\"t\":\"end\",\"bid\":%d,\"winner\":%d,\"xp\":[%d,%d],\"coins\":[%d,%d]}",
             g_bid, w, xp0, xp1, c0, c1);
    send_peer(g_last_end_pkt);
    g_my_rematch = g_peer_rematch = false;
    set_state_locked(State::PostBattle, w == 0 ? "Bạn thắng!" : "Bạn thua!");
    if (g_cb.on_battle_end) g_cb.on_battle_end(w == 0, xp0, c0, true);
  } else {
    int pp0[4], pp1[4];
    g_engine.get_pp(0, pp0);
    g_engine.get_pp(1, pp1);
    g_last_req_turn = t + 1;
    snprintf(g_last_req_pkt, sizeof g_last_req_pkt,
             "{\"p\":\"lt\",\"t\":\"req\",\"bid\":%d,\"turn\":%d,\"pp\":[%d,%d,%d,%d],\"hp\":[%d,%d],\"sp\":[%d,%d]}",
             g_bid, t + 1, pp1[0], pp1[1], pp1[2], pp1[3], g_engine.get_hp(0), g_engine.get_hp(1), g_engine.get_sp(0), g_engine.get_sp(1));
    send_peer(g_last_req_pkt);
    if (g_cb.on_turn_request) g_cb.on_turn_request(pp0, g_engine.get_sp(0), g_engine.get_sp(1));
  }
}

static void handle_packet(const char* raw, const struct sockaddr_in& from) {
  cJSON* m = cJSON_Parse(raw);
  if (!m) return;
  const char* p = cJSON_GetStringValue(cJSON_GetObjectItem(m, "p"));
  const char* t = cJSON_GetStringValue(cJSON_GetObjectItem(m, "t"));
  const char* id = cJSON_GetStringValue(cJSON_GetObjectItem(m, "id"));
  if (!p || strcmp(p, "lt") != 0 || !t) { cJSON_Delete(m); return; }
  if (id && strcmp(id, net::device_id()) == 0) { cJSON_Delete(m); return; }  // bỏ qua gói broadcast của chính mình

  if (!strcmp(t, "seek")) {
    if (g_st != State::Seeking || !id) {
      // Nếu đang Handshake với chính peer này và chưa nhận offer/accept, cho phép gửi lại
      if (g_st == State::Handshake && g_is_host && id && strcmp(g_peer_id, id) == 0) {
        send_offer();
      }
      cJSON_Delete(m);
      return;
    }
    cJSON* pet_j = cJSON_GetObjectItem(m, "pet");
    char* pet_str = pet_j ? cJSON_PrintUnformatted(pet_j) : nullptr;
    BattlePetData pp;
    bool ok = pet_str && BattleEngine::from_json(pet_str, pp);
    if (pet_str) cJSON_free(pet_str);
    if (!ok) { cJSON_Delete(m); return; }

    g_peer_addr = from;
    g_peer_addr.sin_port = htons(kPort);
    strncpy(g_peer_id, id, sizeof(g_peer_id) - 1);
    g_peer_pet = pp;
    strncpy(g_peer_name, pp.name, sizeof(g_peer_name) - 1);
    g_last_rx_ms = now_ms();

    // Phân vai host/guest tất định theo device_id để tránh xung đột khi cả 2 cùng thấy nhau
    if (strcmp(net::device_id(), id) > 0) {
      g_is_host = true;
      g_bid = (int)(esp_random() & 0x7FFF) + 1;
      g_seed = esp_random();
      set_state_locked(State::Handshake, "Đã thấy đối thủ!");
      send_offer();
    } else {
      g_is_host = false;
      set_state_locked(State::Handshake, "Đang ghép đấu...");
    }
  }
  else if (!strcmp(t, "offer")) {
    if ((g_st != State::Seeking && g_st != State::Handshake) || !id) { cJSON_Delete(m); return; }
    cJSON* pet_j = cJSON_GetObjectItem(m, "pet");
    char* pet_str = pet_j ? cJSON_PrintUnformatted(pet_j) : nullptr;
    BattlePetData pp;
    bool ok = pet_str && BattleEngine::from_json(pet_str, pp);
    if (pet_str) cJSON_free(pet_str);
    if (!ok) { cJSON_Delete(m); return; }

    g_is_host = false;
    g_side = 1;
    g_peer_addr = from;
    g_peer_addr.sin_port = htons(kPort);
    strncpy(g_peer_id, id, sizeof(g_peer_id) - 1);
    g_peer_pet = pp;
    strncpy(g_peer_name, pp.name, sizeof(g_peer_name) - 1);
    g_bid = cJSON_GetObjectItem(m, "bid") ? cJSON_GetObjectItem(m, "bid")->valueint : 1;
    g_seed = cJSON_GetObjectItem(m, "seed") ? (uint32_t)cJSON_GetObjectItem(m, "seed")->valuedouble : 1;
    g_last_rx_ms = now_ms();
    set_state_locked(State::Handshake, "Đã thấy đối thủ!");
    send_accept();
  }
  else if (!strcmp(t, "accept")) {
    if (g_st != State::Handshake || !g_is_host) { cJSON_Delete(m); return; }
    int bid = cJSON_GetObjectItem(m, "bid") ? cJSON_GetObjectItem(m, "bid")->valueint : 0;
    if (bid != g_bid) { cJSON_Delete(m); return; }
    cJSON* pet_j = cJSON_GetObjectItem(m, "pet");
    char* pet_str = pet_j ? cJSON_PrintUnformatted(pet_j) : nullptr;
    if (pet_str) { BattleEngine::from_json(pet_str, g_peer_pet); cJSON_free(pet_str); }
    host_begin_battle();
  }
  else if (!strcmp(t, "start")) {
    if (g_is_host) { cJSON_Delete(m); return; }
    int bid = cJSON_GetObjectItem(m, "bid") ? cJSON_GetObjectItem(m, "bid")->valueint : 0;
    if (g_st == State::InBattle && bid == g_bid) {
      // Gói trùng -> chỉ ACK lại
      char ack[96]; snprintf(ack, sizeof ack, "{\"p\":\"lt\",\"t\":\"ack\",\"bid\":%d,\"k\":\"start\"}", bid);
      send_peer(ack);
      cJSON_Delete(m); return;
    }
    if (g_st != State::Handshake && g_st != State::PostBattle) { cJSON_Delete(m); return; }
    g_bid = bid;
    g_side = 1;
    g_peer_addr = from;
    g_peer_addr.sin_port = htons(kPort);
    g_guest_last_res_turn = 0;
    g_guest_move_sent = false;
    g_guest_move_slot = kSlotPending;
    g_guest_sp[0] = init_sp_for_species(g_peer_pet.species);
    g_guest_sp[1] = init_sp_for_species(g_my_pet.species);
    g_my_rematch = g_peer_rematch = false;
    g_last_rx_ms = now_ms();
    const char* opp = cJSON_GetStringValue(cJSON_GetObjectItem(m, "opp"));
    if (opp) strncpy(g_peer_name, opp, sizeof(g_peer_name) - 1);
    cJSON* info = cJSON_GetObjectItem(m, "info");
    char* info_str = info ? cJSON_PrintUnformatted(info) : nullptr;
    char ack[96]; snprintf(ack, sizeof ack, "{\"p\":\"lt\",\"t\":\"ack\",\"bid\":%d,\"k\":\"start\"}", bid);
    send_peer(ack);
    set_state_locked(State::InBattle, "Đã ghép đấu!");
    if (g_cb.on_match_found && info_str) g_cb.on_match_found(g_bid, 1, info_str, g_peer_name);
    if (info_str) cJSON_free(info_str);
  }
  else if (!strcmp(t, "ack")) {
    g_last_rx_ms = now_ms();
    int bid = cJSON_GetObjectItem(m, "bid") ? cJSON_GetObjectItem(m, "bid")->valueint : 0;
    if (bid == g_bid) {
      const char* k = cJSON_GetStringValue(cJSON_GetObjectItem(m, "k"));
      if (k && !strcmp(k, "start")) g_got_start_ack = true;
      if (k && !strcmp(k, "res")) g_got_res_ack = true;
    }
  }
  else if (!strcmp(t, "req")) {
    if (g_is_host || g_st != State::InBattle) { cJSON_Delete(m); return; }
    int bid = cJSON_GetObjectItem(m, "bid") ? cJSON_GetObjectItem(m, "bid")->valueint : 0;
    int turn = cJSON_GetObjectItem(m, "turn") ? cJSON_GetObjectItem(m, "turn")->valueint : 0;
    if (bid != g_bid || turn <= g_guest_last_res_turn) { cJSON_Delete(m); return; }
    g_last_rx_ms = now_ms();
    if (turn != g_guest_move_turn) {
      g_guest_move_turn = turn;
      g_guest_move_sent = false;
      g_guest_move_slot = kSlotPending;
      int pp[4] = {0, 0, 0, 0};
      cJSON* a = cJSON_GetObjectItem(m, "pp");
      for (int i = 0; i < 4 && a && i < cJSON_GetArraySize(a); i++) pp[i] = cJSON_GetArrayItem(a, i)->valueint;
      cJSON* spj = cJSON_GetObjectItem(m, "sp");
      if (spj && cJSON_GetArraySize(spj) >= 2) {
        g_guest_sp[0] = cJSON_GetArrayItem(spj, 0)->valueint;
        g_guest_sp[1] = cJSON_GetArrayItem(spj, 1)->valueint;
      }
      if (g_cb.on_turn_request) g_cb.on_turn_request(pp, g_guest_sp[1], g_guest_sp[0]);
    }
  }
  else if (!strcmp(t, "move")) {
    if (!g_is_host || g_st != State::InBattle) { cJSON_Delete(m); return; }
    int bid = cJSON_GetObjectItem(m, "bid") ? cJSON_GetObjectItem(m, "bid")->valueint : 0;
    int turn = cJSON_GetObjectItem(m, "turn") ? cJSON_GetObjectItem(m, "turn")->valueint : 0;
    int slot = cJSON_GetObjectItem(m, "slot") ? cJSON_GetObjectItem(m, "slot")->valueint : -1;
    if (bid != g_bid) { cJSON_Delete(m); return; }
    g_last_rx_ms = now_ms();
    if (turn == g_engine.turn() + 1) {
      g_engine.submit(1, slot);
      host_resolve_if_ready();
    } else if (turn == g_last_turn_sent && g_last_res_pkt[0]) {
      send_peer(g_last_res_pkt);  // Gửi lại kết quả nếu guest chưa nhận được
    }
  }
  else if (!strcmp(t, "res")) {
    if (g_is_host || g_st != State::InBattle) { cJSON_Delete(m); return; }
    int bid = cJSON_GetObjectItem(m, "bid") ? cJSON_GetObjectItem(m, "bid")->valueint : 0;
    int turn = cJSON_GetObjectItem(m, "turn") ? cJSON_GetObjectItem(m, "turn")->valueint : 0;
    if (bid != g_bid) { cJSON_Delete(m); return; }
    g_last_rx_ms = now_ms();
    char ack[96]; snprintf(ack, sizeof ack, "{\"p\":\"lt\",\"t\":\"ack\",\"bid\":%d,\"k\":\"res\",\"turn\":%d}", bid, turn);
    send_peer(ack);
    if (turn <= g_guest_last_res_turn) { cJSON_Delete(m); return; }
    g_guest_last_res_turn = turn;
    g_guest_move_sent = false;
    cJSON* ev = cJSON_GetObjectItem(m, "events");
    char* ev_str = ev ? cJSON_PrintUnformatted(ev) : nullptr;
    if (g_cb.on_turn_result && ev_str) g_cb.on_turn_result(ev_str);
    if (ev_str) cJSON_free(ev_str);
  }
  else if (!strcmp(t, "end")) {
    if (g_is_host || g_st != State::InBattle) { cJSON_Delete(m); return; }
    int bid = cJSON_GetObjectItem(m, "bid") ? cJSON_GetObjectItem(m, "bid")->valueint : 0;
    if (bid != g_bid) { cJSON_Delete(m); return; }
    g_last_rx_ms = now_ms();
    int w = cJSON_GetObjectItem(m, "winner") ? cJSON_GetObjectItem(m, "winner")->valueint : 0;
    cJSON* xpa = cJSON_GetObjectItem(m, "xp");
    cJSON* ca = cJSON_GetObjectItem(m, "coins");
    int xp = (xpa && cJSON_GetArraySize(xpa) >= 2) ? cJSON_GetArrayItem(xpa, 1)->valueint : 0;
    int coins = (ca && cJSON_GetArraySize(ca) >= 2) ? cJSON_GetArrayItem(ca, 1)->valueint : 0;
    g_my_rematch = g_peer_rematch = false;
    set_state_locked(State::PostBattle, w == 1 ? "Bạn thắng!" : "Bạn thua!");
    if (g_cb.on_battle_end) g_cb.on_battle_end(w == 1, xp, coins, true);
  }
  else if (!strcmp(t, "rematch")) {
    if (g_st != State::PostBattle) { cJSON_Delete(m); return; }
    int bid = cJSON_GetObjectItem(m, "bid") ? cJSON_GetObjectItem(m, "bid")->valueint : 0;
    if (bid != g_bid) { cJSON_Delete(m); return; }
    g_last_rx_ms = now_ms();
    cJSON* pet_j = cJSON_GetObjectItem(m, "pet");
    char* pet_str = pet_j ? cJSON_PrintUnformatted(pet_j) : nullptr;
    if (pet_str) { BattleEngine::from_json(pet_str, g_peer_pet); cJSON_free(pet_str); }
    g_peer_rematch = true;
    if (g_is_host && g_my_rematch) {
      g_bid++;
      g_seed = esp_random();
      host_begin_battle();
    } else if (g_cb.on_peer_status) {
      g_cb.on_peer_status("Đối thủ muốn đấu lại!");
    }
  }
  else if (!strcmp(t, "ping")) {
    g_last_rx_ms = now_ms();
  }
  else if (!strcmp(t, "bye")) {
    if (g_st != State::Idle) {
      set_state_locked(State::Idle, "Đối thủ đã rời trận");
      if (g_cb.on_peer_status) g_cb.on_peer_status("Đối thủ đã rời trận");
    }
  }

  cJSON_Delete(m);
}

static void p2p_task(void*) {
  // Tạo socket UDP
  g_sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (g_sock < 0) {
    ESP_LOGE(TAG, "socket() failed: %d", errno);
    vTaskDelete(nullptr);
    return;
  }
  int yes = 1;
  setsockopt(g_sock, SOL_SOCKET, SO_BROADCAST, &yes, sizeof(yes));
  setsockopt(g_sock, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));

  struct sockaddr_in addr = {};
  addr.sin_family = AF_INET;
  addr.sin_port = htons(kPort);
  addr.sin_addr.s_addr = htonl(INADDR_ANY);
  if (bind(g_sock, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
    ESP_LOGE(TAG, "bind() failed: %d", errno);
    close(g_sock); g_sock = -1;
    vTaskDelete(nullptr);
    return;
  }
  struct timeval tv = {.tv_sec = 0, .tv_usec = 80000};
  setsockopt(g_sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

  ESP_LOGI(TAG, "P2P UDP listening on port %d", kPort);
  char rx[1600];
  for (;;) {
    struct sockaddr_in from = {};
    socklen_t flen = sizeof(from);
    int n = recvfrom(g_sock, rx, sizeof(rx) - 1, 0, (struct sockaddr*)&from, &flen);
    if (n > 0) {
      rx[n] = 0;
      handle_packet(rx, from);
    }

    int64_t t = now_ms();
    if (g_st == State::Seeking) {
      if (t - g_seek_start_ms > kSeekTimeoutMs) {
        set_state_locked(State::Idle, "Không tìm thấy đối thủ LAN");
      } else if (t - g_last_tx_ms >= 400) {
        g_last_tx_ms = t;
        send_seek_bcast();
      }
    } else if (g_st == State::Handshake) {
      if (t - g_st_since_ms > 5000) {
        if (t - g_seek_start_ms < kSeekTimeoutMs) {
          g_is_host = false;
          g_peer_id[0] = 0;
          g_last_tx_ms = 0;
          set_state_locked(State::Seeking, "Đang tiếp tục quét đối thủ...");
        } else {
          set_state_locked(State::Idle, "Ghép đấu hết thời gian");
        }
      } else if (t - g_last_tx_ms >= 350) {
        g_last_tx_ms = t;
        if (g_is_host) send_offer(); else send_accept();
      }
    } else if (g_st == State::InBattle) {
      if (t - g_last_rx_ms > kPeerTimeoutMs) {
        set_state_locked(State::Idle, "Mất kết nối đối thủ");
      } else {
        if (t - g_last_ping_ms >= 2000) {
          g_last_ping_ms = t;
          char ping[64]; snprintf(ping, sizeof ping, "{\"p\":\"lt\",\"t\":\"ping\",\"id\":\"%s\"}", net::device_id());
          send_peer(ping);
        }
        if (g_is_host && t - g_last_tx_ms >= 450) {
          g_last_tx_ms = t;
          if (!g_got_start_ack && g_last_start_pkt[0]) send_peer(g_last_start_pkt);
          if (!g_got_res_ack && g_last_res_pkt[0]) send_peer(g_last_res_pkt);
          if (g_last_req_pkt[0] && g_last_req_turn == g_engine.turn() + 1) send_peer(g_last_req_pkt);
        } else if (!g_is_host && g_guest_move_sent && t - g_last_tx_ms >= 400) {
          g_last_tx_ms = t;
          char mv[128];
          snprintf(mv, sizeof mv, "{\"p\":\"lt\",\"t\":\"move\",\"bid\":%d,\"turn\":%d,\"slot\":%d}",
                   g_bid, g_guest_move_turn, g_guest_move_slot);
          send_peer(mv);
        }
      }
    } else if (g_st == State::PostBattle) {
      if (t - g_last_rx_ms > kPeerTimeoutMs * 3) {
        set_state_locked(State::Idle, nullptr);
      } else if (t - g_last_ping_ms >= 2000) {
        g_last_ping_ms = t;
        char ping[64]; snprintf(ping, sizeof ping, "{\"p\":\"lt\",\"t\":\"ping\",\"id\":\"%s\"}", net::device_id());
        send_peer(ping);
      }
      if (g_my_rematch && t - g_last_tx_ms >= 600) {
        g_last_tx_ms = t;
        char pj[420];
        if (BattleEngine::to_json(g_my_pet, pj, sizeof pj)) {
          char pkt[580];
          snprintf(pkt, sizeof pkt, "{\"p\":\"lt\",\"t\":\"rematch\",\"id\":\"%s\",\"bid\":%d,\"pet\":%s}",
                   net::device_id(), g_bid, pj);
          send_peer(pkt);
        }
      }
    }
  }
}

}  // namespace

void start(const Callbacks& cb) {
  g_cb = cb;
  if (!g_mx) g_mx = xSemaphoreCreateMutex();
  xTaskCreate(p2p_task, "p2p", 6144, nullptr, 5, nullptr);
}

State state() { return g_st; }
bool active() { return g_st != State::Idle; }
bool in_battle() { return g_st == State::InBattle; }
int current_battle_id() { return g_bid; }
int my_side() { return g_side; }

void start_seek(const BattlePetData& my_pet) {
  if (!net::wifi_up()) {
    if (g_cb.on_state) g_cb.on_state(State::Idle, "Chưa kết nối WiFi local!");
    return;
  }
  g_my_pet = my_pet;
  g_peer_addr = {};
  g_peer_id[0] = 0;
  g_my_rematch = g_peer_rematch = false;
  g_seek_start_ms = now_ms();
  g_last_tx_ms = 0;
  set_state_locked(State::Seeking, "Đang tự quét đối thủ LAN...");
  send_seek_bcast();
}

void stop_search() {
  if (g_st == State::Seeking || g_st == State::Handshake) {
    set_state_locked(State::Idle, "Đã hủy dò đối thủ");
  }
}

void toggle_seek(const BattlePetData& my_pet) {
  if (g_st == State::Seeking || g_st == State::Handshake) stop_search();
  else if (g_st == State::Idle) start_seek(my_pet);
}

void cancel() {
  if (g_st == State::Seeking || g_st == State::Handshake) stop_search();
  else if (g_st == State::InBattle || g_st == State::PostBattle) leave_session();
}

void send_action(int slot) {
  if (g_st != State::InBattle) return;
  if (g_is_host) {
    g_engine.submit(0, slot);
    host_resolve_if_ready();
  } else {
    g_guest_move_slot = slot;
    g_guest_move_sent = true;
    g_last_tx_ms = now_ms();
    char mv[128];
    snprintf(mv, sizeof mv, "{\"p\":\"lt\",\"t\":\"move\",\"bid\":%d,\"turn\":%d,\"slot\":%d}",
             g_bid, g_guest_move_turn, slot);
    send_peer(mv);
  }
}

int get_my_sp() {
  if (g_st != State::InBattle) return 0;
  return g_is_host ? g_engine.get_sp(0) : g_guest_sp[1];
}

int ai_state() {
  if (g_st != State::InBattle) return 0;
  if (g_is_host) return g_engine.ai_state(0);
  return 0;
}

int auto_pick(const int8_t q_table[12][4]) {
  if (g_st != State::InBattle) return kSlotBasic;
  if (g_is_host) return g_engine.auto_pick(0, q_table);
  // Guest không giữ full BattleEngine -> chọn thông minh theo SP & Q-table
  int sp = g_guest_sp[1];
  int best = kSlotBasic;
  double best_s = 18.0 + (sp < 45 ? 16.0 : 0.0) + (q_table ? q_table[0][0] * 0.5 : 0.0);
  for (int i = 0; i < g_my_pet.nskills; i++) {
    const SkillDef* sk = skill_def(g_my_pet.skills[i].id);
    if (!sk || sp < skill_sp_cost(sk)) continue;
    int act = BattleEngine::ai_action_for_slot(i, g_my_pet);
    double s = (sk->cat == 2 ? 22.0 : sk->power * (1.0 + 0.08 * g_my_pet.skills[i].m)) +
               (q_table ? q_table[0][act] * 0.5 : 0.0);
    if (s > best_s) { best_s = s; best = i; }
  }
  return best;
}

void request_rematch(const BattlePetData& my_pet) {
  if (g_st != State::PostBattle) return;
  g_my_pet = my_pet;
  g_my_rematch = true;
  g_last_tx_ms = now_ms();
  char pj[420];
  if (BattleEngine::to_json(g_my_pet, pj, sizeof pj)) {
    char pkt[580];
    snprintf(pkt, sizeof pkt, "{\"p\":\"lt\",\"t\":\"rematch\",\"id\":\"%s\",\"bid\":%d,\"pet\":%s}",
             net::device_id(), g_bid, pj);
    send_peer(pkt);
  }
  if (g_is_host && g_peer_rematch) {
    g_bid++;
    g_seed = esp_random();
    host_begin_battle();
  } else if (g_cb.on_peer_status) {
    g_cb.on_peer_status("Đang chờ đối thủ sẵn sàng...");
  }
}

void leave_session() {
  if (g_peer_addr.sin_addr.s_addr) {
    char pkt[96];
    snprintf(pkt, sizeof pkt, "{\"p\":\"lt\",\"t\":\"bye\",\"id\":\"%s\"}", net::device_id());
    send_peer(pkt);
  }
  set_state_locked(State::Idle, nullptr);
}

}  // namespace lt::p2p
