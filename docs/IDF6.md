# Ghi chú ESP-IDF 6.x (bạn dùng 6.1.1)

Đối chiếu với *Migration Guide 6.x* của Espressif. **Đã sửa trong code:**
| Thay đổi của IDF 6 | Việc đã làm |
|---|---|
| Component `json` bị xóa khỏi lõi IDF | Dùng `espressif/cjson ^1.7.19` (khai trong `main/` và `pet_ui/idf_component.yml`), bỏ `json` khỏi `REQUIRES` |
| `driver` không còn kéo theo các `esp_driver_*` | `REQUIRES` ghi rõ `esp_driver_gpio/spi/ledc/i2s` |
| Header driver không còn include FreeRTOS | Thêm `#include <freertos/FreeRTOS.h>` ở `net.cc` (các file khác đã có) |
| Driver I2S cũ bị xóa hẳn | Code đã dùng driver mới `driver/i2s_std.h` (đường dẫn header không đổi) |
| Libc mặc định đổi sang Picolibc | Code chỉ dùng `snprintf/strncpy/time` chuẩn — không phụ thuộc Newlib |
| Quản lý phụ thuộc theo từng component | Mỗi component tự khai `idf_component.yml` (lvgl, esp_lvgl_port, esp_lcd_ili9341/st7789, esp_websocket_client) |

**Chưa chắc chắn (cần bạn báo lại khi build):**
1. `espressif/esp_lvgl_port`, `esp_lcd_ili9341`, `esp_lcd_st7789` bản mới nhất có tương thích IDF 6.1.1 hay không — mình không kiểm được. Nếu Component Manager báo xung đột phiên bản, gửi log.
2. Tên các tùy chọn LVGL trong `menuconfig` (mình đã bỏ dòng `CONFIG_LV_USE_OS` khỏi `sdkconfig.defaults` vì không chắc đúng tên; nếu `lvgl_port` than phiền, bật FreeRTOS cho LVGL trong menuconfig).
3. Mọi thứ khác trong `firmware/` (HAL, UI, net, main) **chưa từng được biên dịch**.
