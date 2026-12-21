#include "ap_mode.h"
#include "config.h"
#include <string.h>
#include <esp_log.h>
#include <esp_wifi.h>
#include <esp_netif.h>
#include <esp_event.h>
#include <esp_http_server.h>
#include <esp_system.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <esp_netif_ip_addr.h>
#include <stdio.h>

static const char* TAG = "lt_ap_mode";

// HTTP server handle
static httpd_handle_t server_handle = nullptr;

// AP network handle
static esp_netif_t* ap_netif = nullptr;

// Flag để biết AP mode đang chạy
static bool ap_mode_active = false;

// HTML template cho trang cấu hình (đơn giản cho debug)
static const char* CONFIG_HTML_SIMPLE = 
    "<!DOCTYPE html>"
    "<html>"
    "<head>"
    "<meta charset='utf-8'>"
    "<meta name='viewport' content='width=device-width, initial-scale=1'>"
    "<title>Linh Thu - Config</title>"
    "<style>"
    "body { font-family: monospace; background: #120c26; color: #efe9ff; padding: 20px; }"
    ".container { max-width: 500px; margin: 0 auto; background: #1d1440; padding: 20px; border: 2px solid #4a3a8c; }"
    "h1 { color: #ffd86a; }"
    "input { width: 100%; padding: 10px; margin: 5px 0; background: #2a1d5c; border: 1px solid #4a3a8c; color: #fff; }"
    "button { width: 100%; padding: 12px; background: #4a2d9c; color: #fff; border: none; cursor: pointer; margin-top: 10px; }"
    ".status { margin-top: 15px; padding: 10px; text-align: center; }"
    ".ok { color: #6ee7a0; }"
    ".err { color: #ff7a8a; }"
    "</style>"
    "</head>"
    "<body>"
    "<div class='container'>"
    "<h1>Linh Thu Config</h1>"
    "<p>AP IP: <strong>%s</strong></p>"
    "<form action='/save' method='post'>"
    "<input type='text' name='ssid' placeholder='WiFi SSID' required><br>"
    "<input type='password' name='pass' placeholder='WiFi Password'><br>"
    "<input type='text' name='server_url' value='ws://192.168.1.10:8080/ws' required><br>"
    "<button type='submit'>Save & Reboot</button>"
    "</form>"
    "<div id='status' class='status'></div>"
    "<script>"
    "document.querySelector('form').addEventListener('submit', function(e) {"
    "  e.preventDefault();"
    "  const formData = new FormData(this);"
    "  const status = document.getElementById('status');"
    "  status.textContent = 'Saving...';"
    "  fetch('/save', { method: 'POST', body: formData })"
    "    .then(r => r.json())"
    "    .then(d => {"
    "      if (d.success) status.innerHTML = '<span class=\"ok\">Success! Rebooting...</span>';"
    "      else status.innerHTML = '<span class=\"err\">Error: ' + d.error + '</span>';"
    "    })"
    "    .catch(err => status.innerHTML = '<span class=\"err\">Error: ' + err + '</span>');"
    "});"
    "</script>"
    "</div>"
    "</body>"
    "</html>";

// HTTP handler functions
static esp_err_t config_get_handler(httpd_req_t* req) {
    ESP_LOGI(TAG, "HTTP GET request for /");
    
    // Get AP IP
    char ip_str[16] = "192.168.4.1";
    if (ap_netif) {
        esp_netif_ip_info_t ip_info;
        if (esp_netif_get_ip_info(ap_netif, &ip_info) == ESP_OK) {
            snprintf(ip_str, sizeof(ip_str), IPSTR, IP2STR(&ip_info.ip));
        }
    }
    ESP_LOGI(TAG, "AP IP: %s", ip_str);

    // Build HTML
    char html[1536];
    snprintf(html, sizeof(html), CONFIG_HTML_SIMPLE, ip_str);

    httpd_resp_set_type(req, "text/html");
    httpd_resp_send(req, html, strlen(html));
    return ESP_OK;
}

