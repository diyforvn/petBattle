# Hướng dẫn toàn tập — Linh Thú (ESP32 Tamagotchi)

Tài liệu chi tiết từ **chọn chip & cấu hình board**, **nạp firmware + `assets.bin`**, **cách chơi**, **nguồn lấy & bảng toàn bộ vật phẩm**, đến **chiến lược train/luyện tập hiệu quả nhất**.

---

## Mục lục
1. [Cấu hình Board, Chip ESP32 & LCD](#1-cấu-hình-board-chip-esp32--lcd)
2. [Build, Flash Firmware & Assets](#2-build-flash-firmware--assets)
3. [Cấu hình WiFi & Server lần đầu (AP Mode)](#3-cấu-hình-wifi--server-lần-đầu-ap-mode)
4. [Cách chơi từ A đến Z](#4-cách-chơi-từ-a-đến-z)
5. [Đấu trường (P2P LAN, PvP Server, Tập Bot)](#5-đấu-trường-p2p-lan-pvp-server-tập-bot)
6. [Vật phẩm bổ sung: lấy ở đâu & dùng khi nào?](#6-vật-phẩm-bổ-sung-lấy-ở-đâu--dùng-khi-nào)
7. [Cách kiếm Tinh Quang (TQ) nhanh nhất](#7-cách-kiếm-tinh-quang-tq-nhanh-nhất)
8. [Cách Train & xây dựng Linh Thú hiệu quả](#8-cách-train--xây-dựng-linh-thú-hiệu-quả)
9. [Hệ khắc chế, Tính cách & Tiến hóa](#9-hệ-khắc-chế-tính-cách--tiến-hóa)
10. [Xử lý lỗi thường gặp](#10-xử-lý-lỗi-thường-gặp)

---

## 1. Cấu hình Board, Chip ESP32 & LCD

Firmware sử dụng kiến trúc đa board (xem thêm [docs/BOARDS.md](docs/BOARDS.md)). Bạn có thể dùng nhiều dòng chip ESP32 và nhiều kích cỡ màn hình khác nhau — giao diện UI và hiệu ứng skill đều tự động co giãn theo `width × height`.

### 1.1. Chọn dòng chip ESP32
Mở ESP-IDF terminal tại thư mục `firmware/`:
```powershell
idf.py set-target esp32s3   # hoặc: esp32 | esp32s2 | esp32c3 | esp32c6
```

> Lưu ý: `sdkconfig.defaults` hiện bật PSRAM Octal (`CONFIG_SPIRAM_MODE_OCT=y`) và Flash 16MB cho `esp32s3`. Nếu đổi sang board khác không có PSRAM hoặc Flash nhỏ hơn (4MB/8MB), hãy kiểm tra lại mục **Serial flasher config** và **Component config → ESP PSRAM** trong `idf.py menuconfig` (và cân chỉnh `partitions.csv` — hiện `factory` 3MB + `assets` 5.5MB ≈ 8.6MB vì đã bổ sung 18 hệ thần thú mới).

### 1.2. Chọn Board trong `menuconfig`
```powershell
idf.py menuconfig
```
Vào **Linh Thu → Phần cứng & Board (hỗ trợ đa chip ESP32 & LCD) → Chọn loại Board**:

| Lựa chọn | Chip khuyến nghị | LCD / Kích cỡ | Ghi chú |
|---|---|---|---|
| `DIYFOR XZ_M` | ESP32-S3 | ILI9341 hoặc ST7789, 320×240 | Mặc định. Có I2S loa (BCLK 11, WS 12, DOUT 13), nút GPIO0 |
| `CYD ESP32-2432S028` | ESP32 | ILI9341, 320×240 | Tự gán SPI2, cảm ứng XPT2046 (CS 33, IRQ 36, MISO 39) |
| `Generic ST7789 240x240` | ESP32-S3 / C3 / C6 | ST7789, 240×240 (vuông) | Màn 1.3" / 1.54", bật đảo màu |
| `Generic ST7789 240x280` | ESP32-S3 / C3 / C6 | ST7789, 240×280 | Màn 1.69" (`offset Y = 20`) |
| `Generic ST7789 240x320` | ESP32-S3 / C3 / C6 | ST7789, 240×320 (dọc) | Màn 2.0" / 2.4" / 2.8" |
| `Generic ST7789 320x170` | ESP32-S3 / C3 / C6 | ST7789, 320×170 (ngang) | Màn 1.9" (`offset Y = 35`) |
| `Custom` | Mọi chip | 128..800 × 128..800 | Tự khai báo toàn bộ chân GPIO, driver, offset, xoay/lật, tần số SPI, I2S, nút, LED |

### 1.3. Cấu hình cảm ứng XPT2046
Vào **Linh Thu → Phần cứng & Board → Touch XPT2046**:
- Board không có cảm ứng: để `CS = -1`.
- Board có cảm ứng chia sẻ bus SPI với LCD: điền đúng `CS`, `IRQ` (`-1` nếu dùng polling), và `MISO`.
- Hiệu chuẩn khi chạm bị lệch/ngược: chỉnh `X min/max`, `Y min/max`, `swap XY`, `mirror X`, `mirror Y`.

> Chi tiết cách thêm board profile mới hoặc driver LCD mới (`ST7735`, `GC9A01`, `ILI9488`...) xem [docs/BOARDS.md](docs/BOARDS.md).

---

## 2. Build, Flash Firmware & Assets

`CMakeLists.txt` đã tự gắn `assets.bin` vào lệnh `idf.py flash` (nạp vào partition `assets` ở offset `0x310000`).

```powershell
# Build + flash + mở serial monitor
idf.py build flash monitor
```

Kiểm tra trong log serial có dòng:
```text
lt_assets: 876 asset loaded from 0x310000 (lookup=bsearch)
```
- `assets.bin` mới có **876 mục** (~5.14 MB, gồm 84 loài × 10 tư thế + 6 trứng × 4 trạng thái + 6 nền + 6 icon). Sprite > 255 màu được tự động lượng tử hóa về 255 màu (giữ nền trong suốt) và sắp xếp theo tên để tra cứu nhị phân `O(log N)`.
- Nếu vừa sửa `art/out/`, đóng gói lại bằng: `python tools/pack_assets.py`.
- Nếu báo **sai magic assets** hoặc không thấy hình linh thú, nạp tay lại `assets.bin`:
  ```powershell
  esptool.py --chip esp32s3 -p COMx write_flash 0x310000 assets.bin
  ```
- Không cần đóng gói lại `assets.bin` khi đổi kích cỡ màn hình; LVGL tự co giãn nền `320×240` và sprite `64×64`.

---

## 3. Cấu hình WiFi, Server & Cài đặt Board (LCD / AP Mode)

Có **2 cách** đổi cấu hình mà **không cần build & flash lại**:

### 3.1. Chỉnh trực tiếp trên màn hình LCD (`Thú → C.đặt`)
- **Độ sáng LCD (`10% – 100%`)** và **Âm lượng (`0% – 100%`)**: thanh trượt áp dụng ngay.
- **Công tắc nhanh (áp dụng ngay)**: `Mute`, **`Xoay 180°`** (tự đảo cả cảm ứng), **`Đảo màu LCD`**, **`Lật X / Lật Y`** (cảm ứng), **`Im khi ngủ`**.
- **Múi giờ UTC** (`-12 .. +14`, mặc định `UTC+7`).
- **WiFi SSID / Password / Server URL (`ws://IP:8080/ws`)**: chạm vào ô để mở bàn phím ảo `lv_keyboard` ngay trên LCD → bấm **`Lưu & Reboot`** để kết nối mới.
- **Vào AP Config**: mở lại chế độ phát WiFi `LinhThu_Config` để cấu hình bằng điện thoại.
- **Thông tin thiết bị**: Board, kích cỡ LCD, `data_hash`, WiFi RSSI, server status, Free Heap, Uptime.

### 3.2. Cấu hình lần đầu qua điện thoại (AP Mode)

Khi board chưa có cấu hình trong NVS, nó tự phát WiFi AP:
1. Dùng điện thoại/laptop kết nối WiFi **`LinhThu_Config`** (mật khẩu: **`linhthu123`**).
2. Mở trình duyệt truy cập **`http://192.168.4.1`**.
3. Điền **WiFi SSID**, **WiFi Password** và **Server URL** (ví dụ `ws://192.168.1.100:8080/ws`).
   - *Mẹo*: Nếu chỉ chơi **đấu P2P LAN giữa 2 board** mà không chạy server, vẫn cần kết nối chung mạng WiFi local (điền SSID/Pass WiFi nhà bạn, Server URL có thể giữ mặc định).
4. Nhấn **Lưu & Khởi động lại**.

Để chạy server local (cho chế độ PvP Server và Tập Bot):
```powershell
cd server
npm install
node index.js 8080
```
Mở `http://<IP-máy-tính>:8080` trên trình duyệt để xem sảnh đấu / trận demo.

---

## 4. Cách chơi từ A đến Z

### 4.1. Giai đoạn 1: Chọn trứng & Ấp trứng
Mỗi máy nuôi tối đa **6 linh thú** (chạm nút **Thú** ở góc trên bên phải để xem bộ sưu tập, **Bách khoa**, **Admin**, hoặc mở slot trống).
- 6 hệ trứng: **Lửa**, **Nước**, **Mộc**, **Điện**, **Đất**, **Gió**.
- **Tỉ lệ nở trứng theo độ hiếm loài**: **Thường 80% · Hiếm 15% · Cực Hiếm 5%** (trong đó 15% Hiếm chia đều cho 3 dòng hiếm của hệ đó = `5%/dòng`). Các thần thú 2 dạng (Dạng 3 → Thần Hóa) nở ra trực tiếp ở **Lv36** để hợp lệ với server.
- Nút **i** trên mỗi thẻ thú cho phép xem **thuộc tính chi tiết** (hệ, độ hiếm, tính cách, IV/TP, chỉ số thực, kỹ năng, nội tại) và **Xoá / Thả thú** (có xác nhận).
- Nút **Tỉ lệ** (màn chọn trứng) hoặc **Bách khoa** (danh sách thú) mở bảng tra cứu **84 loài** kèm tỉ lệ nở `%`, chỉ số gốc và nội tại.
- Nút **Admin** (danh sách thú) cho phép tạo thẳng bất kỳ loài nào ở level chọn sẵn (`Auto / Lv1 / Lv16 / Lv36 / Lv70 / Lv100`) mà không cần ấp trứng — dùng để test/demo.
- Thời gian ấp gốc: **600 giây (10 phút)**.
- Chạm vào trứng (hoặc nút **Gõ trứng**) để làm nứt nhanh: mỗi cú gõ giảm **30 giây**.

> [!IMPORTANT]
> **Mẹo chọn trứng có chỉ số (IV) cao**:
> Hệ thống tính độ chờ ấp dựa trên tỉ lệ `incubate_s / 600s`:
> - Chờ `< 25%` (gõ nở vội): IV mỗi chỉ số chỉ random trong khoảng **`0 – 11`**.
> - Chờ `25% – 59%`: IV random **`2 – 13`**.
> - Chờ `60% – 89%`: IV random **`5 – 15`**.
> - Chờ `≥ 90%` (chờ gần đủ 10 phút rồi hãy nở): IV random **`8 – 15`** (tỉ lệ ra thú **Đặc Biệt** / **Huyền Thoại** cao vượt trội!).
>
> Ngoài ra luôn có **25% cơ hội** đột biến 1 chỉ số tăng `+3..+6` và **15%** đột biến giảm `-2..-4`. Phân hạng phẩm chất theo tổng IV (`0–90`):
> - `< 38`: **Thường**
> - `38 – 55`: **Khá**
> - `56 – 71`: **Đặc Biệt** (có vòng hào quang vàng trên màn hình)
> - `≥ 72`: **Huyền Thoại** (hào quang xanh ngọc)

### 4.2. Giai đoạn 2: Chăm sóc hằng ngày
Thanh 5 chỉ số trên cùng (mỗi chỉ số tối đa **1000 điểm**):
1. **Đói** (`-40/giờ` khi thức, `-10/giờ` khi ngủ)
2. **Vui** (`-25/giờ` khi thức, `-5/giờ` khi ngủ)
3. **Năng lượng** (`-25/giờ` khi thức, **`+100/giờ` khi ngủ**)
4. **Sạch** (`-20/giờ` khi thức, `-5/giờ` khi ngủ)
5. **Sức khỏe** (tự giảm `-30/giờ` nếu Đói hoặc Sạch `< 150`, tụt nhanh `-80/giờ` nếu Đói = 0; tự hồi `+15/giờ` nếu Đói, Vui, Sạch đều `> 300` và không ốm).

- **Ốm (`sick`)**: xảy ra khi Sức khỏe về **0** (game **không có chết vĩnh viễn**). Khi ốm không thể Chơi / Train / Đấu — dùng **Thuốc Bổ** để chữa (hồi Sức khỏe ≥ 300 sẽ khỏi).
- **Lịch ngủ tự động (UTC+7)**: đêm **22:00 – 06:00** và trưa **13:00 – 14:00**. Đánh thức trong giờ ngủ bị phạt **-80 Vui**.
- **Ngủ thủ công**: bấm **Ngủ** bất cứ lúc nào để hồi năng lượng nhanh (`+100/giờ`, tối đa 10 giờ/lần) và nhận **XP thụ động khi ngủ** (`15%` session XP / giờ).
- **Offline gap > 15 phút**: nếu board tắt nguồn quá 15 phút, game **đóng băng thời gian** (không bị tụt đói/chết đói và không cộng XP ngủ).
- **Gắn kết (`Bond`)**: tối đa `255`, tăng `+1` mỗi lần chăm sóc/chơi/tập (tối đa `10/ngày`) và **`+2` mỗi trận đấu** (không giới hạn ngày).

### 4.3. Thanh 6 nút thao tác dưới cùng
| Nút | Chức năng |
|---|---|
| **Túi** | Mở kho vật phẩm & cửa hàng (nếu hết món, bấm vào sẽ tự mua nếu đủ TQ rồi dùng ngay) |
| **Chơi** | Tăng **+200 Vui**, tốn `-50 Năng lượng`, tăng `+1 Gắn kết` |
| **Tập** | Chọn luyện **1 trong 6 chỉ số** (tăng TP + XP) hoặc **luyện kỹ năng** (tăng Mastery + XP) qua mini-game canh vạch |
| **Đấu** | Chọn **Đấu P2P LAN**, **Đấu PvP Server**, hoặc **Tập luyện với Bot** |
| **Ngủ / Dậy** | Bật/tắt chế độ ngủ |
| **Tắm** | Dùng nhanh 1 **Xà Phòng** (`+500 Sạch`) |

---

## 5. Đấu trường (P2P LAN, PvP Server, Tập Bot)

Mỗi trận đấu theo lượt (tối đa 4 kỹ năng/thú). Khi hết PP của tất cả kỹ năng, thú sẽ dùng **Vùng Vẫy** (đánh yếu và chịu sát thương dội).

- **Đấu P2P LAN (không cần server, không cần nhấn nút BOOT)**:
  1. Đảm bảo 2 máy kết nối cùng mạng WiFi.
  2. Trên cả 2 máy, mở **Đấu → Đấu P2P LAN (Tự quét & ghép)**.
  3. 2 board tự động dò tìm qua UDP cổng `42110`, tự phân vai Host/Guest và vào trận ngay khi thấy nhau.
  4. Sau trận có thể chọn **Đấu lại**, **Đổi thú**, hoặc **Về nhà**.
- **Đấu PvP qua Server Local**: ghép trận ngẫu nhiên qua WebSocket server, tính ELO và bảng xếp hạng trên web.
- **Tập luyện với Bot (Server)**: đấu ngay với Bot cùng cấp để farm XP & Tinh Quang mọi lúc.

*Lưu ý thể lực*: mỗi trận đấu trừ `-60 Năng lượng`; thắng `+80 Vui`, thua `-40 Vui`, và luôn nhận `+2 Gắn kết`.

---

## 6. Vật phẩm bổ sung: lấy ở đâu & dùng khi nào?

### 6.1. Nguồn lấy vật phẩm
Hiện tại trong firmware có **2 nguồn** để có vật phẩm:
1. **Quà khởi đầu (tự có khi tạo game mới)**:
   - **`50` Tinh Quang (TQ)**
   - **`3` Quả Mọng** (đồ ăn)
   - **`2` Xà Phòng** (tắm rửa)
2. **Mua trực tiếp bằng Tinh Quang (TQ) trong nút `Túi`**:
   - Nếu bạn đang **còn hàng (`xN`)**: bấm vào sẽ dùng luôn 1 cái.
   - Nếu đã **hết hàng (hiện giá `...đ`)**: bấm vào sẽ **tự mua 1 cái bằng TQ và sử dụng ngay** (ví TQ và kho vật phẩm được **dùng chung cho cả 6 linh thú** trên máy).

> *Mẹo*: Nút **Tắm** ở thanh menu chính chỉ dùng Xà Phòng có sẵn trong kho; nếu báo `"Hết vật phẩm"`, hãy vào **Túi → Xà Phòng 8đ** để mua và dùng ngay.

### 6.2. Bảng toàn bộ 14 vật phẩm
| Nhóm | ID | Tên vật phẩm | Giá | Hiệu quả | Khi nào nên dùng |
|---|---:|---|---:|---|---|
| **Thức ăn** | 1 | Quả Mọng | 5 TQ | `+150 Đói`, `+10 Vui` | Tiết kiệm nhất đầu game; mỗi lần ăn còn tặng `+10%` session XP |
| **Thức ăn** | 2 | Bánh Nướng | 12 TQ | `+300 Đói` | Rẻ/điểm đói nhất (`25 Đói / 1 TQ`) — tối ưu để nuôi farm |
| **Thức ăn** | 3 | Súp Linh Thảo | 25 TQ | `+450 Đói`, `+100 Sức khỏe` | Vừa no lâu vừa hồi máu khi sắp tụt sức khỏe |
| **Thức ăn** | 4 | Mật Linh | 18 TQ | `+100 Đói`, `+200 Vui` | Hồi nhanh cả Vui lẫn Đói trước khi đi Train |
| **Chăm sóc** | 5 | Xà Phòng | 8 TQ | `+500 Sạch` | Dùng khi Sạch `< 300` (tránh `< 150` gây tụt Sức khỏe) |
| **Chăm sóc** | 6 | Bóng Cầu Vồng | 15 TQ | `+250 Vui` | Hồi Vui mà **không tốn năng lượng** (nút Chơi tốn `-50`) |
| **Chăm sóc** | 7 | Thuốc Bổ | 30 TQ | `+500 Sức khỏe` | **Bắt buộc dự trữ ít nhất 30 TQ** để chữa khi thú bị ốm |
| **Chăm sóc** | 8 | Nước Tăng Lực | 40 TQ | `+400 Năng lượng` | Giúp Train/Đấu liên tục mà không cần chờ ngủ |
| **Vitamin** | 9 | Viên Sinh Lực | 120 TQ | **`+4 TP` HP** | Cộng thẳng 4 buổi luyện HP, không tốn cooldown |
| **Vitamin** | 10 | Viên Mãnh Lực | 120 TQ | **`+4 TP` ATK** | Cho thú đánh vật lý (Lửa/Đất/Gió/Mộc) |
| **Vitamin** | 11 | Viên Giáp Thạch | 120 TQ | **`+4 TP` DEF** | Tăng chống chịu sát thương vật lý |
| **Vitamin** | 12 | Viên Linh Lực | 120 TQ | **`+4 TP` MAG** | Cho thú đánh phép (Lửa/Nước/Điện/Gió) |
| **Vitamin** | 13 | Viên Kháng Ma | 120 TQ | **`+4 TP` RES** | Tăng chống chịu sát thương phép |
| **Vitamin** | 14 | Viên Tốc Phong | 120 TQ | **`+4 TP` SPD** | Đánh trước trong giao tranh |

> **Giới hạn TP**: tối đa **`100 TP` / 1 chỉ số** và **`200 TP` tổng cộng** trên cả 6 chỉ số. Vì công thức chia 4 (`floor(TP / 4)`), cứ mỗi **4 TP = +1 điểm chỉ số gốc** (tối đa `+25` điểm gốc cho chỉ số chính hoặc `+50` điểm gốc tổng).

---

## 7. Cách kiếm Tinh Quang (TQ) nhanh nhất

Mọi nguồn thu TQ hiện tại đến từ **đấu trường** (cộng thẳng vào ví chung):

| Chế độ | Thắng | Thua | Ghi chú |
|---|---:|---:|---|
| **P2P LAN** (giữa 2 board) | **`20 + 2 × Lv địch`** TQ | `5` TQ | **Nhanh & lợi nhất!** Không cần server, chỉ cần 2 board |
| **PvP Server** | **`20 + 2 × Lv địch`** TQ | `5` TQ | Tính thêm ELO xếp hạng trên web |
| **Tập luyện Bot (Server)** | **`8 + 1 × Lv địch`** TQ | `2` TQ | Chơi một mình mọi lúc |

*Ví dụ ở Lv20*:
- Thắng 1 trận P2P/PvP nhận **`60 TQ`** (thắng 2 trận đủ mua **1 Viên Vitamin 120 TQ**).
- Thắng 1 trận Bot nhận **`28 TQ`**.

---

## 8. Cách Train & xây dựng Linh Thú hiệu quả

### 8.1. Hiểu rõ cơ chế Train (nút `Tập`)
- **Hồi chiêu (cooldown)**: **30 phút / lần** (dùng chung cho cả luyện chỉ số và luyện skill).
- **Điều kiện**: không ngủ, không ốm, **Đói ≥ 200**, và đủ năng lượng:
  - Luyện **chỉ số**: tốn **`100 Năng lượng`**, `-40 Vui` → nhận **`+1 TP`** + **`100% × mult`** session XP.
  - Luyện **kỹ năng**: tốn **`80 Năng lượng`**, `-40 Vui` → nhận **`+5 × mult` Mastery XP** + **`50% × mult`** session XP.
- **Mini-game canh vạch** quyết định hệ số nhân `mult`:
  - Vùng **XANH** (giữa): **`×1.5`** XP & Mastery
  - Vùng **VÀNG**: **`×1.1`**
  - Vùng ngoài: **`×0.8`**
- **Mốc thành thục kỹ năng (Mastery)**:
  - `Lv0 → Lv1`: `20` điểm (≈ **3 lần** bấm trúng Xanh: `3 × 7 = 21`)
  - `Lv1 → Lv2`: `60` điểm
  - `Lv2 → Lv3` (tối đa): `150` điểm
  - Mỗi cấp Mastery tăng **`+8%` sức mạnh kỹ năng** (`Lv3` = **`+24%` sát thương**!).

### 8.2. Quy trình Train tối ưu nhất (tiết kiệm thời gian & TQ)
1. **Ấp trứng kiên nhẫn**: chờ trứng gần đủ 10 phút (`≥ 90%`) mới gõ nở để lấy nền **IV `8–15`**, sau đó chọn con có **phẩm chất Đặc Biệt/Huyền Thoại** hoặc **Tính cách hợp hệ** làm thú chủ lực.
2. **Mỗi 30 phút làm 1 phiên Train đúng nhịp**:
   - Giữ `Đói ≥ 200` bằng **Bánh Nướng** (12 TQ, lời nhất) hoặc **Quả Mọng** (5 TQ).
   - Ưu tiên canh **vùng XANH (`×1.5`)** — riêng điều này đã rút ngắn gần **một nửa** số buổi cần train!
   - Trước khi đi ngủ, cho thú ăn đủ (`Đói, Vui, Sạch > 300`) rồi bật **Ngủ** để vừa hồi năng lượng vừa tự nhận XP ngủ và hồi máu.
3. **Đừng dàn trải 200 TP ra cả 6 chỉ số**:
   - Chỉ nên dồn **100 TP vào chỉ số tấn công chính + 100 TP vào Tốc độ (`SPD`)** (hoặc **HP/DEF** cho hệ Đất/Mộc).
   - Ví dụ build gợi ý theo 6 hệ:
     - **Lửa** (*Embi → Flarix → Pyrofang*): `100 MAG` + `100 SPD` (tối ưu *Hồ Ly Hỏa*, *Pyro Nova*).
     - **Nước** (*Splashu → Aquatter → Tidalord*): `100 MAG` + `100 HP` (hoặc `RES`) để trụ lâu.
     - **Mộc** (*Sproutie → Leafawn → Sylvarch*): `100 HP` + `100 ATK` (phát huy *Lưỡi Lá*, *Đại Thụ Giáng*).
     - **Điện** (*Voltik → Zapquill → Stormhedge*): `100 MAG` (hoặc `ATK`) + `100 SPD` để đánh trước gây tê.
     - **Đất** (*Pebbo → Rocklin → Terradon*): `100 ATK` + `100 HP` (hoặc `DEF`) — cực trâu.
     - **Gió** (*Puffwing → Gustral → Zephyrion*): `100 SPD` + `100 ATK/MAG` để áp đảo lượt đánh.
4. **Dùng TQ mua Vitamin đúng cách**:
   - **Không** tốn TQ mua Vitamin khi thú còn quá yếu và đang cần tiền mua Bánh Nướng/Thuốc Bổ.
   - Hãy giữ quỹ dự phòng **`≥ 50 TQ`** (1 Thuốc Bổ + 1–2 đồ ăn/xà phòng).
   - Số TQ dư ra từ **đấu P2P / PvP** dùng mua **Vitamin (120 TQ = `+4 TP`)**: mỗi viên tiết kiệm tới **4 lần cooldown = 2 giờ** train chỉ số!
5. **Tối ưu giữa "Luyện chỉ số" và "Luyện kỹ năng"**:
   - Đầu game (`Lv1 – Lv15`): ưu tiên **Luyện chỉ số** (được gấp đôi XP so với luyện skill) để nhanh tiến hóa lên cấp 2 ở `Lv16`.
   - Cuối game (khi **đã gần đạt 200 TP** nhờ đấu + mua Vitamin): chuyển **toàn bộ lượt Tập (cooldown 30') sang Luyện kỹ năng** cho các chiêu chủ lực (như *Pyro Nova*, *Sóng Thần*, *Địa Chấn*, *Lôi Trụ*, *Bão Táp*, *Đại Thụ Giáng*) vì **Mastery không mua được bằng Vitamin**!
6. **Cày Gắn kết (`Bond`) & XP bằng Đấu trường**:
   - Đấu trường **không có cooldown 30 phút**, chỉ tốn `-60 Năng lượng` mỗi trận.
   - Thắng **PvP Server** nhận **`1.5×` session XP** (ngang 1 lần train trúng Xanh); **P2P LAN** tính XP theo cấp (tối đa `2×` session XP), và cả hai đều nhận **`+2 Gắn kết`** cùng **`20 + 2 × Lv địch` TQ**.
   - Nếu có nhiều năng lượng (hoặc dùng Nước Tăng Lực), **đấu P2P/PvP là cách tăng cấp và kiếm tiền mua Vitamin nhanh nhất game**.

---

## 9. Hệ khắc chế, Tính cách & Tiến hóa

### 9.1. Bảng khắc chế 6 hệ
Sát thương khắc hệ: **`×1.6`** | Bị khắc: **`×0.7`** | Chiêu trùng hệ với thú (STAB): **`×1.5`**.

| Hệ tấn công | Khắc chế mạnh (`×1.6`) | Bị kháng (`×0.7`) |
|---|---|---|
| **Lửa** | Mộc, Gió | Nước, Đất |
| **Nước** | Lửa, Đất | Mộc, Điện |
| **Mộc** | Nước, Điện | Lửa, Gió |
| **Điện** | Nước, Gió | Mộc, Đất |
| **Đất** | Lửa, Điện | Nước, Gió |
| **Gió** | Mộc, Đất | Lửa, Điện |

### 9.2. Bảng 7 Tính cách (`±10%` chỉ số)
| Tính cách | Tăng (`+10%`) | Giảm (`-10%`) |
|---|---|---|
| Hiền lành | — | — |
| Dũng cảm | ATK | SPD |
| Điềm tĩnh | MAG | ATK |
| Nhanh nhẹn | SPD | DEF |
| Kiên định | DEF | SPD |
| Tinh anh | MAG | RES |
| Bình thản | RES | MAG |

### 9.3. Mốc tiến hóa & học kỹ năng
- **Giai đoạn 1 (Sơ sinh)**: `Lv1 – Lv15`
- **Giai đoạn 2 (Thiếu niên)**: tiến hóa ở **`Lv16`**
- **Giai đoạn 3 (Trưởng thành)**: tiến hóa ở **`Lv36`** (mở tuyệt kỹ đặc trưng của dòng).
- **Giai đoạn 4 (Thần Hóa)**: tiến hóa ở **`Lv70`** (dành cho toàn bộ 30 dòng thú).
- **Cấp tối đa**: **`Lv100`**.
- **Hệ sinh thái hiện tại**: **84 loài** / **30 dòng** (6 dòng thường, 6 dòng thần thú hiếm có đủ 4 dạng, 18 dòng thần thú đặc biệt gồm dạng 3 & Thần Hóa) và **106 kỹ năng**.

---

## 10. Xử lý lỗi thường gặp

| Triệu chứng | Nguyên nhân & Cách xử lý |
|---|---|
| Không hiện linh thú, chỉ thấy vòng tròn/bóng | Chưa flash `assets.bin` vào `0x310000`. Chạy `idf.py build flash` hoặc `esptool.py write_flash 0x310000 assets.bin`. Kiểm tra log `lt_assets`. |
| Màn hình trắng / ngược màu / lệch khung | Chọn sai loại LCD hoặc sai `offset_x/y`, `invert_color`, `rgb_order` trong `menuconfig → Linh Thu → Phần cứng & Board`. |
| Cảm ứng không nhạy hoặc lệch tọa độ | Kiểm tra `CS/IRQ/MISO` và hiệu chuẩn `X/Y min/max`, `swap XY`, `mirror X/Y` trong `menuconfig`. |
| Đấu P2P không thấy nhau | Kiểm tra cả 2 máy đang cùng 1 mạng WiFi (có chữ `W` trên góc phải HUD), không bật AP Isolation trên router, và cả 2 đều đã chọn **Đấu → Đấu P2P LAN**. |
| Báo `data_mismatch` khi đấu Server | `data/*.json` giữa firmware và server bị lệch; chạy `node tools/gen_headers.js` rồi build & flash lại firmware. |
| Không nghe thấy âm thanh | Kiểm tra board profile đã bật `audio.enabled = true` và đúng chân `BCLK/WS/DOUT`; lưu ý máy sẽ tự **tắt tiếng khi linh thú đang ngủ**. |
| Muốn đổi lại WiFi/Server | Xóa NVS (`idf.py erase-flash` hoặc xóa riêng phân vùng NVS) rồi khởi động lại để vào AP mode `LinhThu_Config`. |
