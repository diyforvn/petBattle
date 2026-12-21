// Khởi tạo LCD (ILI9341/ST7789) + esp_lvgl_port + touch XPT2046 — suy ra từ diyfor_xz_m.cc / lcd_touch.cc.
#include "board.h"
#include <algorithm>
#include <driver/ledc.h>
#include <driver/spi_master.h>
#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>
#include <esp_lcd_panel_vendor.h>
#include <esp_lvgl_port.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <lvgl.h>
#include "sdkconfig.h"
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#if CONFIG_LT_LCD_ST7789
#include <esp_lcd_st7789.h>
#else
#include <esp_lcd_ili9341.h>
#endif

namespace lt::hal {

static const char* TAG = "lt_hal";

void set_backlight(int pct) {
  ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, (uint32_t)(std::clamp(pct, 0, 100) * 1023 / 100));
  ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
  ESP_LOGD(TAG, "Backlight set to %d%%, duty: %d", pct, (uint32_t)(std::clamp(pct, 0, 100) * 1023 / 100));
}

static void init_backlight() {
  ESP_LOGI(TAG, "Initializing backlight on GPIO %d", LT_LCD_BL);
  ledc_timer_config_t t = {}; t.speed_mode = LEDC_LOW_SPEED_MODE; t.duty_resolution = LEDC_TIMER_10_BIT; t.timer_num = LEDC_TIMER_0; t.freq_hz = 5000; t.clk_cfg = LEDC_AUTO_CLK;
  esp_err_t err = ledc_timer_config(&t);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "ledc_timer_config failed: %d", err);
    return;
  }
  
  ledc_channel_config_t c = {}; c.gpio_num = LT_LCD_BL; c.speed_mode = LEDC_LOW_SPEED_MODE; c.channel = LEDC_CHANNEL_0; c.timer_sel = LEDC_TIMER_0; c.duty = 1023;
  err = ledc_channel_config(&c);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "ledc_channel_config failed: %d", err);
    return;
  }
  ESP_LOGI(TAG, "Backlight initialized successfully");
}

// ---- XPT2046 (đọc theo lcd_touch.cc của xiaozhi: median-3 + kiểm áp lực Z1/Z2) ----
#if CONFIG_LT_TOUCH_CS >= 0
static spi_device_handle_t g_ts = nullptr;
static int g_lx = 0, g_ly = 0; 
static bool g_down = false;

static uint16_t rd(uint8_t cmd) {
  uint8_t tx[3] = {cmd, 0, 0}, rx[3] = {};
  spi_transaction_t t = {}; 
  t.length = 24; 
  t.tx_buffer = tx; 
  t.rx_buffer = rx;
  
  esp_err_t err = spi_device_transmit(g_ts, &t);
  if (err != ESP_OK) {
    ESP_LOGW(TAG, "spi_device_transmit failed for cmd 0x%02X: %d", cmd, err);
    return 0;
  }
  
  uint16_t val = (uint16_t)(((rx[1] << 8) | rx[2]) >> 3) & 0x0FFF;
  ESP_LOGV(TAG, "Touch read cmd=0x%02X: raw=[%02X,%02X,%02X] -> value=%d", cmd, rx[0], rx[1], rx[2], val);
  return val;
}

static uint16_t med3(uint16_t a, uint16_t b, uint16_t c) {
  if (a > b) std::swap(a, b); 
  if (b > c) std::swap(b, c); 
  if (a > b) std::swap(a, b); 
  return b;
}

static int mapr(int v, int lo, int hi, int out) {
  if (hi == lo) return 0;
  int result = std::clamp((v - lo) * (out - 1) / (hi - lo), 0, out - 1);
  ESP_LOGV(TAG, "mapr: v=%d, lo=%d, hi=%d, out=%d -> result=%d", v, lo, hi, out, result);
  return result;
}

