// Core HAL dùng chung cho mọi board profile: khởi tạo SPI, panel factory, LVGL port, touch factory, backlight, nút tùy chọn.
#include "board.h"
#include "board_profiles.h"
#include <algorithm>
#include <driver/ledc.h>
#include <driver/spi_master.h>
#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>
#include <esp_lcd_panel_vendor.h>
#include <esp_lcd_ili9341.h>
#include <esp_lcd_st7789.h>
#include <esp_lvgl_port.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <lvgl.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

namespace lt::hal {

static const char* TAG = "lt_hal";
static const BoardProfile* g_board = nullptr;

const BoardProfile& board() {
  if (!g_board) g_board = &boards::get_active_profile();
  return *g_board;
}

int screen_w() { return board().lcd.width; }
int screen_h() { return board().lcd.height; }
bool has_touch() { return board().touch.driver != TouchDriver::None && board().touch.cs >= 0; }
bool has_audio() {
  const auto& a = board().audio;
  return a.enabled && a.bclk >= 0 && a.ws >= 0 && a.dout >= 0;
}

// ---------- Backlight & live display state ----------
static bool g_bl_ready = false;
static int g_bl_pct = 80;
static esp_lcd_panel_handle_t g_panel = nullptr;
static bool g_rot180 = false;
static bool g_lcd_flip_x = false;
static bool g_lcd_flip_y = false;
static bool g_touch_flip_x = false;
static bool g_touch_flip_y = false;

static void apply_lcd_mirror() {
  if (!g_panel) return;
  const auto& lcd = board().lcd;
  bool mx = lcd.mirror_x ^ g_rot180 ^ g_lcd_flip_x;
  bool my = lcd.mirror_y ^ g_rot180 ^ g_lcd_flip_y;
  esp_lcd_panel_mirror(g_panel, mx, my);
  if (lvgl_port_lock(500)) {
    lv_obj_invalidate(lv_screen_active());
    lvgl_port_unlock();
  }
  ESP_LOGI(TAG, "Display mirror (mx=%d my=%d | rot180=%d lfx=%d lfy=%d)", mx, my, g_rot180, g_lcd_flip_x, g_lcd_flip_y);
}

int get_backlight() { return g_bl_pct; }

void set_backlight(int pct) {
  int clamped = std::clamp(pct, 0, 100);
  g_bl_pct = clamped;
  if (!g_bl_ready) return;
  uint32_t duty = (uint32_t)(clamped * 1023 / 100);
  if (board().lcd.bl_active_low) duty = 1023 - duty;
  ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty);
  ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
}

void set_rotation_180(bool on) {
  g_rot180 = on;
  apply_lcd_mirror();
}

void set_lcd_mirror(bool flip_x, bool flip_y) {
  g_lcd_flip_x = flip_x;
  g_lcd_flip_y = flip_y;
  apply_lcd_mirror();
}

void set_invert_color(bool on) {
  if (!g_panel) return;
  esp_lcd_panel_invert_color(g_panel, on);
  if (lvgl_port_lock(500)) {
    lv_obj_invalidate(lv_screen_active());
    lvgl_port_unlock();
  }
  ESP_LOGI(TAG, "Display invert_color=%d", on);
}

void set_touch_flip(bool flip_x, bool flip_y) {
  g_touch_flip_x = flip_x;
  g_touch_flip_y = flip_y;
  ESP_LOGI(TAG, "Touch flip x=%d y=%d", flip_x, flip_y);
}

static void init_backlight() {
  const auto& lcd = board().lcd;
  if (lcd.pin_bl < 0) {
    ESP_LOGW(TAG, "No backlight pin configured");
    return;
  }
  ledc_timer_config_t t = {};
  t.speed_mode = LEDC_LOW_SPEED_MODE;
  t.duty_resolution = LEDC_TIMER_10_BIT;
  t.timer_num = LEDC_TIMER_0;
  t.freq_hz = 5000;
  t.clk_cfg = LEDC_AUTO_CLK;
  if (ledc_timer_config(&t) != ESP_OK) {
    ESP_LOGE(TAG, "ledc_timer_config failed");
    return;
  }
  ledc_channel_config_t c = {};
  c.gpio_num = (gpio_num_t)lcd.pin_bl;
  c.speed_mode = LEDC_LOW_SPEED_MODE;
  c.channel = LEDC_CHANNEL_0;
  c.timer_sel = LEDC_TIMER_0;
  c.duty = lcd.bl_active_low ? 1023 : 0;
  if (ledc_channel_config(&c) != ESP_OK) {
    ESP_LOGE(TAG, "ledc_channel_config failed");
    return;
  }
  g_bl_ready = true;
}