// URL decode function
static char hex_to_char(const char* hex) {
    int val = 0;
    for (int i = 0; i < 2; i++) {
        char c = hex[i];
        val <<= 4;
        if (c >= '0' && c <= '9') val += c - '0';
        else if (c >= 'A' && c <= 'F') val += c - 'A' + 10;
        else if (c >= 'a' && c <= 'f') val += c - 'a' + 10;
    }
    return (char)val;
}

static void url_decode(char* str) {
    char* dest = str;
    while (*str) {
        if (*str == '+') {
            *dest++ = ' ';
            str++;
        } else if (*str == '%' && str[1] && str[2]) {
            *dest++ = hex_to_char(str + 1);
            str += 3;
        } else {
            *dest++ = *str++;
        }
    }
    *dest = '\0';
}

static esp_err_t config_post_handler(httpd_req_t* req) {
    ESP_LOGI(TAG, "HTTP POST request for /save");
    
    // Read content length
    int content_len = req->content_len;
    ESP_LOGI(TAG, "Content length: %d bytes", content_len);
    
    if (content_len <= 0) {
        const char* resp = "{\"success\":false,\"error\":\"No data received\"}";
        httpd_resp_set_type(req, "application/json");
        httpd_resp_send(req, resp, strlen(resp));
        ESP_LOGE(TAG, "No data received in POST");
        return ESP_OK;
    }
    
    // Allocate buffer
    char* buf = (char*)malloc(content_len + 1);
    if (!buf) {
        ESP_LOGE(TAG, "Failed to allocate buffer for POST data");
        const char* resp = "{\"success\":false,\"error\":\"Memory error\"}";
        httpd_resp_set_type(req, "application/json");
        httpd_resp_send(req, resp, strlen(resp));
        return ESP_OK;
    }
    
    // Read data
    int ret = httpd_req_recv(req, buf, content_len);
    if (ret <= 0) {
        if (ret == HTTPD_SOCK_ERR_TIMEOUT) {
            httpd_resp_send_408(req);
        }
        free(buf);
        ESP_LOGE(TAG, "httpd_req_recv failed: %d", ret);
        return ESP_FAIL;
    }
    buf[ret] = '\0';
    ESP_LOGI(TAG, "Received POST data: %s", buf);
    
    // Parse form data
    char ssid[65] = "";
    char pass[65] = "";
    char server_url[129] = "";

    char* token = strtok(buf, "&");
    while (token != nullptr) {
        ESP_LOGD(TAG, "Parsing token: %s", token);
        
        if (strstr(token, "ssid=") == token) {
            strncpy(ssid, token + 5, sizeof(ssid) - 1);
            url_decode(ssid);
            ESP_LOGI(TAG, "SSID: '%s'", ssid);
        } else if (strstr(token, "pass=") == token) {
            strncpy(pass, token + 5, sizeof(pass) - 1);
            url_decode(pass);
            ESP_LOGI(TAG, "Password: ****");
        } else if (strstr(token, "server_url=") == token) {
            strncpy(server_url, token + 11, sizeof(server_url) - 1);
            url_decode(server_url);
            ESP_LOGI(TAG, "Server URL: '%s'", server_url);
        }
        token = strtok(nullptr, "&");
    }
    
    free(buf);

    // Save config
    lt::config::AppConfig new_config;
    lt::config::init_default(&new_config);
    strncpy(new_config.wifi_ssid, ssid, sizeof(new_config.wifi_ssid) - 1);
    strncpy(new_config.wifi_pass, pass, sizeof(new_config.wifi_pass) - 1);
    strncpy(new_config.server_url, server_url, sizeof(new_config.server_url) - 1);
    new_config.configured = 1;

    if (lt::config::save(&new_config)) {
        ESP_LOGI(TAG, "Config saved successfully, requesting reboot...");
        
        // Send success response
        const char* resp = "{\"success\":true}";
        httpd_resp_set_type(req, "application/json");
        httpd_resp_send(req, resp, strlen(resp));
        
        // Request reboot after a short delay
        vTaskDelay(pdMS_TO_TICKS(1000));
        ESP_LOGI(TAG, "Rebooting system...");
        esp_restart();
        return ESP_OK;
    } else {
        ESP_LOGE(TAG, "Failed to save config");
        const char* resp = "{\"success\":false,\"error\":\"Failed to save config\"}";
        httpd_resp_set_type(req, "application/json");
        httpd_resp_send(req, resp, strlen(resp));
        return ESP_OK;
    }
}