static void ts_read(lv_indev_t*, lv_indev_data_t* d) {
  bool pressed = false;
  
  ESP_LOGV(TAG, "Touch read callback - current state: down=%d, lx=%d, ly=%d", g_down, g_lx, g_ly);
  
#if CONFIG_LT_TOUCH_IRQ >= 0
  if (gpio_get_level((gpio_num_t)CONFIG_LT_TOUCH_IRQ) != 0) {
    ESP_LOGV(TAG, "Touch: IRQ pin is HIGH (not pressed)");
    d->point.x = g_lx; 
    d->point.y = g_ly; 
    d->state = LV_INDEV_STATE_RELEASED;
    g_down = false;
    return; 
  }
  ESP_LOGV(TAG, "Touch: IRQ pin is LOW (possibly pressed)");
#endif
  
  // Read Z1 and Z2 for pressure detection
  uint16_t z1 = rd(0xB0);
  uint16_t z2 = rd(0xC0);
  int pr = z1 + 4095 - z2;
  
  ESP_LOGV(TAG, "Touch: Z1=%d, Z2=%d, pressure=%d", z1, z2, pr);
  
  pressed = !(z1 < 60 || pr < 150);
  
  if (pressed) {
    ESP_LOGV(TAG, "Touch: PRESSED detected (z1=%d, pr=%d)", z1, pr);
    
    int rx = med3(rd(0xD0), rd(0xD0), rd(0xD0));
    int ry = med3(rd(0x90), rd(0x90), rd(0x90));
    
    ESP_LOGV(TAG, "Touch: raw X=%d, raw Y=%d", rx, ry);
    
    int px, py;
    
#if CONFIG_LT_TOUCH_SWAP_XY
    px = mapr(ry, CONFIG_LT_TOUCH_Y_MIN, CONFIG_LT_TOUCH_Y_MAX, LT_LCD_W); 
    py = mapr(rx, CONFIG_LT_TOUCH_X_MIN, CONFIG_LT_TOUCH_X_MAX, LT_LCD_H);
    ESP_LOGV(TAG, "Touch: SWAP_XY enabled - px=%d, py=%d", px, py);
#else
    px = mapr(rx, CONFIG_LT_TOUCH_X_MIN, CONFIG_LT_TOUCH_X_MAX, LT_LCD_W); 
    py = mapr(ry, CONFIG_LT_TOUCH_Y_MIN, CONFIG_LT_TOUCH_Y_MAX, LT_LCD_H);
    ESP_LOGV(TAG, "Touch: SWAP_XY disabled - px=%d, py=%d", px, py);
#endif

#if CONFIG_LT_TOUCH_MIRROR_X
    px = LT_LCD_W - 1 - px;
    ESP_LOGV(TAG, "Touch: MIRROR_X applied - px=%d", px);
#endif
#if CONFIG_LT_TOUCH_MIRROR_Y
    py = LT_LCD_H - 1 - py;
    ESP_LOGV(TAG, "Touch: MIRROR_Y applied - py=%d", py);
#endif
    
    g_lx = px; 
    g_ly = py;
    g_down = true;
    ESP_LOGI(TAG, "Touch PRESSED at (%d, %d)", px, py);
  } else {
    g_down = false;
    ESP_LOGV(TAG, "Touch: NOT pressed");
  }
  
  d->point.x = g_lx; 
  d->point.y = g_ly; 
  d->state = pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
  
  if (!pressed) {
    ESP_LOGI(TAG, "Touch RELEASED at (%d, %d)", g_lx, g_ly);
  }
}