// ---------- Panel factory (dễ thêm driver mới: ST7735, GC9A01, ILI9488...) ----------
using PanelCreateFn = esp_err_t (*)(esp_lcd_panel_io_handle_t io, const esp_lcd_panel_dev_config_t* pc,
                                    esp_lcd_panel_handle_t* out);

struct PanelEntry {
  LcdDriver driver;
  const char* name;
  PanelCreateFn create;
};

static const PanelEntry kPanelDrivers[] = {
  {LcdDriver::ILI9341, "ILI9341", esp_lcd_new_panel_ili9341},
  {LcdDriver::ST7789,  "ST7789",  esp_lcd_new_panel_st7789},
};

static const PanelEntry* find_panel_driver(LcdDriver d) {
  for (const auto& e : kPanelDrivers) {
    if (e.driver == d) return &e;
  }
  return &kPanelDrivers[0];
}

// ---------- Touch XPT2046 ----------
static spi_device_handle_t g_ts = nullptr;
static int g_lx = 0, g_ly = 0;

static uint16_t ts_rd(uint8_t cmd) {
  uint8_t tx[3] = {cmd, 0, 0}, rx[3] = {};
  spi_transaction_t t = {};
  t.length = 24;
  t.tx_buffer = tx;
  t.rx_buffer = rx;
  if (spi_device_transmit(g_ts, &t) != ESP_OK) return 0;
  return (uint16_t)(((rx[1] << 8) | rx[2]) >> 3) & 0x0FFF;
}

static uint16_t med3(uint16_t a, uint16_t b, uint16_t c) {
  if (a > b) std::swap(a, b);
  if (b > c) std::swap(b, c);
  if (a > b) std::swap(a, b);
  return b;
}

static int mapr(int v, int lo, int hi, int out) {
  if (hi == lo) return 0;
  return std::clamp((v - lo) * (out - 1) / (hi - lo), 0, out - 1);
}

static void ts_read(lv_indev_t*, lv_indev_data_t* d) {
  const auto& tc = board().touch;
  if (tc.irq >= 0 && gpio_get_level((gpio_num_t)tc.irq) != 0) {
    d->point.x = g_lx;
    d->point.y = g_ly;
    d->state = LV_INDEV_STATE_RELEASED;
    return;
  }
  uint16_t z1 = ts_rd(0xB0);
  uint16_t z2 = ts_rd(0xC0);
  int pr = z1 + 4095 - z2;
  bool pressed = !(z1 < 60 || pr < 150);

  if (pressed) {
    int rx = med3(ts_rd(0xD0), ts_rd(0xD0), ts_rd(0xD0));
    int ry = med3(ts_rd(0x90), ts_rd(0x90), ts_rd(0x90));
    int w = screen_w();
    int h = screen_h();
    int px = tc.swap_xy ? mapr(ry, tc.y_min, tc.y_max, w) : mapr(rx, tc.x_min, tc.x_max, w);
    int py = tc.swap_xy ? mapr(rx, tc.x_min, tc.x_max, h) : mapr(ry, tc.y_min, tc.y_max, h);
    if (tc.mirror_x ^ g_rot180 ^ g_lcd_flip_x ^ g_touch_flip_x) px = w - 1 - px;
    if (tc.mirror_y ^ g_rot180 ^ g_lcd_flip_y ^ g_touch_flip_y) py = h - 1 - py;
    g_lx = px;
    g_ly = py;
  }
  d->point.x = g_lx;
  d->point.y = g_ly;
  d->state = pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static void init_touch(lv_display_t* disp) {
  const auto& tc = board().touch;
  if (tc.driver != TouchDriver::Xpt2046 || tc.cs < 0) return;

  spi_device_interface_config_t dc = {};
  dc.clock_speed_hz = 2'000'000;
  dc.mode = 0;
  dc.spics_io_num = tc.cs;
  dc.queue_size = 1;
  esp_err_t err = spi_bus_add_device(tc.spi_host, &dc, &g_ts);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "touch spi_bus_add_device failed: %s", esp_err_to_name(err));
    return;
  }

  if (tc.irq >= 0) {
    gpio_config_t io = {};
    io.pin_bit_mask = 1ULL << tc.irq;
    io.mode = GPIO_MODE_INPUT;
    io.pull_up_en = GPIO_PULLUP_ENABLE;
    gpio_config(&io);
  }

  vTaskDelay(pdMS_TO_TICKS(30));
  for (int i = 0; i < 3; i++) (void)ts_rd(0x90);

  if (lvgl_port_lock(1000)) {
    lv_indev_t* in = lv_indev_create();
    lv_indev_set_type(in, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(in, ts_read);
    lv_indev_set_display(in, disp);
    lvgl_port_unlock();
    ESP_LOGI(TAG, "XPT2046 touch ready (CS=%d IRQ=%d MISO=%d)", tc.cs, tc.irq, tc.miso);
  }
}

