# Linh Thú — SPEC v1 (game nuôi thú ảo trên ESP32-S3 + LCD 320×240, đấu qua web server local)

> Firmware **riêng**, không chạy cùng xiaozhi; chỉ dùng lại phần cứng của board `diyfor_xz_m` (LCD ILI9341/ST7789, touch XPT2046, loa I2S, NVS).

## 1. Kiến trúc
```
 ┌─────────────── ESP32-S3 (firmware/) ───────────────┐        LAN (WiFi)          ┌────── PC/Raspberry ──────┐
 │ pet_hal  : LCD + LVGL port + touch                 │                            │ server/ (Node.js)        │
 │ pet_core : logic thuần (thời gian thực, XP, ngủ…)  │◀──── WebSocket JSON ─────▶│  • matchmaker + bot      │
 │ pet_ui   : LVGL (màn chính, vật phẩm, train, đấu)  │   docs/protocol.md        │  • battle engine (seed)  │
 │ pet_net  : WiFi + SNTP + WS client                 │                            │  • HTTP: web/ + /data    │
 │ assets.bin (partition) ← tools/pack_assets.py      │                            │ web/ : sàn đấu (canvas)  │
 └─────────────────────────────────────────────────────┘                            └──────────────────────────┘
                  ▲ data/*.json  (nguồn sự thật duy nhất)  ▲   → tools/gen_headers.js → game_data_gen.h
```
Nguyên tắc: **một nguồn dữ liệu** (`data/`), **một battle engine** (server), **trạng thái thú nằm trên board** (chơi được khi không có server).

## 2. Quy tắc game (tất cả hằng số ở `data/balance.json`)
- **Chỉ số** (6): HP, Công, Thủ, Phép, Kháng, Tốc. `stat = ⌊(2·gốc + IV + ⌊TP/4⌋)·Lv/100⌋ + 5` (HP: `+ Lv + 10`); tính cách ±10%.
- **Hệ** (6 + Vô hệ): bảng khắc ở `data/types.json`; hệ số thật: ×1.6 / ×0.7 (khắc / bị khắc), STAB ×1.5.
- **Trận 1v1**, theo lượt; 4 skill/thú (PP, độ chính xác, ưu tiên, trạng thái bỏng/tê/ngủ, buff/debuff, hút máu, phản damage, đánh nhiều lần). Hết PP → *Vùng Vẫy*.
- **Thời gian thực** (NTP, UTC+7): đói −40/giờ khi thức, −10/giờ khi ngủ; năng lượng +100/giờ khi ngủ; ốm khi sức khỏe về 0 (không chết).
- **Ngủ**: tự động 22:00–06:00 và 13:00–14:00; người chơi cũng có thể cho ngủ chủ động (tối đa 10 giờ). Khi ngủ: hồi năng lượng + **XP thụ động = 15%/giờ của 1 buổi luyện** (ít). Đánh thức giữa giờ ngủ → thú cáu (−80 vui).
- **Board tắt / mất điện**: khoảng trống > 15 phút giữa 2 lần tick **không được tính** (không decay, không XP). Chỉ vào chế độ chạy mới tính.
- **Luyện**: hồi chiêu 30 phút, tốn năng lượng, cần không quá đói; mini-game canh nhịp nhân XP 0.8–1.5. Luyện chỉ số (+1 TP) hoặc luyện skill (thành thục 0→3, +8% sức mạnh/bậc).
- **XP**: tổng `L³`; 1 buổi luyện = `xpToNext(L) / (2 + L/6)`. Tiến độ ước tính (`server/test/pacing.js`): 8 buổi/ngày → Lv16 sau ~7 ngày, Lv36 ~20 ngày, Lv60 ~44 ngày; 3 buổi/ngày → 14 / 42 / 95 ngày.
- **Ấp trứng**: 30 phút (đổi trong balance), chạm giữ ấm −30 s, tối đa 10 lần/ngày.
- **Phần thưởng trận**: server tính (XP + Tinh Quang), board áp dụng nhưng tự chặn trên ≤ 3 buổi luyện.

## 3. Phân công đội & hợp đồng
| Đội | Sở hữu | Hợp đồng với đội khác |
|---|---|---|
| 0 Kiến trúc | `schema/`, `docs/protocol.md`, `tools/validate.js` | mọi thay đổi schema/protocol qua đội 0, tăng `v` |
| A Thiết kế | `data/*.json`, `docs/lore.md` | ID liên tục, learnset theo level, tổng chỉ số gốc 290/400/490 |
| B Firmware core | `firmware/components/pet_core` | khớp công thức server (vector test), không phụ thuộc IDF |
| C Firmware UI/HAL/Net | `pet_ui`, `pet_hal`, `pet_net`, `main` | chỉ hiển thị event server; khóa: lvgl → mutex game |
| D Server | `server/` | server không tin snapshot: `validatePet` |
| E Web | `web/` | xử lý đủ mọi event trong protocol |
| F Mỹ thuật | `art/` | 10 tư thế + 4 trạng thái trứng + 5 nền + arena |
| G Asset | `tools/pack_assets.py` | định dạng `LTAS` (xem docstring) |
| H QA | `server/test/`, `tools/check_all.sh` | sim cân bằng 38–62%, test chéo JS⇄C++ |

## 4. Cách chạy
```bash
cd server && npm install && node index.js 8080      # web: http://<ip>:8080
node tools/fake_board.js ws://localhost:8080/ws training   # board giả để thử không cần phần cứng
tools/check_all.sh                                   # toàn bộ kiểm tra chéo
# Firmware: ESP-IDF 6.1.1 (xem docs/IDF6.md): idf.py set-target esp32s3 && idf.py menuconfig (mục "Linh Thu") && idf.py build
#   flash app + assets:  esptool.py write_flash 0x<offset assets> firmware/assets.bin
```
Khi sửa `data/*.json`: chạy `node tools/gen_headers.js` (và build lại firmware) — `data_hash` lệch thì server từ chối ghép trận (`data_mismatch`).

## 5. Tiêu chí hoàn thành (Definition of Done) — hiện trạng
| Hạng mục | Trạng thái |
|---|---|
| Dữ liệu 18 dạng, 34 skill, 14 vật phẩm, 6 hệ | ✅ kiểm bằng validator (520 kiểm tra) |
| Battle engine + bot + matchmaker + chống gian lận cơ bản | ✅ 16 test, sim cân bằng đạt |
| Web sàn đấu | ✅ chạy được với server thật; ⚠ chưa xem trên trình duyệt thật (chỉ kiểm cú pháp + luồng WS) |
| pet_core (thời gian thực, ngủ, XP, tiến hóa) | ✅ 459 kiểm tra trên máy + khớp công thức server |
| Sprite/nền/icon pixel art | ✅ sinh bằng mã; ⚠ nên có họa sĩ/bạn duyệt lại thẩm mỹ |
| Firmware HAL/UI/Net/main | ⚠ **đã viết nhưng CHƯA biên dịch, CHƯA chạy trên board** (không có ESP-IDF ở đây) |
| Âm thanh (loa I2S) | ✅ phần tổng hợp 17 hiệu ứng chiptune đã test trên máy (`docs/sfx_preview.wav` để nghe thử); ⚠ driver I2S chưa chạy trên board |
| Font tiếng Việt cho LVGL | ✅ đã sinh `components/pet_ui/fonts/lt_font_vi_14.c`, nhúng vào `pet_ui` và định nghĩa `LT_HAS_VI_FONT` |
| Crossfade nền theo giờ | ✅ đã viết (2 giây, lv_anim); ⚠ chưa chạy trên board |