static void init_touch(lv_display_t* disp) {
  ESP_LOGI(TAG, "Initializing XPT2046 touch controller");
  ESP_LOGI(TAG, "  CS: %d, IRQ: %d, MISO: %d", CONFIG_LT_TOUCH_CS, CONFIG_LT_TOUCH_IRQ, CONFIG_LT_TOUCH_MISO);
  ESP_LOGI(TAG, "  X range: %d-%d, Y range: %d-%d", CONFIG_LT_TOUCH_X_MIN, CONFIG_LT_TOUCH_X_MAX, CONFIG_LT_TOUCH_Y_MIN, CONFIG_LT_TOUCH_Y_MAX);
  ESP_LOGI(TAG, "  SWAP_XY: %d, MIRROR_X: %d, MIRROR_Y: %d", CONFIG_LT_TOUCH_SWAP_XY, CONFIG_LT_TOUCH_MIRROR_X, CONFIG_LT_TOUCH_MIRROR_Y);
  
  spi_device_interface_config_t dc = {};
  dc.clock_speed_hz = 2'000'000;
  dc.mode = 0;
  dc.spics_io_num = CONFIG_LT_TOUCH_CS;
  dc.queue_size = 1;
  
  ESP_LOGI(TAG, "Adding touch SPI device (CS=%d, clock=%d Hz)", CONFIG_LT_TOUCH_CS, dc.clock_speed_hz);
  
  esp_err_t err = spi_bus_add_device(SPI3_HOST, &dc, &g_ts);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "touch: spi_bus_add_device failed: %d (%s)", err, esp_err_to_name(err));
    return;
  }
  ESP_LOGI(TAG, "Touch SPI device added successfully");

#if CONFIG_LT_TOUCH_IRQ >= 0
  ESP_LOGI(TAG, "Configuring IRQ pin (GPIO %d)", CONFIG_LT_TOUCH_IRQ);
  gpio_config_t io = {};
  io.pin_bit_mask = 1ULL << CONFIG_LT_TOUCH_IRQ;
  io.mode = GPIO_MODE_INPUT;
  io.pull_up_en = GPIO_PULLUP_ENABLE;
  err = gpio_config(&io);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "gpio_config for IRQ failed: %d", err);
    return;
  }
  ESP_LOGI(TAG, "IRQ pin configured with pull-up");
#else
  ESP_LOGW(TAG, "No IRQ pin configured - will use polling mode");
#endif
  
  // Touch controller initialization - send dummy reads
  vTaskDelay(pdMS_TO_TICKS(50));
  ESP_LOGI(TAG, "Priming touch controller with dummy reads...");
  for (int i = 0; i < 3; i++) {
    uint16_t dummy = rd(0x90);
    ESP_LOGV(TAG, "  Dummy read %d: 0x%04X", i, dummy);
  }
  
  ESP_LOGI(TAG, "Registering touch input device with LVGL");
  
  if (lvgl_port_lock(1000)) {
    lv_indev_t* in = lv_indev_create();
    lv_indev_set_type(in, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(in, ts_read);
    lv_indev_set_display(in, disp);
    lvgl_port_unlock();
    ESP_LOGI(TAG, "Touch input device registered successfully");
  } else {
    ESP_LOGE(TAG, "Failed to acquire lvgl_port_lock for touch initialization");
  }
}
#endif

bool init_display_and_touch() {
  ESP_LOGI(TAG, "========================================");
  ESP_LOGI(TAG, "Initializing LINH THU Hardware");
  ESP_LOGI(TAG, "========================================");
  
  ESP_LOGI(TAG, "Configuration:");
#if CONFIG_LT_LCD_ST7789
  ESP_LOGI(TAG, "  LCD Type: ST7789");
#else
  ESP_LOGI(TAG, "  LCD Type: ILI9341");
#endif
  ESP_LOGI(TAG, "  LCD Size: %dx%d", LT_LCD_W, LT_LCD_H);
  ESP_LOGI(TAG, "  LCD Pins: BL=%d, MOSI=%d, CLK=%d, DC=%d, RST=%d, CS=%d",
           LT_LCD_BL, LT_LCD_MOSI, LT_LCD_CLK, LT_LCD_DC, LT_LCD_RST, LT_LCD_CS);
  ESP_LOGI(TAG, "  Boot Button: %d, LED: %d", LT_BOOT_BTN, LT_LED);
  
  esp_err_t err;

  // Configure touch CS pin as output high before LCD init
#if CONFIG_LT_TOUCH_CS >= 0
  ESP_LOGI(TAG, "Configuring touch CS pin (GPIO %d) as OUTPUT HIGH", CONFIG_LT_TOUCH_CS);
  gpio_config_t cs = {};
  cs.pin_bit_mask = 1ULL << CONFIG_LT_TOUCH_CS;
  cs.mode = GPIO_MODE_OUTPUT;
  err = gpio_config(&cs);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "gpio_config for touch CS failed: %d", err);
  }
  gpio_set_level((gpio_num_t)CONFIG_LT_TOUCH_CS, 1);
  ESP_LOGI(TAG, "Touch CS pin set HIGH");