bool init_display_and_touch() {
  const auto& b = board();
  const auto& lcd = b.lcd;
  const auto& tc = b.touch;
  const PanelEntry* pe = find_panel_driver(lcd.driver);

  ESP_LOGI(TAG, "=== Board: %s [%s] ===", b.name, b.id);
  ESP_LOGI(TAG, "LCD: %s %dx%d (off=%d,%d) SPI=%d MOSI=%d CLK=%d CS=%d DC=%d RST=%d BL=%d",
           pe->name, lcd.width, lcd.height, lcd.offset_x, lcd.offset_y,
           (int)lcd.spi_host, lcd.pin_mosi, lcd.pin_clk, lcd.pin_cs, lcd.pin_dc, lcd.pin_rst, lcd.pin_bl);

  if (tc.driver != TouchDriver::None && tc.cs >= 0) {
    gpio_config_t cs = {};
    cs.pin_bit_mask = 1ULL << tc.cs;
    cs.mode = GPIO_MODE_OUTPUT;
    gpio_config(&cs);
    gpio_set_level((gpio_num_t)tc.cs, 1);
  }

  init_backlight();
  set_backlight(0);

  int miso = (tc.driver != TouchDriver::None && tc.miso >= 0) ? tc.miso : lcd.pin_miso;
  spi_bus_config_t bus = {};
  bus.mosi_io_num = lcd.pin_mosi;
  bus.sclk_io_num = lcd.pin_clk;
  bus.miso_io_num = miso;
  bus.quadwp_io_num = -1;
  bus.quadhd_io_num = -1;
  bus.max_transfer_sz = lcd.width * lcd.buf_lines * 2;

  esp_err_t err = spi_bus_initialize(lcd.spi_host, &bus, SPI_DMA_CH_AUTO);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "spi_bus_initialize failed: %s", esp_err_to_name(err));
    return false;
  }

  esp_lcd_panel_io_handle_t io = nullptr;
  esp_lcd_panel_io_spi_config_t ic = {};
  ic.cs_gpio_num = static_cast<gpio_num_t>(lcd.pin_cs);
  ic.dc_gpio_num = static_cast<gpio_num_t>(lcd.pin_dc);
  ic.spi_mode = 0;
  ic.pclk_hz = lcd.pclk_hz;
  ic.trans_queue_depth = 10;
  ic.lcd_cmd_bits = 8;
  ic.lcd_param_bits = 8;
  err = esp_lcd_new_panel_io_spi(lcd.spi_host, &ic, &io);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "esp_lcd_new_panel_io_spi failed: %s", esp_err_to_name(err));
    return false;
  }

  esp_lcd_panel_handle_t panel = nullptr;
  esp_lcd_panel_dev_config_t pc = {};
  pc.reset_gpio_num = static_cast<gpio_num_t>(lcd.pin_rst);
  pc.bits_per_pixel = 16;
  pc.rgb_ele_order = (lcd.rgb_order == RgbOrder::BGR) ? LCD_RGB_ELEMENT_ORDER_BGR : LCD_RGB_ELEMENT_ORDER_RGB;
  err = pe->create(io, &pc, &panel);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "panel create (%s) failed: %s", pe->name, esp_err_to_name(err));
    return false;
  }
  g_panel = panel;

  esp_lcd_panel_reset(panel);
  vTaskDelay(pdMS_TO_TICKS(100));
  err = esp_lcd_panel_init(panel);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "esp_lcd_panel_init failed: %s", esp_err_to_name(err));
    return false;
  }

  if (lcd.offset_x != 0 || lcd.offset_y != 0) {
    esp_lcd_panel_set_gap(panel, lcd.offset_x, lcd.offset_y);
  }
  esp_lcd_panel_invert_color(panel, lcd.invert_color);
  esp_lcd_panel_swap_xy(panel, lcd.swap_xy);
  esp_lcd_panel_mirror(panel, lcd.mirror_x, lcd.mirror_y);
  esp_lcd_panel_disp_on_off(panel, true);

  lvgl_port_cfg_t lc = ESP_LVGL_PORT_INIT_CONFIG();
  if (lvgl_port_init(&lc) != ESP_OK) {
    ESP_LOGE(TAG, "lvgl_port_init failed");
    return false;
  }

  lvgl_port_display_cfg_t dcfg = {};
  dcfg.io_handle = io;
  dcfg.panel_handle = panel;
  dcfg.buffer_size = (uint32_t)lcd.width * lcd.buf_lines;
  dcfg.double_buffer = true;
  dcfg.hres = lcd.width;
  dcfg.vres = lcd.height;
  dcfg.rotation = {.swap_xy = lcd.swap_xy, .mirror_x = lcd.mirror_x, .mirror_y = lcd.mirror_y};
  dcfg.flags = {
    .buff_dma = true,
    .buff_spiram = false,
    .sw_rotate = false,
    .swap_bytes = lcd.swap_bytes,
    .full_refresh = false,
    .direct_mode = false,
  };

  lv_display_t* disp = lvgl_port_add_disp(&dcfg);
  if (!disp) {
    ESP_LOGE(TAG, "lvgl_port_add_disp failed");
    return false;
  }

  init_touch(disp);
  set_backlight(80);
  ESP_LOGI(TAG, "HAL ready (%dx%d, touch=%d, audio=%d)", lcd.width, lcd.height, has_touch(), has_audio());
  return true;
}

