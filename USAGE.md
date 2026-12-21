# Hướng dẫn sử dụng — Linh Thú (ESP32-S3 Tamagotchi)

Game nuôi thú ảo kiểu Pokemon/Tamagotchi trên ESP32-S3 + LCD 320x240, đấu qua web server local.

---

## 📋 Tóm tắt nhanh

| Thành phần | Công nghệ | Mục đích |
|---|---|---|
| **Firmware** | ESP-IDF 6.1.1 (C++) | Chạy trên board ESP32-S3, quản lý thú, giao tiếp mạng |
| **Server** | Node.js 18+ | Matchmaker, battle engine, web API |
| **Web Client** | HTML5/Canvas | Giao diện sàn đấu cho PC/Tablet |
| **Giao thức** | WebSocket (JSON) | Truyền tin nhắn giữa board ↔ server ↔ web |

---

## 🎯 Cấu trúc project

```
firmware/
├── main/
│   ├── app_main.cc          # Entry point firmware
│   └── Kconfig.projbuild    # Cấu hình mặc định (có thể override qua AP)
├── components/
│   ├── pet_core/            # Logic game (thời gian, XP, ngủ, tiến hóa)
│   ├── pet_net/             # WiFi, SNTP, WebSocket client
│   ├── pet_ui/              # LVGL interface (màn hình LCD)
│   ├── pet_hal/             # Hardware abstraction (LCD, Touch)
│   └── pet_config/          # Cấu hình runtime & AP mode ✨ MỚI
├── server/
│   ├── index.js             # Server chính (HTTP + WebSocket)
│   └── lib/                 # Battle engine, matchmaker, data validation
├── web/
│   ├── index.html           # Web client (sàn đấu)
│   └── ap/                  # Web interface cho AP mode ✨ MỚI
│       └── config.html      # Trang cấu hình
├── data/                    # Dữ liệu game (species, skills, items, balance)
├── tools/                   # Script hỗ trợ (gen headers, validate, pack assets)
└── docs/
    ├── protocol.md          # Giao thức WebSocket
    ├── IDF6.md              # Ghi chú ESP-IDF 6.x
    └── REVIEW.md            # Biên bản kiểm duyệt
```

---

## ⚙️ Cài đặt & Cấu hình

### 1. Yêu cầu phần mềm

#### Đối với Server (PC/Raspberry Pi)
- **Node.js** ≥ 18.0
- **npm** (đi kèm Node.js)
- **Python** 3.x (cho tools)

#### Đối với Firmware (ESP32-S3)
- **ESP-IDF** 6.1.1 (bắt buộc)
- **Toolchain** XCTensilica (esp32s3)
- **Git** (để clone dependencies)
- **Python** 3.x

---

## 🆕 Cấu hình qua WiFi AP (Khuyến nghị)

✨ **Tính năng mới**: Board sẽ **tự động chạy chế độ AP** nếu chưa được cấu hình. Bạn có thể cấu hình mọi thứ qua web **mà không cần build & flash lại**.

### Cách thức hoạt động

1. **Lần đầu chạy board** (hoặc sau khi xóa cấu hình):
   - Board tự động khởi động **Access Point** với tên **`LinhThu_Config`**
   - Mật khẩu: **`linhthu123`**
   - IP: **`192.168.4.1`**

2. **Kết nối từ điện thoại/máy tính**:
   ```
   WiFi: LinhThu_Config
   Password: linhthu123
   ```

3. **Mở trình duyệt và truy cập**:
   ```
   http://192.168.4.1
   ```

4. **Điền thông tin cấu hình**:
   - **WiFi SSID**: Tên mạng WiFi của bạn
   - **WiFi Password**: Mật khẩu WiFi
   - **Server URL**: Địa chỉ WebSocket server (ví dụ: `ws://192.168.1.100:8080/ws`)

5. **Nhấn "Lưu & Khởi động lại"**
   - Cấu hình được lưu vào **NVS** (Non-Volatile Storage)
   - Board tự động **khởi động lại** và kết nối đến mạng WiFi + server của bạn

### Ưu điểm