#endif
  
  // Initialize backlight
  ESP_LOGI(TAG, "Initializing backlight...");
  init_backlight();
  set_backlight(0);
  ESP_LOGI(TAG, "Backlight initialized (currently OFF)");

  // Configure SPI bus
  ESP_LOGI(TAG, "Initializing SPI3 bus...");
  spi_bus_config_t bus = {};
  bus.mosi_io_num = LT_LCD_MOSI;
  bus.sclk_io_num = LT_LCD_CLK;
  bus.quadwp_io_num = -1;
  bus.quadhd_io_num = -1;
  bus.max_transfer_sz = LT_LCD_W * 40 * 2;
  
#if CONFIG_LT_TOUCH_CS >= 0 && CONFIG_LT_TOUCH_MISO >= 0
  bus.miso_io_num = CONFIG_LT_TOUCH_MISO;
  ESP_LOGI(TAG, "SPI MISO configured on GPIO %d (touch shared)", CONFIG_LT_TOUCH_MISO);
#else
  bus.miso_io_num = -1;
  ESP_LOGI(TAG, "SPI MISO not configured");
#endif
  
  err = spi_bus_initialize(SPI3_HOST, &bus, SPI_DMA_CH_AUTO);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "spi_bus_initialize failed: %d (%s)", err, esp_err_to_name(err));
    return false;
  }
  ESP_LOGI(TAG, "SPI3 bus initialized successfully");

  // Create LCD panel IO
  ESP_LOGI(TAG, "Creating LCD panel IO...");
  esp_lcd_panel_io_handle_t io = nullptr;
  esp_lcd_panel_io_spi_config_t ic = {};
  ic.cs_gpio_num = LT_LCD_CS;
  ic.dc_gpio_num = LT_LCD_DC;
  ic.spi_mode = 0;
  ic.pclk_hz = 40'000'000;
  ic.trans_queue_depth = 10;
  ic.lcd_cmd_bits = 8;
  ic.lcd_param_bits = 8;
  
  err = esp_lcd_new_panel_io_spi(SPI3_HOST, &ic, &io);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "esp_lcd_new_panel_io_spi failed: %d (%s)", err, esp_err_to_name(err));
    return false;
  }
  ESP_LOGI(TAG, "LCD panel IO created (SPI3, CS=%d, DC=%d, clock=%d Hz)", 
           LT_LCD_CS, LT_LCD_DC, ic.pclk_hz);

  // Create LCD panel
  ESP_LOGI(TAG, "Creating LCD panel...");
  esp_lcd_panel_handle_t panel = nullptr;
  esp_lcd_panel_dev_config_t pc = {};
  pc.reset_gpio_num = LT_LCD_RST;
  pc.bits_per_pixel = 16;
  
#if CONFIG_LT_LCD_ST7789
  pc.rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB;
  ESP_LOGI(TAG, "Using ST7789 panel with RGB color order");
  if (esp_lcd_new_panel_st7789(io, &pc, &panel) != ESP_OK) {
    ESP_LOGE(TAG, "esp_lcd_new_panel_st7789 failed");
    return false;
  }
#else
  pc.rgb_ele_order = LCD_RGB_ELEMENT_ORDER_BGR;
  ESP_LOGI(TAG, "Using ILI9341 panel with BGR color order");
  if (esp_lcd_new_panel_ili9341(io, &pc, &panel) != ESP_OK) {
    ESP_LOGE(TAG, "esp_lcd_new_panel_ili9341 failed");
    return false;
  }