// ---------- Nút bấm tùy chọn ----------
static bool g_btn_last = false;
static int64_t g_btn_last_ms = 0;

void init_boot_button() {
  const auto& bc = board().btn;
  if (bc.boot_btn < 0) return;
  gpio_config_t io = {};
  io.pin_bit_mask = 1ULL << bc.boot_btn;
  io.mode = GPIO_MODE_INPUT;
  io.pull_up_en = bc.active_low ? GPIO_PULLUP_ENABLE : GPIO_PULLUP_DISABLE;
  io.pull_down_en = bc.active_low ? GPIO_PULLDOWN_DISABLE : GPIO_PULLDOWN_ENABLE;
  gpio_config(&io);
  g_btn_last = false;
  g_btn_last_ms = 0;
  ESP_LOGI(TAG, "Optional button initialized on GPIO %d", bc.boot_btn);
}

bool boot_button_pressed() {
  const auto& bc = board().btn;
  if (bc.boot_btn < 0) return false;
  int lvl = gpio_get_level((gpio_num_t)bc.boot_btn);
  bool pressed = bc.active_low ? (lvl == 0) : (lvl != 0);
  int64_t now_ms = esp_timer_get_time() / 1000;
  bool edge = false;
  if (!g_btn_last && pressed && (now_ms - g_btn_last_ms > 250)) {
    edge = true;
    g_btn_last_ms = now_ms;
  }
  g_btn_last = pressed;
  return edge;
}

}  // namespace lt::hal