// Start AP mode
bool lt::config::start_ap_mode(const char* ap_ssid, const char* ap_password) {
    if (ap_mode_active) {
        ESP_LOGW(TAG, "AP mode already active");
        return true;
    }

    ESP_LOGI(TAG, "Starting AP mode");
    ESP_LOGI(TAG, "  AP SSID: %s", ap_ssid);
    ESP_LOGI(TAG, "  AP Password: %s", ap_password ? "****" : "(open)");
    
    // Initialize WiFi in AP mode
    esp_err_t err;
    
    ESP_LOGI(TAG, "Initializing network interface...");
    err = esp_netif_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "esp_netif_init failed: %d (%s)", err, esp_err_to_name(err));
        return false;
    }
    
    ESP_LOGI(TAG, "Creating event loop...");
    err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "esp_event_loop_create_default failed: %d (%s)", err, esp_err_to_name(err));
        return false;
    }
    
    // Create AP network interface
    ESP_LOGI(TAG, "Creating AP network interface...");
    ap_netif = esp_netif_create_default_wifi_ap();
    if (!ap_netif) {
        ESP_LOGE(TAG, "esp_netif_create_default_wifi_ap failed");
        return false;
    }

    ESP_LOGI(TAG, "Initializing WiFi...");
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    err = esp_wifi_init(&cfg);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "esp_wifi_init failed: %d (%s)", err, esp_err_to_name(err));
        return false;
    }

    // Configure AP
    ESP_LOGI(TAG, "Configuring WiFi AP...");
    wifi_config_t ap_config = {};
    strncpy((char*)ap_config.ap.ssid, ap_ssid, sizeof(ap_config.ap.ssid));
    if (ap_password && strlen(ap_password) > 0) {
        ap_config.ap.authmode = WIFI_AUTH_WPA2_PSK;
        strncpy((char*)ap_config.ap.password, ap_password, sizeof(ap_config.ap.password));
    } else {
        ap_config.ap.authmode = WIFI_AUTH_OPEN;
    }
    ap_config.ap.ssid_hidden = 0;
    ap_config.ap.max_connection = 4;
    ap_config.ap.beacon_interval = 100;

    ESP_LOGI(TAG, "Setting WiFi mode to AP...");
    err = esp_wifi_set_mode(WIFI_MODE_AP);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "esp_wifi_set_mode failed: %d (%s)", err, esp_err_to_name(err));
        return false;
    }
    
    ESP_LOGI(TAG, "Setting WiFi config...");
    err = esp_wifi_set_config(WIFI_IF_AP, &ap_config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "esp_wifi_set_config failed: %d (%s)", err, esp_err_to_name(err));
        return false;
    }
    
    ESP_LOGI(TAG, "Starting WiFi...");
    err = esp_wifi_start();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "esp_wifi_start failed: %d (%s)", err, esp_err_to_name(err));
        return false;
    }

    // Set AP IP address
    ESP_LOGI(TAG, "Setting AP IP address...");
    esp_netif_ip_info_t ip_info;
    IP4_ADDR(&ip_info.ip, 192, 168, 4, 1);
    IP4_ADDR(&ip_info.netmask, 255, 255, 255, 0);
    IP4_ADDR(&ip_info.gw, 192, 168, 4, 1);
    err = esp_netif_set_ip_info(ap_netif, &ip_info);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "esp_netif_set_ip_info failed: %d", err);
        // Not fatal, continue
    }

    // Get actual IP for logging
    if (esp_netif_get_ip_info(ap_netif, &ip_info) == ESP_OK) {
        char ip_str[16];
        snprintf(ip_str, sizeof(ip_str), IPSTR, IP2STR(&ip_info.ip));
        ESP_LOGI(TAG, "WiFi AP started successfully. SSID: %s, IP: %s", ap_ssid, ip_str);
    } else {
        ESP_LOGI(TAG, "WiFi AP started. SSID: %s, IP: 192.168.4.1", ap_ssid);
    }

    // Start HTTP server
    ESP_LOGI(TAG, "Starting HTTP server...");
    httpd_config_t server_config = HTTPD_DEFAULT_CONFIG();
    server_config.max_uri_handlers = 8;
    server_config.lru_purge_enable = true;

    err = httpd_start(&server_handle, &server_config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "httpd_start failed: %d (%s)", err, esp_err_to_name(err));
        esp_wifi_stop();
        esp_netif_destroy_default_wifi(ap_netif);
        ap_netif = nullptr;
        return false;
    }

    // Register URI handlers
    ESP_LOGI(TAG, "Registering URI handlers...");
    
    httpd_uri_t config_get_uri = {
        .uri = "/",
        .method = HTTP_GET,
        .handler = config_get_handler,
        .user_ctx = nullptr
    };
    httpd_register_uri_handler(server_handle, &config_get_uri);

    httpd_uri_t config_post_uri = {
        .uri = "/save",
        .method = HTTP_POST,
        .handler = config_post_handler,
        .user_ctx = nullptr
    };
    httpd_register_uri_handler(server_handle, &config_post_uri);

    // Also handle /config.html for direct access
    httpd_uri_t config_html_uri = {
        .uri = "/config.html",
        .method = HTTP_GET,
        .handler = config_get_handler,
        .user_ctx = nullptr
    };
    httpd_register_uri_handler(server_handle, &config_html_uri);

    ap_mode_active = true;
    ESP_LOGI(TAG, "AP mode started successfully. HTTP server running on 192.168.4.1");
    
    return true;
}

