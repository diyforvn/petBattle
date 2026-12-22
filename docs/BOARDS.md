# Hướng dẫn mở rộng Board, Chip ESP32, LCD và Skill VFX

Kiến trúc firmware đã tách riêng phần **Board Profile / HAL**, **UI co giãn theo màn hình**, **P2P LAN tự quét** và **Skill VFX registry** để bạn thêm phần cứng hoặc kỹ năng mới mà không phải viết lại lõi game.

## 1. Chọn chip ESP32 và Board có sẵn

1. Đổi loại chip (tùy board):
   ```powershell
   idf.py set-target esp32s3   # hoặc esp32 / esp32s2 / esp32c3 / esp32c6
   ```
2. Mở menu cấu hình:
   ```powershell
   idf.py menuconfig
   ```
   Vào **Linh Thu → Phần cứng & Board → Chọn loại Board**:
   - `DIYFOR XZ_M` — ESP32-S3, ILI9341/ST7789 320×240, I2S, nút GPIO0.
   - `CYD ESP32-2432S028` — ESP32, ILI9341 320×240, XPT2046 (SPI2).
   - `Generic ST7789 240x240` — màn vuông 1.3" / 1.54".
   - `Generic ST7789 240x280` — màn 1.69" (offset Y = 20).
   - `Generic ST7789 240x320` — màn dọc 2.0" / 2.4" / 2.8".
   - `Generic ST7789 320x170` — màn ngang 1.9" (offset Y = 35).
   - `Custom` — tự khai báo toàn bộ kích cỡ LCD, offset, xoay/lật, đảo màu, tần số SPI, chân GPIO LCD, I2S loa, nút bấm, và cảm ứng XPT2046.

> Lưu ý: UI tự động co giãn theo `hal::screen_w()` × `hal::screen_h()`. Nền `320×240` và sprite `64×64` được scale tự động bằng LVGL 9 nên **không cần đóng gói lại `assets.bin`** khi đổi kích cỡ màn hình.

## 2. Thêm một Board Profile mới (không sửa core HAL / UI)

1. Khai báo hàm profile trong [board_profiles.h](file:///f:/project/youtube/project/2027/gameEsp32/tamagotchi/linhthu/firmware/components/pet_hal/include/board_profiles.h):
   ```cpp
   const BoardProfile& my_new_board();
   ```
2. Định nghĩa chân GPIO, driver LCD, kích cỡ, offset, touch, I2S trong [board_profiles.cc](file:///f:/project/youtube/project/2027/gameEsp32/tamagotchi/linhthu/firmware/components/pet_hal/boards/board_profiles.cc) (hoặc tách thành file `.cc` riêng trong `components/pet_hal/boards/` và thêm vào `components/pet_hal/CMakeLists.txt`).
3. Thêm mục chọn mới vào `choice LT_BOARD_SELECT` trong [Kconfig.projbuild](file:///f:/project/youtube/project/2027/gameEsp32/tamagotchi/linhthu/firmware/main/Kconfig.projbuild) và nhánh `#elif CONFIG_LT_BOARD_...` trong `get_active_profile()`.

## 3. Thêm Driver LCD mới (ví dụ ST7735, GC9A01, ILI9488)

1. Thêm component driver vào `components/pet_hal/idf_component.yml`.
2. Thêm giá trị enum vào `LcdDriver` trong [board.h](file:///f:/project/youtube/project/2027/gameEsp32/tamagotchi/linhthu/firmware/components/pet_hal/include/board.h).
3. Đăng ký 1 dòng vào bảng `kPanelDrivers[]` trong [board.cc](file:///f:/project/youtube/project/2027/gameEsp32/tamagotchi/linhthu/firmware/components/pet_hal/board.cc).

## 4. Thêm hoặc ghi đè hiệu ứng Skill (Skill VFX Registry)

- Tất cả 35 skill (`0` Vùng Vẫy và `1..34` trong `kSkills`) được đăng ký qua bảng `g_registry[]` trong [skill_fx.cc](file:///f:/project/youtube/project/2027/gameEsp32/tamagotchi/linhthu/firmware/components/pet_ui/skill_fx.cc) và tự động scale theo kích thước thật của sân đấu (`ctx.w × ctx.h`).
- Để thêm hiệu ứng cho skill mới (`skill_id >= 35`) hoặc thay thế hiệu ứng có sẵn mà không sửa `switch`:
  ```cpp
  lt::ui::skill_fx::register_effect(35, my_custom_fx);
  ```

## 5. Ghép đấu P2P LAN không cần nút BOOT

- Trên cả 2 máy đang cùng mạng WiFi, vào **Đấu → Đấu P2P LAN (Tự quét & ghép)**.
- Cả 2 board sẽ tự broadcast UDP cổng `42110`, tự phân vai Host/Guest theo `device_id`, và tự vào trận khi gặp nhau.
- Nếu handshake bị rơi gói, máy sẽ tự quay lại quét tiếp cho đến khi ghép được hoặc hết 35 giây.
- Nút vật lý (`btn.boot_btn`) nay là tùy chọn (mặc định tắt nếu board profile đặt `boot_btn = -1`).
