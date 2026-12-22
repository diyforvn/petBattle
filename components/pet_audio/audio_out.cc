// Driver I2S cho loa — lấy chân động từ lt::hal::board().audio (hỗ trợ đa board / đa chip ESP32).
#include "audio.h"
#include "board.h"
#include <driver/i2s_std.h>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>
#include <string.h>
static const char* TAG = "lt_audio";
namespace lt::audio {
struct Cmd { uint8_t kind; uint8_t a; uint8_t b; };  // kind 0=sfx, 1=cry(type,stage)
static i2s_chan_handle_t g_tx;
static QueueHandle_t g_q;
static volatile bool g_mute;
static volatile int g_vol = 68;
static constexpr size_t kMax = kRate * 2;  // tối đa 2 giây / hiệu ứng

static void task(void*) {
  int16_t* buf = (int16_t*)heap_caps_malloc(kMax * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!buf) buf = (int16_t*)malloc(kMax * 2);
  for (;;) {
    Cmd c;
    if (xQueueReceive(g_q, &c, portMAX_DELAY) != pdTRUE) continue;
    if (!buf) continue;
    size_t n = (c.kind == 1) ? render_cry(c.a, c.b, buf, kMax, g_vol) : render((Sfx)c.a, buf, kMax, g_vol);
    if (n == 0) continue;
    size_t w = 0;
    i2s_channel_write(g_tx, buf, n * 2, &w, 1000);
    memset(buf, 0, 2 * 256);
    i2s_channel_write(g_tx, buf, 2 * 256, &w, 1000);  // đệm im lặng cuối để hết "bụp"
  }
}

void init() {
  const auto& ac = lt::hal::board().audio;
  if (!lt::hal::has_audio()) {
    ESP_LOGI(TAG, "Audio disabled on board '%s'", lt::hal::board().id);
    return;
  }
  i2s_chan_config_t cc = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
  cc.auto_clear = true;
  if (i2s_new_channel(&cc, &g_tx, nullptr) != ESP_OK) { ESP_LOGE(TAG, "i2s_new_channel lỗi"); return; }
  i2s_std_config_t sc = {};
  sc.clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(kRate);
  sc.slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO);
  sc.gpio_cfg.mclk = I2S_GPIO_UNUSED;
  sc.gpio_cfg.bclk = (gpio_num_t)ac.bclk;
  sc.gpio_cfg.ws = (gpio_num_t)ac.ws;
  sc.gpio_cfg.dout = (gpio_num_t)ac.dout;
  sc.gpio_cfg.din = I2S_GPIO_UNUSED;
  if (i2s_channel_init_std_mode(g_tx, &sc) != ESP_OK || i2s_channel_enable(g_tx) != ESP_OK) {
    ESP_LOGE(TAG, "i2s init lỗi");
    return;
  }
  g_q = xQueueCreate(8, sizeof(Cmd));
  xTaskCreate(task, "audio", 4096, nullptr, 3, nullptr);
  ESP_LOGI(TAG, "Audio I2S ready (BCLK=%d WS=%d DOUT=%d)", ac.bclk, ac.ws, ac.dout);
}

void play(Sfx s) {
  if (!g_q || g_mute) return;
  Cmd c = {0, (uint8_t)s, 0};
  xQueueSend(g_q, &c, 0);
}
void play_force(Sfx s) {
  if (!g_q) return;
  Cmd c = {0, (uint8_t)s, 0};
  xQueueSend(g_q, &c, 0);
}
void play_cry(int type, int stage) {
  if (!g_q || g_mute) return;
  Cmd c = {1, (uint8_t)(type < 0 ? 0 : type > 5 ? 5 : type), (uint8_t)(stage < 1 ? 1 : stage > 3 ? 3 : stage)};
  xQueueSend(g_q, &c, 0);
}
void set_mute(bool m) { g_mute = m; }
void set_volume(int p) { g_vol = p < 0 ? 0 : p > 100 ? 100 : p; }
}  // namespace lt::audio
