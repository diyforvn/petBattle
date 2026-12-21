# Biên bản kiểm duyệt chéo giữa các đội

Mỗi phát hiện dưới đây đến từ một lần chạy thật (sim, test, validator, biên dịch C++), không phải nhận xét suông. Chạy lại toàn bộ: `tools/check_all.sh`.

## A. Lỗi / lệch đã tìm ra và đã sửa
| # | Ai phát hiện → ai sửa | Vấn đề | Cách xử lý |
|---|---|---|---|
| 1 | H (sim) → D/A | Trận quá ngắn: **1.5–2.3 lượt**, kết quả gần như do hệ quyết định (0%/100%) | Thêm `damage_divisor=100`, hệ số hệ ×1.6/×0.7 (thay ×2/×0.5) trong `balance.json`; nay ~3.3–4.1 lượt, mỗi loài 40–61% |
| 2 | H (sim crash) → D | `typeMult` nhận tên hệ (chuỗi) thay vì chỉ số ⇒ crash | Gắn `tid` cho skill khi dựng combatant |
| 3 | 0 (thiết kế lại) → A/D | Kế hoạch ban đầu 5 chỉ số: Phép/Vật lý dùng chung Thủ ⇒ mất chiều sâu | Đổi thành **6 chỉ số** (thêm Kháng); schema, server, firmware, vector test đồng bộ |
| 4 | 0 (validator) → 0 | Regex kiểm event khớp nhầm `type: 'neutral'` | Sửa regex; validator sạch 520/520 |
| 5 | C (tự rà khóa) → C | **Nguy cơ deadlock** trong `app_main.cc`: task game giữ mutex rồi gọi `ui::` (cần khóa LVGL), trong khi callback UI giữ khóa LVGL rồi xin mutex | Quy ước thứ tự khóa *lvgl → mutex game*; UI dùng bản sao `g_view`; `refresh` nhận snapshot; UI không còn tự sửa `PetSave` (mua hàng qua action `buy_item`) |
| 6 | B (test) → B | Test pet_core có kỳ vọng sai (ngủ 7 giờ chứ không phải 8; thiếu tiền mua vitamin; thời gian bệnh quá ngắn) | Sửa test; mã sản phẩm không đổi. Cảnh báo biên dịch (`-Wmisleading-indentation`) đã dọn |
| 7 | F (xem ảnh) → F | Sprite dòng Tê tê: tinh thể nhìn như sừng; Cáo/chim cắt đỉnh khi nhảy (`win`/`happy`) | Dời tinh thể xuống hai bên lưng; hạ cao độ mào lửa/tai, giảm biên độ nhảy |

## B. Đối chiếu hợp đồng (tự động)
- Dữ liệu ⇄ schema: id loài/skill liên tục, `species max`, `lvl max`, `nature max`, thứ tự 6 chỉ số, `need max` khớp `balance.json`.
- Server ⇄ protocol.md: mọi `case`/`t:`/mã lỗi/event trong mã đều có trong tài liệu; web xử lý đủ mọi event.
- Asset ⇄ dữ liệu: 18 dạng × 10 tư thế, 6 trứng, 6 nền, tên file đúng.
- Firmware ⇄ server: `data_hash` trong `game_data_gen.h` = hash server; công thức chỉ số/XP giống hệt (60 vector sinh từ JS, 459 kiểm tra C++); 54/54 snapshot do C++ sinh qua `validatePet` và cho cùng chỉ số.

## C. Rủi ro còn mở (không giấu)
1. **Firmware HAL/UI/Net/main chưa biên dịch và chưa chạy trên board** (không có ESP-IDF ở môi trường này). Phần *logic* (`pet_core`) thì đã test trên máy. Cần build thật và sửa các lỗi API LVGL/esp_lvgl_port nếu có; đặc biệt kiểm tra định dạng ảnh `I8` (palette 256×BGRA đặt đầu dữ liệu) theo đúng phiên bản LVGL bạn dùng.
2. **Cấu hình touch** (`CS`, `IRQ`, `MISO`, mốc hiệu chuẩn) để mặc định −1/200/3900: copy từ `sdkconfig` của project xiaozhi. Bản xiaozhi còn `ESP_LOGI` trong mỗi lần đọc touch (làm chậm UI) — bản mới đã bỏ.
3. **Font tiếng Việt**: Đã sinh `components/pet_ui/fonts/lt_font_vi_14.c` từ `tools/fonts/NotoSans-Bold.ttf` (chạy `tools/make_font.sh`), nhúng vào `pet_ui` và định nghĩa `LT_HAS_VI_FONT`, vì Montserrat mặc định của LVGL không có dấu; nếu bỏ qua, chữ sẽ hiện ô vuông.
4. **Web chưa xem trên trình duyệt thật**; đã kiểm tra cú pháp JS, HTTP 200 cho mọi asset, và luồng WebSocket demo/PvP/training bằng client Node.
5. **Mỹ thuật sinh bằng mã**: nhất quán và đủ tư thế nhưng vẫn là "procedural pixel art"; nên duyệt bằng mắt, chỉnh bảng màu/hình trong `art/gen_sprites.py` hoặc thay PNG bởi họa sĩ.
6. **Mất điện < 15 phút**: khoảng đó vẫn bị tính (vì chỉ lưu `last_tick` mỗi ≤ 5 phút). Chấp nhận được; muốn chặt hơn thì giảm `max_offline_gap_min`.
7. **Bảo mật**: không xác thực thiết bị (LAN nội bộ). Server chỉ chặn dữ liệu thú bất hợp lý, không chống mạo danh `device_id`.
8. **Cân bằng** mới mô phỏng cùng level, cùng cấp tiến hóa. Chưa mô phỏng đấu chéo level/giai đoạn và hiệu ứng thành thục skill ở mọi mức.
9. **Chưa làm**: kho nhiều thú, mini-game ngoài canh nhịp, cấu hình touch thật.
10. **Âm thanh**: lõi tổng hợp đã test (17 hiệu ứng, xác định, không clip, đầu/cuối êm; nghe thử `docs/sfx_preview.wav`). Driver I2S và crossfade nền viết rồi nhưng chưa chạy trên board; âm lượng loa NoAudioCodec thực tế có thể cần chỉnh `set_volume`.
