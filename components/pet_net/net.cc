#include "net.h"
#include <string.h>
#include <stdio.h>
#include <time.h>
#include <string>
#include <freertos/FreeRTOS.h>
#include <esp_event.h>
#include <esp_log.h>
#include <esp_mac.h>
#include <esp_netif.h>
#include <esp_netif_sntp.h>
#include <esp_websocket_client.h>
#include <esp_wifi.h>

static const char* TAG = "lt_net";

extern "C" const char* lt_data_hash();               // main cung cấp kDataHash

namespace lt::net {

static esp_websocket_client_handle_t g_ws = nullptr;
static volatile bool g_wifi = false;
static volatile bool g_wsup = false;
static MsgCb g_cb = nullptr;
static ConnCb g_conn = nullptr;
static std::string g_rx;
static char g_id[24];

// Log WiFi state changes
static void on_wifi(void*, esp_event_base_t base, int32_t id, void*) {
  if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
    ESP_LOGI(TAG, "WiFi: STA started, connecting...");
    esp_wifi_connect();
  }
  else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
    ESP_LOGW(TAG, "WiFi: Disconnected from AP");
    g_wifi = false;
    esp_wifi_connect();
    ESP_LOGI(TAG, "WiFi: Attempting to reconnect...");
  }
  else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
    esp_netif_ip_info_t ip_info;
    esp_netif_get_ip_info(esp_netif_get_handle_from_ifkey("WIFI_STA_DEF"), &ip_info);
    char ip_str[16];
    esp_ip4addr_ntoa(&ip_info.ip, ip_str, sizeof(ip_str));
    ESP_LOGI(TAG, "WiFi: Connected! Got IP: %s", ip_str);
    g_wifi = true;
  }
}

// Log WebSocket events
static void on_ws(void*, esp_event_base_t, int32_t id, void* data) {
  auto* e = (esp_websocket_event_data_t*)data;
  switch (id) {
    case WEBSOCKET_EVENT_CONNECTED:
      g_wsup = true;
      g_rx.clear();
      ESP_LOGI(TAG, "WebSocket: Connected to server");
      if (g_conn) g_conn();
      break;
    case WEBSOCKET_EVENT_DISCONNECTED:
      g_wsup = false;
      ESP_LOGW(TAG, "WebSocket: Disconnected from server");
      break;
    case WEBSOCKET_EVENT_DATA:
      if (e->op_code != 0x1 && e->op_code != 0x0) break;  // chỉ text/continuation
      if (e->payload_offset == 0) g_rx.clear();
      g_rx.append(e->data_ptr, e->data_len);
      
      if (e->payload_offset + e->data_len >= e->payload_len) {
        ESP_LOGV(TAG, "WebSocket: Message received (%d bytes)", (int)g_rx.size());
        if (g_cb) g_cb(g_rx.c_str(), (int)g_rx.size());
      }
      break;
    case WEBSOCKET_EVENT_ERROR:
      ESP_LOGE(TAG, "WebSocket: Error occurred");
      g_wsup = false;
      break;
    default:
      ESP_LOGV(TAG, "WebSocket: Event %d", id);
      break;
  }
}

