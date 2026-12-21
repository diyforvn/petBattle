#pragma once
// Pin map lấy từ diyfor_xz_m.cc (project xiaozhi) — chỉ phần phần cứng, không kèm logic xiaozhi.
#include <driver/gpio.h>
#define LT_LCD_BL GPIO_NUM_16
#define LT_LCD_MOSI GPIO_NUM_18
#define LT_LCD_CLK GPIO_NUM_17
#define LT_LCD_DC GPIO_NUM_3
#define LT_LCD_RST GPIO_NUM_46
#define LT_LCD_CS GPIO_NUM_10
#define LT_BOOT_BTN GPIO_NUM_0
#define LT_LED GPIO_NUM_48
#define LT_I2S_WS GPIO_NUM_12
#define LT_I2S_BCLK GPIO_NUM_11
#define LT_I2S_DIN GPIO_NUM_14
#define LT_I2S_DOUT GPIO_NUM_13
#define LT_LCD_W 320
#define LT_LCD_H 240
namespace lt::hal {
bool init_display_and_touch();      // LCD + LVGL port + touch XPT2046
void set_backlight(int percent);
void init_boot_button();            // nút BOOT (GPIO 0, active LOW)
bool boot_button_pressed();         // trả true 1 lần mỗi khi nhấn (debounce)
}