void lt::config::stop_ap_mode() {
    if (!ap_mode_active) {
        ESP_LOGW(TAG, "AP mode not active, nothing to stop");
        return;
    }

    ESP_LOGI(TAG, "Stopping AP mode");
    
    if (server_handle) {
        httpd_stop(server_handle);
        server_handle = nullptr;
        ESP_LOGI(TAG, "HTTP server stopped");
    }

    esp_wifi_stop();
    esp_wifi_deinit();
    ESP_LOGI(TAG, "WiFi stopped and deinited");
    
    if (ap_netif) {
        esp_netif_destroy_default_wifi(ap_netif);
        ap_netif = nullptr;
        ESP_LOGI(TAG, "AP network interface destroyed");
    }

    ap_mode_active = false;
    ESP_LOGI(TAG, "AP mode stopped");
}

bool lt::config::is_ap_mode_active() {
    ESP_LOGV(TAG, "is_ap_mode_active: %d", ap_mode_active);
    return ap_mode_active;
}

bool lt::config::update_config_from_http(const char* ssid, const char* pass, const char* server_url) {
    AppConfig new_config;
    init_default(&new_config);
    strncpy(new_config.wifi_ssid, ssid, sizeof(new_config.wifi_ssid) - 1);
    strncpy(new_config.wifi_pass, pass, sizeof(new_config.wifi_pass) - 1);
    strncpy(new_config.server_url, server_url, sizeof(new_config.server_url) - 1);
    new_config.configured = 1;
    return save(&new_config);
}

void lt::config::request_reboot() {
    ESP_LOGI(TAG, "Rebooting system...");
    esp_restart();
}