void start(const char* ssid, const char* pass, const char* url, MsgCb cb, ConnCb conn) {
  ESP_LOGI(TAG, "Starting network...");
  ESP_LOGI(TAG, "  SSID: '%s'", ssid ? ssid : "(null)");
  ESP_LOGI(TAG, "  URL: '%s'", url ? url : "(null)");
  
  g_cb = cb;
  g_conn = conn;
  
  // Get MAC address for device ID
  uint8_t mac[6];
  esp_read_mac(mac, ESP_MAC_WIFI_STA);
  snprintf(g_id, sizeof g_id, "lt-%02x%02x%02x", mac[3], mac[4], mac[5]);
  ESP_LOGI(TAG, "Device ID: %s", g_id);

  // Initialize network stack
  ESP_LOGI(TAG, "Initializing network stack...");
  esp_err_t err = esp_netif_init();
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "esp_netif_init failed: %d (%s)", err, esp_err_to_name(err));
    return;
  }
  
  err = esp_event_loop_create_default();
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "esp_event_loop_create_default failed: %d (%s)", err, esp_err_to_name(err));
    return;
  }
  
  esp_netif_create_default_wifi_sta();
  
  // Initialize WiFi
  ESP_LOGI(TAG, "Initializing WiFi...");
  wifi_init_config_t ic = WIFI_INIT_CONFIG_DEFAULT();
  err = esp_wifi_init(&ic);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "esp_wifi_init failed: %d (%s)", err, esp_err_to_name(err));
    return;
  }

  // Register WiFi event handlers
  err = esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_wifi, nullptr);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "esp_event_handler_register (WIFI) failed: %d", err);
    return;
  }
  
  err = esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_wifi, nullptr);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "esp_event_handler_register (IP) failed: %d", err);
    return;
  }

  // Configure WiFi
  ESP_LOGI(TAG, "Configuring WiFi station...");
  wifi_config_t wc = {};
  if (ssid && strlen(ssid) > 0) {
    strncpy((char*)wc.sta.ssid, ssid, sizeof wc.sta.ssid - 1);
    ESP_LOGI(TAG, "  SSID: '%s'", ssid);
  }
  if (pass && strlen(pass) > 0) {
    strncpy((char*)wc.sta.password, pass, sizeof wc.sta.password - 1);
    ESP_LOGI(TAG, "  Password: ****");
  } else {
    ESP_LOGI(TAG, "  Password: (none)");
  }

  err = esp_wifi_set_mode(WIFI_MODE_STA);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "esp_wifi_set_mode failed: %d (%s)", err, esp_err_to_name(err));
    return;
  }
  
  err = esp_wifi_set_config(WIFI_IF_STA, &wc);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "esp_wifi_set_config failed: %d (%s)", err, esp_err_to_name(err));
    return;
  }
  
  err = esp_wifi_start();
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "esp_wifi_start failed: %d (%s)", err, esp_err_to_name(err));
    return;
  }
  
  ESP_LOGI(TAG, "WiFi started, connecting to AP...");

  // Initialize SNTP
  ESP_LOGI(TAG, "Initializing SNTP...");
  esp_sntp_config_t sc = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
  esp_netif_sntp_init(&sc);

  // Initialize WebSocket client
  ESP_LOGI(TAG, "Initializing WebSocket client...");
  ESP_LOGI(TAG, "  Server URL: '%s'", url);
  
  esp_websocket_client_config_t wsc = {};
  wsc.uri = url;
  wsc.reconnect_timeout_ms = 3000;
  wsc.network_timeout_ms = 5000;
  wsc.ping_interval_sec = 15;
  wsc.buffer_size = 4096;
  
  g_ws = esp_websocket_client_init(&wsc);
  if (g_ws == nullptr) {
    ESP_LOGE(TAG, "esp_websocket_client_init failed!");
    return;
  }
  
  err = esp_websocket_register_events(g_ws, WEBSOCKET_EVENT_ANY, on_ws, nullptr);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "esp_websocket_register_events failed: %d", err);
    return;
  }
  
  ESP_LOGI(TAG, "Starting WebSocket connection...");
  err = esp_websocket_client_start(g_ws);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "esp_websocket_client_start failed: %d (%s)", err, esp_err_to_name(err));
    return;
  }
  
  ESP_LOGI(TAG, "Network initialization complete!");
}

bool wifi_up() {
  bool result = g_wifi;
  ESP_LOGV(TAG, "wifi_up() = %d", result);
  return result;
}

const char* device_id() { return g_id; }

bool ws_up() {
  bool result = g_wsup;
  ESP_LOGV(TAG, "ws_up() = %d", result);
  return result;
}

bool time_valid() {
  bool result = time(nullptr) > 1'700'000'000;
  ESP_LOGV(TAG, "time_valid() = %d (current time: %ld)", result, time(nullptr));
  return result;
}

bool send_json(const char* j) {
  if (!g_wsup) {
    ESP_LOGW(TAG, "Cannot send JSON: WebSocket not connected");
    return false;
  }
  
  int len = (int)strlen(j);
  esp_err_t err = esp_websocket_client_send_text(g_ws, j, len, pdMS_TO_TICKS(1000));
  if (err >= 0) {
    ESP_LOGV(TAG, "JSON sent successfully (%d bytes)", len);
    return true;
  } else {
    ESP_LOGE(TAG, "esp_websocket_client_send_text failed: %d", err);
    return false;
  }
}

bool send_hello(const char* pet) {
  char b[640];
  snprintf(b, sizeof b, 
           "{\"v\":1,\"t\":\"hello\",\"role\":\"board\",\"device_id\":\"%s\",\"fw\":\"lt-1.0\",\"data_hash\":\"%s\"%s%s}",
           g_id, lt_data_hash(), pet ? ",\"pet\":" : "", pet ? pet : "");
  ESP_LOGI(TAG, "Sending hello: device_id=%s, data_hash=%s", g_id, lt_data_hash());
  return send_json(b);
}

bool send_queue(const char* mode, const char* pet, bool allow_bot) {
  char b[640];
  snprintf(b, sizeof b, 
           "{\"v\":1,\"t\":\"queue\",\"mode\":\"%s\",\"allow_bot\":%s,\"pet\":%s}",
           mode, allow_bot ? "true" : "false", pet);
  ESP_LOGI(TAG, "Sending queue request: mode=%s, allow_bot=%d", mode, allow_bot);
  return send_json(b);
}

bool send_action(int battle, int slot) {
  char b[96];
  snprintf(b, sizeof b, "{\"v\":1,\"t\":\"action\",\"battle\":%d,\"slot\":%d}", battle, slot);
  ESP_LOGI(TAG, "Sending action: battle=%d, slot=%d", battle, slot);
  return send_json(b);
}

}  // namespace lt::net