✅ **Không cần build & flash lại** sau mỗi lần đổi cấu hình
✅ **Không cần cáp USB** - cấu hình qua WiFi
✅ **Thân thiện với người dùng** - giao diện web đơn giản
✅ **Tương thích**: Hoạt động với tất cả thiết bị có trình duyệt
✅ **Lưu vĩnh viễn**: Cấu hình không mất khi tắt nguồn
✅ **Dễ dàng reset**: Chỉ cần xóa NVS

---

## ⚙️ Cấu hình qua menuconfig (Phương pháp cũ)

> ⚠️ **Chỉ dùng khi**: Bạn muốn cấu hình trước khi flash, hoặc board không thể vào chế độ AP.

### Cấu hình Server URL

1. Mở terminal trong thư mục `firmware/`
2. Chạy lệnh:
   ```bash
   idf.py set-target esp32s3
   idf.py menuconfig
   ```
3. Điều hướng: **Linh Thu** → **URL server (ws://IP:8080/ws)**
4. Nhập URL server của bạn (ví dụ: `ws://192.168.1.100:8080/ws`)
5. Lưu và thoát

> ⚠️ **Lưu ý:** Default là `ws://192.168.1.10:8080/ws`. Nếu bạn dùng **cấu hình qua AP**, giá trị này sẽ bị ghi đè.

### Cấu hình WiFi

Trong cùng menu `menuconfig`:
- **Linh Thu** → **WiFi SSID**: Tên mạng WiFi
- **Linh Thu** → **WiFi password**: Mật khẩu WiFi

### Cấu hình LCD & Touch

Trong `menuconfig` → **Linh Thu**:
- **Dùng ST7789 thay vì ILI9341**: Bật nếu board dùng ST7789
- **Touch XPT2046**: Cấu hình CS, IRQ, MISO, và các ngưỡng touch

> ⚠️ **QUAN TRỌNG**: Nếu LCD không hiển thị hoặc touch không hoạt động, hãy **kiểm tra các giá trị sau**:
> - **LCD Type**: Phải khớp với board (ILI9341 hay ST7789)
> - **Touch CS/IRQ/MISO**: Phải đúng với Schematic board
> - **X/Y Min/Max**: Phải calibrate cho board của bạn

---

## 📋 Ưu tiên cấu hình

Khi board khởi động, thứ tự ưu tiên:

1. **✅ Cấu hình từ NVS** (được lưu qua AP mode) → **Sử dụng**
2. **❌ Không có NVS** → Khởi động **AP mode** để cấu hình
3. **❌ AP mode thất bại** → Dùng giá trị từ **menuconfig**

> **Khuyến nghị**: Sử dụng **AP mode** cho lần đầu. Sau đó, cấu hình sẽ được lưu và tự động sử dụng.

---

## 🚀 Chạy thử nhanh (không cần phần cứng)

### Server + Web Client

```bash
# Từ thư mục firmware/
cd server
npm install
node index.js 8080
```

Mở trình duyệt: **http://localhost:8080**

- Nhấn "Trận demo" để xem trận đấu bot-vs-bot
- Nhấn "Ghép board" để ghép 2 board giả (nếu có fake board chạy)

### Fake Board (board giả để test)

```bash
# Từ thư mục firmware/
node tools/fake_board.js ws://localhost:8080/ws training
```

Tham số:
- `training`: Chế độ đấu tập với bot
- `pvp`: Chế độ vào hàng chờ PvP

---

## 🎮 Chạy với phần cứng thật

### 1. Build & Flash Firmware

```bash
# Từ thư mục firmware/
idf.py set-target esp32s3
idf.py build
```

Sau khi build thành công, flash lên board:

```bash
idf.py -p /dev/ttyUSB0 flash
```

> ✅ **Lưu ý:** Port `/dev/ttyUSB0` có thể khác tùy hệ thống (Windows: `COM3`, Linux: `/dev/ttyUSB0`)

---

### 2. Cấu hình ban đầu (lần đầu chạy)

Sau khi flash, **board sẽ tự động chạy chế độ AP**:

1. **Kết nối điện thoại/máy tính** đến WiFi:
   - Tên: **`LinhThu_Config`**
   - Mật khẩu: **`linhthu123`**

2. **Mở trình duyệt** và truy cập:
   ```
   http://192.168.4.1
   ```

3. **Điền thông tin**:
   - WiFi SSID: Tên mạng WiFi nhà bạn
   - WiFi Password: Mật khẩu WiFi
   - Server URL: `ws://<IP_SERVER>:8080/ws`

4. **Nhấn "Lưu & Khởi động lại"**
   - Board sẽ **tự restart** và kết nối đến mạng của bạn

---

### 3. Chạy Server

```bash
cd server
npm install
node index.js 8080
```

Hoặc chạy với port tùy chỉnh:
```bash
node index.js 3000
```

Server sẽ nghe trên **0.0.0.0:8080** (hoặc port bạn chỉ định).

---

### 4. Kết nối Board

1. Board sẽ tự động kết nối WiFi (nhờ cấu hình đã lưu)
2. Sau khi có IP, board kết nối đến server qua WebSocket
3. Trên web interface, bạn sẽ thấy board xuất hiện trong danh sách

---

## 🔧 Thay đổi cấu hình sau khi đã cấu hình

### Phương pháp 1: Qua AP mode (Khuyến nghị)

1. **Xóa cấu hình hiện tại**:
   ```bash
   idf.py nvs-partition erase
   ```
   Hoặc giữ nút boot trong khi khởi động (nếu được hỗ trợ).

2. **Khởi động lại board** → Board sẽ vào chế độ AP
3. **Cấu hình lại** qua web như lần đầu

### Phương pháp 2: Qua serial command

Kết nối serial monitor:
```bash
idf.py monitor
```

Gửi lệnh (nếu được hỗ trợ):
```
config reset
```

### Phương pháp 3: Qua menuconfig

1. Sửa cấu hình trong `menuconfig`
2. Build & flash lại firmware

---

## 🎯 Cách chơi

### Trên Board (ESP32-S3)

| Thao tác | Chức năng |
|---|---|
| Chạm vào thú | Cho ăn (nếu có thức ăn) |
| Vuốt trái/phải | Chuyển tab (Thú, Vật phẩm, Luyện, Đấu) |
| Chạm vào vật phẩm | Sử dụng vật phẩm |
| Chạm vào "Luyện" | Bắt đầu buổi luyện |
| Chạm vào "Đấu" | Vào hàng chờ PvP hoặc đấu tập |
| Giữ lâu trên trứng | Làm ấm trứng (giảm 30s thời gian ấp) |

---

### Trên Web (PC/Tablet)

| Chức năng | Mô tả |
|---|---|
| **Trận demo** | Xem trận đấu bot-vs-bot (không cần board) |
| **Ghép board** | Ghép tay 2 board đang rảnh để đấu PvP |
| **Đấu tập** | Cho 1 board đấu với bot |
| **Lobby** | Xem danh sách board đang online, trận đấu đang diễn ra |

---

## 📊 Cơ chế game

### Chỉ số thú

6 chỉ số chính: **HP, Công, Thủ, Phép, Kháng, Tốc**

Công thức tính:
```
stat = floor((2 * base + IV + floor(TP/4)) * Level/100) + 5
HP = floor((2 * base + IV + floor(TP/4)) * Level/100) + Level + 10
```

- **TP (Training Points)**: Điểm luyện tập, max 200
- **IV**: Điểm cá nhân, ngẫu nhiên 0-15
- **Tính cách**: ±10% tác động lên chỉ số

---

### Thời gian thực

- **Đói**: -40/giờ khi thức, -10/giờ khi ngủ
- **Năng lượng**: +100/giờ khi ngủ
- **Ngủ tự động**: 22:00-06:00 và 13:00-14:00 (UTC+7)
- **Cho ngủ thủ công**: Tối đa 10 giờ
- **Khoảng trống > 15 phút**: Không tính decay/XP (board tắt hoăc mất điện)

---

### Luyện tập

- **Thời gian hồi chiêu**: 30 phút
- **Tốn**: 100 năng lượng (luyện chỉ số) hoặc 80 năng lượng (luyện skill)
- **Mini-game**: Canh nhịp nhân XP 0.8-1.5x
- **Kết quả**: +1 TP (chỉ số) hoặc +8% sức mạnh/bậc (skill)

---

### Đấu trận

- **Thể loại**: PvP (1v1) hoặc Training (với bot)
- **Luật**: Theo lượt, 4 skill/thú
- **PP (Power Points)**: Mỗi skill có PP, hết PP → Vùng Vẫy (đánh yếu)
- **Trạng thái**: Bỏng, tê liệt, ngủ, buff/debuff
- **Phần thưởng**: XP + Tinh Quang (tùy level đối thủ, thắng/thua)

---

### Hệ thống

| Hệ | Khắc | Bị khắc |
|---|---|---|
| Lửa | Mộc, Gió | Nước, Đất |
| Nước | Lửa, Đất | Mộc, Điện |
| Mộc | Nước, Điện | Lửa, Gió |
| Điện | Nước, Gió | Mộc, Đất |
| Đất | Lửa, Điện | Nước, Gió |
| Gió | Mộc, Đất | Lửa, Điện |

- **STAB (Same Type Attack Bonus)**: +50% sát thương
- **Hệ số khắc**: ×1.6, **Bị khắc**: ×0.7

---

### Tiến hóa

| Giai đoạn | Level | Mô tả |
|---|---|---|
| Trứng | - | Ấp 30 phút (có thể làm ấm giảm thời gian) |
| Sơ sinh | Lv1-15 | Giai đoạn đầu |
| Thiếu niên | Lv16-35 | Tiến hóa lần 1 |
| Trưởng thành | Lv36+ | Tiến hóa lần 2, học tuyệt kỹ |

---

## 🛠️ Quản lý dữ liệu

### Cập nhật dữ liệu game

Khi sửa file trong `data/*.json`:

```bash
# Sinh header cho firmware
node tools/gen_headers.js

# Build lại firmware
idf.py build
```

> ⚠️ **Quan trọng**: Board và server phải có cùng `data_hash`. Nếu lệch, board sẽ bị từ chối ghép trận (`data_mismatch`).

---

### Kiểm tra dữ liệu

```bash
# Kiểm tra toàn bộ
./tools/check_all.sh

# Validate dữ liệu
node tools/validate.js

# Kiểm tra cross-check snapshot
node tools/crosscheck_snapshot.js
```

---

## 🔧 Khắc phục sự cố

### Board không vào được AP mode

1. **Kiểm tra log**:
   ```bash
   idf.py monitor
   ```
2. **Xóa NVS**:
   ```bash
   idf.py nvs-partition erase
   idf.py reset
   ```
3. **Kiểm tra WiFi**: Đảm bảo board không kết nối được mạng nào

### AP mode không hoạt động

1. Kiểm tra WiFi AP có bị chặn không
2. Thử kết nối lại sau 10 giây
3. Kiểm tra log `idf.py monitor` để xem lỗi

### Không thể lưu cấu hình

1. Kiểm tra không gian NVS:
   ```bash
   idf.py size-components
   ```
2. Xóa NVS và thử lại:
   ```bash
   idf.py nvs-partition erase
   ```

### Server không khởi động

```bash
# Kiểm tra port đã bị chiếm
netstat -tuln | grep 8080

# Giải phóng port
lsof -ti:8080 | xargs kill -9
```

---

### Board không kết nối WiFi

1. Kiểm tra **SSID** và **password** (qua AP mode hoặc menuconfig)
2. Kiểm tra tín hiệu WiFi (board cần gần router)
3. Kiểm tra log trên serial monitor:
   ```bash
   idf.py monitor
   ```
4. **Thử lại với AP mode**: Xóa cấu hình và cấu hình lại

---

### Board không kết nối Server

1. Kiểm tra **Server URL** (qua AP mode hoặc menuconfig)
2. Kiểm tra server đang chạy:
   ```bash
   curl http://localhost:8080
   ```
3. Kiểm tra IP của board (xem log `idf.py monitor`)
4. Kiểm tra kết nối mạng giữa board và server

---

### Data mismatch

Lỗi này xảy ra khi `data_hash` của board ≠ server:

1. Kiểm tra hash trên server:
   ```bash
   node -e "const D=require('./server/lib/data'); console.log(D.hash)"
   ```
2. Kiểm tra hash trên board (xem log khi khởi động)
3. Nếu lệch, rebuild firmware sau khi sinh headers:
   ```bash
   node tools/gen_headers.js
   idf.py build
   idf.py flash
   ```

---

## 🐛 Debug LCD & Touch

### ❌ **Vấn đề: LCD không hiển thị gì**

#### Kiểm tra kết nối phần cứng

1. **Kiểm tra cáp nối**:
   - LCD ↔ ESP32-S3: MOSI, CLK, CS, DC, RST, BL
   - Đảm bảo tất cả chân đều được nối đúng

2. **Kiểm tra nguồn**:
   - LCD có được cấp nguồn 3.3V/5V không?
   - Backlight có bật không?

3. **Kiểm tra board**:
   - Board có phải là ESP32-S3 không?
   - LCD có phải là ILI9341 hoặc ST7789 không?

#### Kiểm tra cấu hình trong menuconfig

```bash
idf.py menuconfig
```

Điều hướng đến **Linh Thu**:
- **Dùng ST7789 thay vì ILI9341**: Phải khớp với LCD bạn đang dùng
  - Nếu dùng **ILI9341** → Tắt (n)
  - Nếu dùng **ST7789** → Bật (y)

#### Kiểm tra log khởi động

```bash
idf.py monitor
```

**Tìm các dòng log sau:**
```
I (xx) lt_hal: ========================================
I (xx) lt_hal: Initializing LINH THU Hardware
I (xx) lt_hal: ========================================
I (xx) lt_hal: Configuration:
I (xx) lt_hal:   LCD Type: ILI9341
I (xx) lt_hal:   LCD Size: 320x240
I (xx) lt_hal:   LCD Pins: BL=16, MOSI=18, CLK=17, DC=3, RST=46, CS=10
I (xx) lt_hal: Initializing backlight...
I (xx) lt_hal: Backlight initialized
I (xx) lt_hal: Initializing SPI3 bus...
I (xx) lt_hal: SPI3 bus initialized successfully
I (xx) lt_hal: Creating LCD panel IO...
I (xx) lt_hal: LCD panel IO created
I (xx) lt_hal: Creating LCD panel...
I (xx) lt_hal: Using ILI9341 panel with BGR color order
I (xx) lt_hal: LCD panel created, resetting...
I (xx) lt_hal: Initializing LCD panel...
I (xx) lt_hal: LCD panel initialized
I (xx) lt_hal: LCD display turned ON
I (xx) lt_hal: Initializing LVGL port...
I (xx) lt_hal: LVGL port initialized
I (xx) lt_hal: Adding LVGL display...
I (xx) lt_hal: LVGL display added successfully
```

**Nếu thấy lỗi:**
```
E (xx) lt_hal: spi_bus_initialize failed: -1 (ESP_ERR_INVALID_ARG)
```
→ **Vấn đề**: Cấu hình SPI không đúng. Kiểm tra PIN MOSI, CLK.

```
E (xx) lt_hal: esp_lcd_new_panel_ili9341 failed
```
→ **Vấn đề**: LCD không phải ILI9341. Thử bật ST7789.

#### Giải pháp

1. **Kiểm tra board DIYFOR XZ_M**:
   - Board này thường dùng **ILI9341** với **SPI3**
   - PIN: MOSI=18, CLK=17, CS=10, DC=3, RST=46, BL=16

2. **Thử đổi màu sắc**:
   - ILI9341 thường dùng **BGR**
   - ST7789 thường dùng **RGB**

3. **Kiểm tra backlight**:
   - Nếu LCD tối đen hoàn toàn, có thể backlight chưa bật
   - Kiểm tra `LT_LCD_BL` GPIO (mặc định là GPIO 16)

---

### ❌ **Vấn đề: Touch không hoạt động**

#### Kiểm tra kết nối phần cứng

Touch XPT2046 thường dùng:
- **MOSI**: Chia sẻ với LCD (GPIO 18)
- **MISO**: GPIO 19 (mặc định) - **QUAN TRỌNG: Phải đúng!**
- **CLK**: Chia sẻ với LCD (GPIO 17)
- **CS**: GPIO -1 (không dùng) hoặc cài đặt trong menuconfig
- **IRQ**: GPIO -1 (không dùng) hoặc cài đặt trong menuconfig

#### Kiểm tra cấu hình menuconfig

```bash
idf.py menuconfig
```

Điều hướng đến **Linh Thu → Touch XPT2046**:
```
Touch XPT2046:
  CS: -1          (nếu = -1, sẽ dùng GPIO mặc định)
  IRQ: -1         (nếu = -1, sẽ dùng polling mode)
  MISO: -1        (nếu = -1, sẽ dùng GPIO 19)
  X min: 200      (cần calibrate)
  X max: 3900     (cần calibrate)
  Y min: 200      (cần calibrate)
  Y max: 3900     (cần calibrate)
  swap XY: y      (thường bật)
  mirror X: y     (thường bật)
  mirror Y: y     (thường bật)
```

#### Kiểm tra log

```bash
idf.py monitor
```

**Tìm các dòng log sau:**
```
I (xx) lt_hal: Configuring touch CS pin (GPIO X) as OUTPUT HIGH
I (xx) lt_hal: Touch CS pin set HIGH
I (xx) lt_hal: Initializing XPT2046 touch controller
I (xx) lt_hal:   CS: X, IRQ: Y, MISO: Z
I (xx) lt_hal:   X range: 200-3900, Y range: 200-3900
I (xx) lt_hal:   SWAP_XY: 1, MIRROR_X: 1, MIRROR_Y: 1
I (xx) lt_hal: Adding touch SPI device (CS=X, clock=2000000 Hz)
I (xx) lt_hal: Touch SPI device added successfully
I (xx) lt_hal: Configuring IRQ pin (GPIO Y)
I (xx) lt_hal: IRQ pin configured with pull-up
I (xx) lt_hal: Priming touch controller with dummy reads...
I (xx) lt_hal: Registering touch input device with LVGL
I (xx) lt_hal: Touch input device registered successfully
```

**Nếu thấy lỗi:**
```
E (xx) lt_hal: touch: spi_bus_add_device failed: -1
```
→ **Vấn đề**: SPI bus chưa được khởi tạo hoặc CS trùng với LCD.

```
W (xx) lt_hal: touch: add device lỗi
```
→ **Vấn đề**: SPI device cho touch bị lỗi. Kiểm tra MISO pin.

#### Kiểm tra touch hoạt động

Khi chạm vào màn hình, log sẽ hiển thị:
```
I (xx) lt_net: Touch PRESSED at (120, 150)
I (xx) lt_net: Touch RELEASED at (120, 150)
```

**Nếu không thấy log này:**
1. **Kiểm tra MISO**: XPT2046 **BẮT BUỘC** phải có MISO được nối
2. **Kiểm tra CS**: Nếu CS = -1, sẽ dùng GPIO 10 (chung với LCD CS) - **Đây là nguyên nhân phổ biến!**
3. **Thử bật IRQ**: Nếu IRQ = -1, touch sẽ dùng polling mode (chậm hơn)

#### Calibrate touch

Nếu touch hoạt động nhưng tọa độ sai, cần chỉnh các tham số:
```
X min: 200 → Thử 0
X max: 3900 → Thử 4095
Y min: 200 → Thử 0
Y max: 3900 → Thử 4095
```

Hoặc đổi:
```
swap XY: y → n (hoặc ngược lại)
mirror X: y → n
mirror Y: y → n
```

#### Giải pháp nhanh

**Đối với board DIYFOR XZ_M:**
```
CS: -1       (dùng GPIO 10, chung với LCD CS)
IRQ: -1      (không dùng IRQ)
MISO: 19     (bắt buộc phải là GPIO 19)
swap XY: y   (bật)
mirror X: y  (bật)
mirror Y: y  (bật)
```

---

### 🔍 **Log hoàn chỉnh khi khởi động thành công**

```
========================================
LINH THU - Starting...
========================================
Initializing NVS flash...
NVS flash initialized
Loading configuration from NVS...
Configuration loaded: ssid='your_wifi', server='ws://192.168.1.100:8080/ws', configured=1
Configuration found, starting normal mode
WiFi SSID: 'your_wifi', Server: 'ws://192.168.1.100:8080/ws'
Initializing hardware...
========================================
Initializing LINH THU Hardware
========================================
Configuration:
  LCD Type: ILI9341
  LCD Size: 320x240
  LCD Pins: BL=16, MOSI=18, CLK=17, DC=3, RST=46, CS=10
Initializing backlight...
Backlight initialized
Initializing SPI3 bus...
SPI3 bus initialized successfully
Creating LCD panel IO...
LCD panel IO created
Creating LCD panel...
Using ILI9341 panel with BGR color order
LCD panel created, resetting...
Initializing LCD panel...
LCD panel initialized
LCD display turned ON
Initializing LVGL port...
LVGL port initialized
Adding LVGL display...
Display config: 320x240, buffer=12800, double_buf=1, swap_bytes=1
LVGL display added successfully
Configuring touch CS pin (GPIO -1) as OUTPUT HIGH
Touch CS pin set HIGH
Initializing XPT2046 touch controller
  CS: -1, IRQ: -1, MISO: 19
  X range: 200-3900, Y range: 200-3900
  SWAP_XY: 1, MIRROR_X: 1, MIRROR_Y: 1
Adding touch SPI device (CS=10, clock=2000000 Hz)
Touch SPI device added successfully
No IRQ pin configured - will use polling mode
Priming touch controller with dummy reads...
Registering touch input device with LVGL
Touch input device registered successfully
Backlight turned ON (80%)
========================================
HARDWARE INITIALIZATION COMPLETE
========================================
Initializing WiFi...
WiFi: STA started, connecting...
WiFi: Connected! Got IP: 192.168.1.101
Initializing SNTP...
Initializing WebSocket client...
  Server URL: 'ws://192.168.1.100:8080/ws'
Starting WebSocket connection...
Network initialization complete!
NORMAL MODE ACTIVE
WiFi: your_wifi
Server: ws://192.168.1.100:8080/ws
========================================
```

---

## 🛠️ Cài đặt Touch (Calibration)

Nếu touch hoạt động nhưng không chính xác, hãy calibrate:

### Bước 1: Bật log debug

Trong `sdkconfig`, bật:
```
CONFIG_LOG_DEFAULT_LEVEL=4  # Debug level
```

Hoặc trong code, thêm:
```cpp
esp_log_level_set("lt_hal", ESP_LOG_DEBUG);
```

### Bước 2: Chạm và ghi log

Khi chạm màn hình, log sẽ hiển thị:
```
Touch: raw X=2500, raw Y=3000
Touch PRESSED at (120, 150)
```

### Bước 3: Điều chỉnh tham số

Dựa vào giá trị raw X/Y và tọa độ mong muốn, điều chỉnh:
```
CONFIG_LT_TOUCH_X_MIN=200
CONFIG_LT_TOUCH_X_MAX=3900
CONFIG_LT_TOUCH_Y_MIN=200
CONFIG_LT_TOUCH_Y_MAX=3900
```

**Ví dụ:** Nếu chạm góc trái trên (0,0) nhưng nhận được raw X=100, Y=100:
```
X_MIN = 100 (thay vì 200)
Y_MIN = 100 (thay vì 200)
```

Nếu chạm góc phải dưới (320,240) nhưng nhận được raw X=4000, Y=4000:
```
X_MAX = 4000 (thay vì 3900)
Y_MAX = 4000 (thay vì 3900)
```

---

## 🔧 Khắc phục sự cố khác

### Server không khởi động

```bash
# Kiểm tra port đã bị chiếm
netstat -tuln | grep 8080

# Giải phóng port
lsof -ti:8080 | xargs kill -9
```

---

### Board không kết nối WiFi

1. Kiểm tra **SSID** và **password** (qua AP mode hoặc menuconfig)
2. Kiểm tra tín hiệu WiFi (board cần gần router)
3. Kiểm tra log trên serial monitor:
   ```bash
   idf.py monitor
   ```
4. **Thử lại với AP mode**: Xóa cấu hình và cấu hình lại

---

### Board không kết nối Server

1. Kiểm tra **Server URL** (qua AP mode hoặc menuconfig)
2. Kiểm tra server đang chạy:
   ```bash
   curl http://localhost:8080
   ```
3. Kiểm tra IP của board (xem log `idf.py monitor`)
4. Kiểm tra kết nối mạng giữa board và server

---

### Data mismatch

Lỗi này xảy ra khi `data_hash` của board ≠ server:

1. Kiểm tra hash trên server:
   ```bash
   node -e "const D=require('./server/lib/data'); console.log(D.hash)"
   ```
2. Kiểm tra hash trên board (xem log khi khởi động)
3. Nếu lệch, rebuild firmware sau khi sinh headers:
   ```bash
   node tools/gen_headers.js
   idf.py build
   idf.py flash
   ```

---

## 📝 Giao thức WebSocket

Xem chi tiết: [docs/protocol.md](docs/protocol.md)

---

## 🎨 Thông tin bổ sung

- **Cốt truyện**: [docs/lore.md](docs/lore.md)
- **Thiết kế & Phân công**: [SPEC.md](SPEC.md)
- **ESP-IDF 6.x**: [docs/IDF6.md](docs/IDF6.md)
- **Biên bản kiểm duyệt**: [docs/REVIEW.md](docs/REVIEW.md)

---

## 💡 Tips & Tricks

### 1. Đổi IP server nhanh

Nếu server chạy trên cùng mạng, có thể:
- Dùng cáp LAN cho board có IP tĩnh
- Chạy server trên Raspberry Pi (IP tĩnh qua router)
- Dùng dịch vụ DDNS nếu muốn truy cập từ xa

### 2. Chạy nhiều server

```bash
# Server 1
node index.js 8080

# Server 2 (ở terminal khác)
node index.js 8081
```

Sau đó cấu hình board kết nối đến server mong muốn **qua AP mode**.

### 3. Reset board

**Reset hoàn toàn** (xóa game + cấu hình):
```bash
idf.py erase-flash
```

**Reset chỉ cấu hình** (giữ game):
```bash
idf.py nvs-partition erase
```

**Reset chỉ game** (giữ cấu hình):
- Xóa file save trong menu game

### 4. Monitor serial

```bash
idf.py monitor
```

Hoặc với baud rate cụ thể:
```bash
idf.py monitor -b 115200
```

### 5. Xem log chi tiết

Để xem tất cả log debug:
```bash
idf.py monitor -v
```

Hoặc đổi level log trong code:
```cpp
esp_log_level_set("*", ESP_LOG_DEBUG);  // Tất cả log
esp_log_level_set("lt_hal", ESP_LOG_DEBUG);  // Chỉ log HAL
esp_log_level_set("lt_net", ESP_LOG_DEBUG);  // Chỉ log Network
```

---

## 📊 Thống kê & Cân bằng

- **Tốc độ luyện**: 8 buổi/ngày → Lv16 sau ~7 ngày, Lv36 ~20 ngày, Lv60 ~44 ngày
- **Tốc độ chậm**: 3 buổi/ngày → Lv16 ~14 ngày, Lv36 ~42 ngày, Lv60 ~95 ngày
- **Cân bằng trận đấu**: Sim đạt 38-62% (theo tools/test/)

---

## 🔄 Workflow phát triển

```
1. Sửa data/*.json
   ↓
2. node tools/gen_headers.js
   ↓
3. node tools/validate.js
   ↓
4. idf.py build
   ↓
5. idf.py flash
   ↓
6. Cấu hình qua AP mode (http://192.168.4.1)
   ↓
7. cd server && node index.js
```

---

## 📞 Hỗ trợ

Khi gặp sự cố:

1. **Kiểm tra log**: `idf.py monitor` (firmware) và console (server)
2. **Kiểm tra kết nối**: `ping` từ board đến server
3. **Kiểm tra data_hash**: Đảm bảo board và server dùng cùng version data
4. **Thử lại AP mode**: Xóa cấu hình và cấu hình lại
5. **Xem tài liệu**: [SPEC.md](SPEC.md), [docs/protocol.md](docs/protocol.md)

---

*Last updated: 2024 - Thêm chế độ AP mode & Debug LCD/Touch*
