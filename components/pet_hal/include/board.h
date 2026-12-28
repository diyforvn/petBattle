#pragma once
// Kiến trúc HAL đa board / đa chip ESP32 / đa kích cỡ LCD (mở rộng kiểu xiaozhi).
// Thêm board mới: tạo 1 file trong components/pet_hal/boards/, thêm vào Kconfig.projbuild và bảng g_boards[].
#include <stdint.h>
#include <driver/gpio.h>
#include <driver/spi_master.h>

namespace lt::hal {

enum class LcdDriver : uint8_t {
  ILI9341 = 0,
  ST7789 = 1,
};

enum class TouchDriver : uint8_t {
  None = 0,
  Xpt2046 = 1,
};

enum class RgbOrder : uint8_t {
  RGB = 0,
  BGR = 1,
};

struct LcdConfig {
  LcdDriver driver = LcdDriver::ILI9341;
  uint16_t width = 320;
  uint16_t height = 240;
  int16_t offset_x = 0;
  int16_t offset_y = 0;
  bool swap_xy = true;
  bool mirror_x = false;
  bool mirror_y = false;
  bool invert_color = false;
  RgbOrder rgb_order = RgbOrder::BGR;
  bool swap_bytes = true;
  spi_host_device_t spi_host = SPI2_HOST;
  uint32_t pclk_hz = 40'000'000;
  int8_t pin_mosi = -1;
  int8_t pin_clk = -1;
  int8_t pin_miso = -1;
  int8_t pin_cs = -1;
  int8_t pin_dc = -1;
  int8_t pin_rst = -1;
  int8_t pin_bl = -1;
  bool bl_active_low = false;
  uint16_t buf_lines = 40;
};

struct TouchConfig {
  TouchDriver driver = TouchDriver::None;
  spi_host_device_t spi_host = SPI2_HOST;  // thường chia sẻ SPI bus với LCD
  int8_t cs = -1;
  int8_t irq = -1;
  int8_t miso = -1;
  uint16_t x_min = 200;
  uint16_t x_max = 3900;
  uint16_t y_min = 200;
  uint16_t y_max = 3900;
  bool swap_xy = true;
  bool mirror_x = true;
  bool mirror_y = true;
};

struct AudioConfig {
  bool enabled = false;
  int8_t bclk = -1;
  int8_t ws = -1;
  int8_t dout = -1;
  int8_t din = -1;
};

struct ButtonConfig {
  int8_t boot_btn = -1;     // -1 nếu board không dùng nút vật lý
  bool active_low = true;
  int8_t led = -1;          // -1 nếu không có LED trạng thái
};

struct BoardProfile {
  const char* id;
  const char* name;
  LcdConfig lcd;
  TouchConfig touch;
  AudioConfig audio;
  ButtonConfig btn;
};

// Lấy cấu hình board đang chọn qua menuconfig (hoặc override trước khi gọi init_display_and_touch).
const BoardProfile& board();
int screen_w();
int screen_h();
bool has_touch();
bool has_audio();

bool init_display_and_touch();      // Khởi tạo LCD + LVGL port + touch theo BoardProfile
void set_backlight(int percent);
int get_backlight();
void set_rotation_180(bool on);     // Xoay LCD 180 độ (tự đảo cả cảm ứng) ngay lập tức
void set_invert_color(bool on);     // Đảo màu LCD ngay lập tức
void set_lcd_mirror(bool flip_x, bool flip_y); // Lật gương hiển thị LCD X/Y ngay lập tức
void set_touch_flip(bool flip_x, bool flip_y); // Lật cảm ứng X/Y ngay lập tức
void init_boot_button();            // Khởi tạo nút tùy chọn (no-op nếu boot_btn < 0)
bool boot_button_pressed();         // Trả true 1 lần mỗi khi nhấn (debounce)

// Tương thích ngược cho code cũ nếu còn gọi macro kích cỡ mặc định
#ifndef LT_LCD_W
#define LT_LCD_W (lt::hal::screen_w())
#endif
#ifndef LT_LCD_H
#define LT_LCD_H (lt::hal::screen_h())
#endif

}  // namespace lt::hal