#endif
  
  ESP_LOGI(TAG, "LCD panel created, resetting...");
  err = esp_lcd_panel_reset(panel);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "esp_lcd_panel_reset failed: %d", err);
    return false;
  }
  vTaskDelay(pdMS_TO_TICKS(100));
  
  ESP_LOGI(TAG, "Initializing LCD panel...");
  err = esp_lcd_panel_init(panel);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "esp_lcd_panel_init failed: %d (%s)", err, esp_err_to_name(err));
    return false;
  }
  
  ESP_LOGI(TAG, "LCD panel initialized");
  ESP_LOGI(TAG, "Panel: invert=%d, swap_xy=%d, mirror_x=%d, mirror_y=%d", 
           false, true, false, false);
  
  esp_lcd_panel_invert_color(panel, false);
  esp_lcd_panel_swap_xy(panel, true);
  esp_lcd_panel_mirror(panel, false, false);
  esp_lcd_panel_disp_on_off(panel, true);
  ESP_LOGI(TAG, "LCD display turned ON");

  // Initialize LVGL port
  ESP_LOGI(TAG, "Initializing LVGL port...");
  lvgl_port_cfg_t lc = ESP_LVGL_PORT_INIT_CONFIG();
  err = lvgl_port_init(&lc);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "lvgl_port_init failed: %d", err);
    return false;
  }
  ESP_LOGI(TAG, "LVGL port initialized");

  // Add display
  ESP_LOGI(TAG, "Adding LVGL display...");
  lvgl_port_display_cfg_t dcfg = {};
  dcfg.io_handle = io;
  dcfg.panel_handle = panel;
  dcfg.buffer_size = LT_LCD_W * 40;
  dcfg.double_buffer = true;
  dcfg.hres = LT_LCD_W;
  dcfg.vres = LT_LCD_H;
  dcfg.rotation = {.swap_xy = true, .mirror_x = false, .mirror_y = false};
  dcfg.flags = {.buff_dma = true, .buff_spiram = false, .sw_rotate = false, .swap_bytes = true, .full_refresh = false, .direct_mode = false};
  
  ESP_LOGI(TAG, "Display config: %dx%d, buffer=%d, double_buf=%d, swap_bytes=%d",
           dcfg.hres, dcfg.vres, dcfg.buffer_size, dcfg.double_buffer, dcfg.flags.swap_bytes);
  
  lv_display_t* disp = lvgl_port_add_disp(&dcfg);
  if (!disp) {
    ESP_LOGE(TAG, "lvgl_port_add_disp failed - display is NULL");
    return false;
  }
  ESP_LOGI(TAG, "LVGL display added successfully");

  // Initialize touch
#if CONFIG_LT_TOUCH_CS >= 0
  init_touch(disp);
#else
  ESP_LOGW(TAG, "Touch not initialized (CONFIG_LT_TOUCH_CS not set)");
#endif

  // Turn on backlight
  set_backlight(80);
  ESP_LOGI(TAG, "Backlight turned ON (80%)");
  ESP_LOGI(TAG, "========================================");
  ESP_LOGI(TAG, "HARDWARE INITIALIZATION COMPLETE");
  ESP_LOGI(TAG, "========================================");
  
  return true;
}

static bool g_btn_last = true;
static int64_t g_btn_last_ms = 0;

void init_boot_button() {
  gpio_config_t io = {};
  io.pin_bit_mask = 1ULL << LT_BOOT_BTN;
  io.mode = GPIO_MODE_INPUT;
  io.pull_up_en = GPIO_PULLUP_ENABLE;
  io.pull_down_en = GPIO_PULLDOWN_DISABLE;
  gpio_config(&io);
  g_btn_last = true;
  g_btn_last_ms = 0;
  ESP_LOGI(TAG, "BOOT button initialized on GPIO %d", LT_BOOT_BTN);
}

bool boot_button_pressed() {
  int lvl = gpio_get_level(LT_BOOT_BTN);
  bool pressed = (lvl == 0);
  int64_t now_ms = esp_timer_get_time() / 1000;
  bool edge = false;
  if (pressed && g_btn_last && (now_ms - g_btn_last_ms > 220)) {
    // fallback if initialized while released
    edge = false;
  }
  if (!g_btn_last && pressed && (now_ms - g_btn_last_ms > 250)) {
    edge = true;
    g_btn_last_ms = now_ms;
  }
  g_btn_last = pressed;
  return edge;
}

}  // namespace lt::hal
