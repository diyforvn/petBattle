#include "board_profiles.h"
#include "sdkconfig.h"
#include <soc/soc_caps.h>

namespace lt::hal::boards {

static spi_host_device_t default_spi3_or_2() {
#if SOC_SPI_PERIPH_NUM > 2
  return SPI3_HOST;
#else
  return SPI2_HOST;
#endif
}

const BoardProfile& diyfor_xz_m() {
  static BoardProfile p = {};
  p.id = "diyfor_xz_m";
  p.name = "DIYFOR XZ_M (ESP32-S3, 320x240)";

#if CONFIG_LT_LCD_ST7789
  p.lcd.driver = LcdDriver::ST7789;
  p.lcd.rgb_order = RgbOrder::RGB;
#else
  p.lcd.driver = LcdDriver::ILI9341;
  p.lcd.rgb_order = RgbOrder::BGR;
#endif
  p.lcd.width = 320;
  p.lcd.height = 240;
  p.lcd.offset_x = 0;
  p.lcd.offset_y = 0;
  p.lcd.swap_xy = true;
#if CONFIG_LT_LCD_ST7789
  p.lcd.mirror_x = true;   // ST7789 khi swap_xy=true cần lật X để không bị đối xứng gương
  p.lcd.mirror_y = false;
#else
  p.lcd.mirror_x = false;
  p.lcd.mirror_y = false;
#endif
  p.lcd.invert_color = false;
  p.lcd.swap_bytes = true;
  p.lcd.spi_host = default_spi3_or_2();
  p.lcd.pclk_hz = 40'000'000;
  p.lcd.pin_mosi = 18;
  p.lcd.pin_clk = 17;
  p.lcd.pin_miso = -1;
  p.lcd.pin_cs = 10;
  p.lcd.pin_dc = 3;
  p.lcd.pin_rst = 46;
  p.lcd.pin_bl = 16;
  p.lcd.bl_active_low = false;
  p.lcd.buf_lines = 40;

  p.touch.driver = (CONFIG_LT_TOUCH_CS >= 0) ? TouchDriver::Xpt2046 : TouchDriver::None;
  p.touch.spi_host = p.lcd.spi_host;
  p.touch.cs = CONFIG_LT_TOUCH_CS;
  p.touch.irq = CONFIG_LT_TOUCH_IRQ;
  p.touch.miso = CONFIG_LT_TOUCH_MISO;
  p.touch.x_min = CONFIG_LT_TOUCH_X_MIN;
  p.touch.x_max = CONFIG_LT_TOUCH_X_MAX;
  p.touch.y_min = CONFIG_LT_TOUCH_Y_MIN;
  p.touch.y_max = CONFIG_LT_TOUCH_Y_MAX;
  p.touch.swap_xy = CONFIG_LT_TOUCH_SWAP_XY;
#if CONFIG_LT_LCD_ST7789
  p.touch.mirror_x = !CONFIG_LT_TOUCH_MIRROR_X;  // đồng bộ chiều cảm ứng với ST7789
  p.touch.mirror_y = !CONFIG_LT_TOUCH_MIRROR_Y;
#else
  p.touch.mirror_x = CONFIG_LT_TOUCH_MIRROR_X;
  p.touch.mirror_y = CONFIG_LT_TOUCH_MIRROR_Y;
#endif

  p.audio = {true, 11, 12, 13, 14};
  p.btn = {0, true, 48};
  return p;
}

const BoardProfile& cyd_2432s028() {
  static BoardProfile p = {};
  p.id = "cyd_2432s028";
  p.name = "CYD ESP32-2432S028 (ILI9341 320x240)";

  p.lcd.driver = LcdDriver::ILI9341;
  p.lcd.rgb_order = RgbOrder::BGR;
  p.lcd.width = 320;
  p.lcd.height = 240;
  p.lcd.swap_xy = true;
  p.lcd.mirror_x = false;
  p.lcd.mirror_y = false;
  p.lcd.invert_color = false;
  p.lcd.swap_bytes = true;
  p.lcd.spi_host = SPI2_HOST;
  p.lcd.pclk_hz = 40'000'000;
  p.lcd.pin_mosi = 13;
  p.lcd.pin_clk = 14;
  p.lcd.pin_miso = 12;
  p.lcd.pin_cs = 15;
  p.lcd.pin_dc = 2;
  p.lcd.pin_rst = -1;
  p.lcd.pin_bl = 21;
  p.lcd.bl_active_low = false;
  p.lcd.buf_lines = 40;

  p.touch.driver = TouchDriver::Xpt2046;
  p.touch.spi_host = SPI2_HOST;
  p.touch.cs = (CONFIG_LT_TOUCH_CS >= 0) ? CONFIG_LT_TOUCH_CS : 33;
  p.touch.irq = (CONFIG_LT_TOUCH_IRQ >= 0) ? CONFIG_LT_TOUCH_IRQ : 36;
  p.touch.miso = (CONFIG_LT_TOUCH_MISO >= 0) ? CONFIG_LT_TOUCH_MISO : 39;
  p.touch.x_min = CONFIG_LT_TOUCH_X_MIN;
  p.touch.x_max = CONFIG_LT_TOUCH_X_MAX;
  p.touch.y_min = CONFIG_LT_TOUCH_Y_MIN;
  p.touch.y_max = CONFIG_LT_TOUCH_Y_MAX;
  p.touch.swap_xy = CONFIG_LT_TOUCH_SWAP_XY;
  p.touch.mirror_x = CONFIG_LT_TOUCH_MIRROR_X;
  p.touch.mirror_y = CONFIG_LT_TOUCH_MIRROR_Y;

  p.audio = {false, -1, -1, -1, -1};  // CYD dùng DAC GPIO 26; có thể thay bằng module I2S ngoài ở Custom
  p.btn = {0, true, 4};
  return p;
}

static BoardProfile make_st7789_preset(const char* id, const char* name, uint16_t w, uint16_t h,
                                       int16_t ox, int16_t oy, bool swap_xy, bool invert) {
  BoardProfile p = {};
  p.id = id;
  p.name = name;
  p.lcd.driver = LcdDriver::ST7789;
  p.lcd.rgb_order = RgbOrder::RGB;
  p.lcd.width = w;
  p.lcd.height = h;
  p.lcd.offset_x = ox;
  p.lcd.offset_y = oy;
  p.lcd.swap_xy = swap_xy;
  p.lcd.mirror_x = false;
  p.lcd.mirror_y = false;
  p.lcd.invert_color = invert;
  p.lcd.swap_bytes = true;
  p.lcd.spi_host = SPI2_HOST;  // An toàn cho cả ESP32, S2, S3, C3, C6
  p.lcd.pclk_hz = 40'000'000;
#if CONFIG_IDF_TARGET_ESP32C3 || CONFIG_IDF_TARGET_ESP32C6 || CONFIG_IDF_TARGET_ESP32H2
  p.lcd.pin_mosi = 6;
  p.lcd.pin_clk = 4;
  p.lcd.pin_miso = -1;
  p.lcd.pin_cs = 7;
  p.lcd.pin_dc = 2;
  p.lcd.pin_rst = 3;
  p.lcd.pin_bl = 10;
  p.audio = {false, -1, -1, -1, -1};
  p.btn = {9, true, 8};
#else
  p.lcd.pin_mosi = 11;
  p.lcd.pin_clk = 12;
  p.lcd.pin_miso = -1;
  p.lcd.pin_cs = 10;
  p.lcd.pin_dc = 9;
  p.lcd.pin_rst = 14;
  p.lcd.pin_bl = 13;
  p.audio = {false, -1, -1, -1, -1};
  p.btn = {0, true, -1};
#endif
  p.lcd.bl_active_low = false;
  p.lcd.buf_lines = (h <= 240) ? 40 : 32;

  p.touch.driver = (CONFIG_LT_TOUCH_CS >= 0) ? TouchDriver::Xpt2046 : TouchDriver::None;
  p.touch.spi_host = p.lcd.spi_host;
  p.touch.cs = CONFIG_LT_TOUCH_CS;
  p.touch.irq = CONFIG_LT_TOUCH_IRQ;
  p.touch.miso = CONFIG_LT_TOUCH_MISO;
  p.touch.x_min = CONFIG_LT_TOUCH_X_MIN;
  p.touch.x_max = CONFIG_LT_TOUCH_X_MAX;
  p.touch.y_min = CONFIG_LT_TOUCH_Y_MIN;
  p.touch.y_max = CONFIG_LT_TOUCH_Y_MAX;
  p.touch.swap_xy = CONFIG_LT_TOUCH_SWAP_XY;
  p.touch.mirror_x = CONFIG_LT_TOUCH_MIRROR_X;
  p.touch.mirror_y = CONFIG_LT_TOUCH_MIRROR_Y;
  return p;
}

const BoardProfile& st7789_240x240() {
  static BoardProfile p = make_st7789_preset("st7789_240x240", "Generic ST7789 240x240", 240, 240, 0, 0, false, true);
  return p;
}

const BoardProfile& st7789_240x280() {
  static BoardProfile p = make_st7789_preset("st7789_240x280", "Generic ST7789 240x280", 240, 280, 0, 20, false, true);
  return p;
}

const BoardProfile& st7789_240x320() {
  static BoardProfile p = make_st7789_preset("st7789_240x320", "Generic ST7789 240x320", 240, 320, 0, 0, false, true);
  return p;
}

const BoardProfile& st7789_320x170() {
  static BoardProfile p = make_st7789_preset("st7789_320x170", "Generic ST7789 320x170", 320, 170, 0, 35, true, true);
  return p;
}

const BoardProfile& generic_custom() {
  static BoardProfile p = {};
  p.id = "custom";
  p.name = "Custom (Menuconfig)";
#if CONFIG_LT_BOARD_CUSTOM
  p.lcd.driver = CONFIG_LT_LCD_ST7789 ? LcdDriver::ST7789 : LcdDriver::ILI9341;
  p.lcd.width = CONFIG_LT_LCD_W;
  p.lcd.height = CONFIG_LT_LCD_H;
  p.lcd.offset_x = CONFIG_LT_LCD_OFFSET_X;
  p.lcd.offset_y = CONFIG_LT_LCD_OFFSET_Y;
  p.lcd.invert_color = CONFIG_LT_LCD_INVERT;
  p.lcd.swap_xy = CONFIG_LT_LCD_SWAP_XY;
  p.lcd.mirror_x = CONFIG_LT_LCD_MIRROR_X;
  p.lcd.mirror_y = CONFIG_LT_LCD_MIRROR_Y;
  p.lcd.rgb_order = CONFIG_LT_LCD_RGB_BGR ? RgbOrder::BGR : RgbOrder::RGB;
  p.lcd.swap_bytes = true;
#if CONFIG_LT_LCD_USE_SPI3 && (SOC_SPI_PERIPH_NUM > 2)
  p.lcd.spi_host = SPI3_HOST;
#else
  p.lcd.spi_host = SPI2_HOST;
#endif
  p.lcd.pclk_hz = (uint32_t)CONFIG_LT_LCD_PCLK_MHZ * 1'000'000u;
  p.lcd.pin_mosi = CONFIG_LT_LCD_MOSI;
  p.lcd.pin_clk = CONFIG_LT_LCD_CLK;
  p.lcd.pin_miso = CONFIG_LT_TOUCH_MISO;
  p.lcd.pin_cs = CONFIG_LT_LCD_CS;
  p.lcd.pin_dc = CONFIG_LT_LCD_DC;
  p.lcd.pin_rst = CONFIG_LT_LCD_RST;
  p.lcd.pin_bl = CONFIG_LT_LCD_BL;
  p.lcd.bl_active_low = CONFIG_LT_LCD_BL_ACTIVE_LOW;
  p.lcd.buf_lines = (p.lcd.height <= 240) ? 40 : 28;

  p.audio.enabled = CONFIG_LT_I2S_ENABLED;
  p.audio.bclk = CONFIG_LT_I2S_BCLK;
  p.audio.ws = CONFIG_LT_I2S_WS;
  p.audio.dout = CONFIG_LT_I2S_DOUT;
  p.audio.din = CONFIG_LT_I2S_DIN;

  p.btn.boot_btn = CONFIG_LT_BOOT_BTN;
  p.btn.active_low = true;
  p.btn.led = CONFIG_LT_LED_PIN;
#else
  p = diyfor_xz_m();
#endif
  p.touch.driver = (CONFIG_LT_TOUCH_CS >= 0) ? TouchDriver::Xpt2046 : TouchDriver::None;
  p.touch.spi_host = p.lcd.spi_host;
  p.touch.cs = CONFIG_LT_TOUCH_CS;
  p.touch.irq = CONFIG_LT_TOUCH_IRQ;
  p.touch.miso = CONFIG_LT_TOUCH_MISO;
  p.touch.x_min = CONFIG_LT_TOUCH_X_MIN;
  p.touch.x_max = CONFIG_LT_TOUCH_X_MAX;
  p.touch.y_min = CONFIG_LT_TOUCH_Y_MIN;
  p.touch.y_max = CONFIG_LT_TOUCH_Y_MAX;
  p.touch.swap_xy = CONFIG_LT_TOUCH_SWAP_XY;
  p.touch.mirror_x = CONFIG_LT_TOUCH_MIRROR_X;
  p.touch.mirror_y = CONFIG_LT_TOUCH_MIRROR_Y;
  return p;
}

const BoardProfile& get_active_profile() {
#if CONFIG_LT_BOARD_CYD_2432S028
  return cyd_2432s028();
#elif CONFIG_LT_BOARD_ST7789_240X240
  return st7789_240x240();
#elif CONFIG_LT_BOARD_ST7789_240X280
  return st7789_240x280();
#elif CONFIG_LT_BOARD_ST7789_240X320
  return st7789_240x320();
#elif CONFIG_LT_BOARD_ST7789_320X170
  return st7789_320x170();
#elif CONFIG_LT_BOARD_CUSTOM
  return generic_custom();
#else
  return diyfor_xz_m();
#endif
}

}  // namespace lt::hal::boards
