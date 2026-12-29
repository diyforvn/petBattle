# Linh Thú — ESP32 Tamagotchi & Auto-Battler

![Linh Thú Hero Banner](docs/images/hero_banner.png)

![Platform](https://img.shields.io/badge/Platform-ESP32--S3%20%7C%20ESP32%20%7C%20C3%20%7C%20C6-blue)
![Framework](https://img.shields.io/badge/ESP--IDF-6.x-red)
![UI](https://img.shields.io/badge/UI-LVGL%209-brightgreen)
![Server](https://img.shields.io/badge/Server-Node.js%2018%2B-339933)
![Assets](https://img.shields.io/badge/Assets-876%20sprites%20%2F%205.14MB-orange)

**Linh Thú** là trò chơi nuôi thú ảo kết hợp chiến đấu theo lượt (lấy cảm hứng từ **Tamagotchi** & **Pokémon**) chạy trực tiếp trên **ESP32-S3 + LCD màu (320×240)**, hỗ trợ **đấu P2P LAN không cần server**, **đấu PvP qua WebSocket Server local**, chế độ **Tự đấu (Auto-Battle)** với **AI Q-Learning tự học lưu NVS**.

---

## 🖼️ Hình ảnh giới thiệu

### Giao diện Sàn đấu (HP + Nộ SP + Hiệu ứng chiêu + Tự đấu AI)
![Battle Arena Preview](docs/images/arena_battle_preview.png)

### 6 Dòng hệ cơ bản & 4 giai đoạn tiến hóa (`Lv1 → Lv16 → Lv36 → Thần Hóa Lv70`)
![Starters Evolution](docs/images/starters_evolution.png)

### 24 Dòng Thần Thú Hiếm (`15%`) & Cực Hiếm (`5%`) — Dạng Thần Hóa
![Legends Gallery](docs/images/legends_gallery.png)

### Bối cảnh ngày/đêm theo giờ thực & 6 loại Trứng nguyên tố
![Scenes and Eggs Preview](docs/images/scenes_preview.png)

---

## ✨ Tính năng nổi bật

### 🐾 Hệ sinh thái & Tiến hóa
- **84 loài / 30 dòng thú** thuộc 6 nguyên tố (**Lửa, Nước, Mộc, Điện, Đất, Gió**):
  - **6 dòng thường** (4 dạng tiến hóa)
  - **6 dòng thần thú hiếm** (4 dạng tiến hóa: Phượng Hoàng, Thanh Long, Kỳ Lân, Bạch Hổ, Kim Quy, Thiên Mã)
  - **18 dòng thần thú đặc biệt** (Dạng 3 & Thần Hóa)
- **4 giai đoạn tiến hóa**: `Lv1` → `Lv16` → `Lv36` → **Thần Hóa (`Lv70`)**, cấp tối đa **`Lv100`**.
- **Nở trứng theo độ hiếm loài**: **Thường `80%` · Hiếm `15%` · Cực Hiếm `5%`** (kiên nhẫn chờ ấp lâu `≥ 90%` sẽ tăng khung chỉ số IV sau khi nở).
- **Quản lý tối đa 6 linh thú / board** với ví **Tinh Quang (TQ)** và kho **14 vật phẩm** dùng chung.
- **Bách khoa 84 loài**, màn **Xem thuộc tính chi tiết** (hệ, độ hiếm, IV/TP, tính cách, gắn kết, kỹ năng, nội tại, AI IQ), nút **Xoá / Thả thú** (có xác nhận), và nhánh **Admin** tạo thẳng thú theo level preset để test/demo.

### ⚔️ Chiến đấu theo lượt, Nộ (SP) & AI Q-Learning
- **106 kỹ năng** được đồng bộ *data-driven* (`data/skills.json` → `game_data_gen.h` cho C++ và đọc trực tiếp trên Node.js server).
- **Cơ chế Đánh thường tích Nộ (`SP: 0–100`)**:
  - Nộ khởi đầu theo độ hiếm loài: Thường **`30 SP`**, Hiếm **`40 SP`**, Cực Hiếm **`55 SP`**.
  - Đánh thường (`slot = -2`) gây sát thương nhanh và hồi **`+30 SP`**; bị đánh hồi **`+10 SP`**.
  - Ra skill tiêu hao SP theo sức mạnh (`25 / 45 / 70 SP`).
- **Chế độ Tự đấu (`Tự:ON / Tự:OFF`)**: bật/tắt ngay trong sàn đấu; AI tự chọn đòn khắc hệ, kết liễu, hồi máu hoặc đánh thường tích Nộ.
- **AI Q-Learning gọn nhẹ lưu NVS**: bảng `ai_q[12][4]` (48 byte/thú) tự học qua từng trận đấu (trạng thái: `HP × SP × Khắc hệ`), giúp thú chiến đấu thông minh hơn và hiển thị chỉ số **`AI IQ: 0–100`**.
- **3 chế độ đấu**:
  - **Đấu P2P LAN (`UDP:42110`)**: 2 board tự dò và ghép trận trực tiếp qua WiFi, không cần server.
  - **Đấu PvP Server (`WebSocket`)**: ghép trận ngẫu nhiên, lưu ELO & bảng xếp hạng trên trình duyệt.
  - **Tập luyện Bot**: đấu với AI cùng cấp mọi lúc để farm XP & Tinh Quang.

### ⚙️ Cài đặt Board ngay trên LCD (không cần nạp lại firmware)
Vào **`Thú → C.đặt`** trên màn hình cảm ứng:
- Chỉnh **Độ sáng LCD (`10–100%`)**, **Âm lượng (`0–100%`)**, **Mute**, **Im khi ngủ**.
- **Xoay màn hình 180°** (tự đảo đồng bộ cảm ứng), **Lật gương LCD (`Gương X/Y`)**, **Đảo màu LCD**, **Lật cảm ứng (`C.ứng X/Y`)**.
- **Múi giờ UTC (`-12 .. +14`)**.
- Đổi **WiFi SSID / Password / Server URL** bằng bàn phím ảo `lv_keyboard` ngay trên LCD.
- Nút **Vào AP Config** (`LinhThu_Config` / `192.168.4.1`), **Reboot**, và xem **Thông tin hệ thống** (Board, `data_hash`, RSSI, Free Heap, Uptime).

---

## 🏗️ Kiến trúc hệ thống

```text
firmware/
├── main/                    # Entry point (app_main.cc), Kconfig, vòng lặp game & NVS
├── components/
│   ├── pet_core/            # Logic game thuần C++, BattleEngine (SP + AI Q-Learning), header sinh tự động
│   ├── pet_ui/              # Giao diện LVGL 9 tự co giãn, assets mmap (bsearch), hiệu ứng chiêu (skill_fx)
│   ├── pet_hal/             # Kiến trúc đa board / đa chip ESP32 / ILI9341 & ST7789 / XPT2046
│   ├── pet_net/             # WiFi, SNTP, WebSocket client & P2P LAN (UDP 42110)
│   ├── pet_audio/           # Tổng hợp âm thanh chiptune I2S (không cần file WAV/MP3)
│   └── pet_config/          # Lưu/tải cấu hình runtime trong NVS & chế độ AP Config
├── data/                    # Nguồn sự thật duy nhất: species, skills, types, items, balance JSON
├── schema/                  # JSON Schema kiểm duyệt gói tin BattlePet & PetSave
├── server/                  # Server Node.js (HTTP + WebSocket, battle engine, matchmaker, bot)
├── web/                     # Web viewer (sảnh đấu, xem trận demo, ghép cặp 2 board) & trang AP config
├── art/                     # Script Python sinh sprite pixel-art, atlas và bản xem trước
├── tools/                   # gen_headers.js, pack_assets.py, validate.js, fake_board.js
└── docs/                    # Giao thức, đa board, cốt truyện, IDF 6.x
```

### Tối ưu hiệu năng & bộ nhớ cho ESP32-S3
- **`assets.bin` lượng tử hóa & mmap trực tiếp từ Flash**: 876 mục (`5.14 MB` trên partition `assets` `5.5 MB`) được tự động lượng tử hóa về ≤ 255 màu (`I8` + alpha index 0), sắp xếp theo tên để tra cứu nhị phân `O(log N)` — không tốn RAM copy pixel.
- **Data-driven C++**: 106 kỹ năng & toàn bộ hiệu ứng phụ được sinh thành bảng `kSkillEffects` gọn nhẹ trong Flash.
- **Mở rộng bitmask kỹ năng**: `PetSave::learned[2]` (`128 bit`) hỗ trợ thoải mái 106+ kỹ năng.

---

## 🛠️ Phần cứng hỗ trợ

Mặc định cấu hình cho **ESP32-S3 (16MB Flash, 8MB PSRAM Octal)**, dễ dàng chuyển đổi trong `idf.py menuconfig → Linh Thu → Phần cứng & Board`:

| Board profile | Chip | LCD | Ghi chú |
|---|---|---|---|
| `DIYFOR XZ_M` | ESP32-S3 | ILI9341 hoặc ST7789 (320×240) | Mặc định; hỗ trợ loa I2S & tự chỉnh chiều gương cho ST7789 |
| `CYD ESP32-2432S028` | ESP32 | ILI9341 (320×240) | Có cảm ứng XPT2046 |
| `Generic ST7789` | ESP32-S3 / C3 / C6 | 240×240, 240×280, 240×320, 320×170 | Cấu hình sẵn preset offset |
| `Custom` | Mọi chip ESP32 | 128..800 × 128..800 | Tự khai báo toàn bộ chân GPIO |

> Chi tiết sơ đồ chân & cách thêm board/driver LCD mới: xem [docs/BOARDS.md](docs/BOARDS.md).

---

## 🚀 Bắt đầu nhanh

### 1. Chạy Server & Web Viewer (không cần phần cứng)
```bash
cd server
npm install
node index.js 8080
```
Mở trình duyệt: `http://localhost:8080` → nhấn **Trận demo** để xem 2 bot tự đấu.

Chạy board giả lập để test tích hợp:
```bash
node tools/fake_board.js ws://localhost:8080/ws training
```

### 2. Build & Flash Firmware lên ESP32
Yêu cầu: **ESP-IDF 6.x** (`idf.py`), **Node.js ≥ 18**, **Python 3** (có `Pillow` nếu đóng gói lại `assets.bin`).

```bash
# Nếu có chỉnh sửa dữ liệu trong /data/*.json:
node tools/gen_headers.js
node tools/validate.js

# Nếu có chỉnh sửa ảnh trong /art/out/:
python tools/pack_assets.py

# Build & nạp firmware + assets.bin
idf.py set-target esp32s3
idf.py build flash monitor
```

### 3. Cấu hình WiFi lần đầu
1. Kết nối WiFi **`LinhThu_Config`** (mật khẩu: **`linhthu123`**).
2. Mở trình duyệt **`http://192.168.4.1`**.
3. Nhập WiFi SSID, Password và Server URL (`ws://<IP-PC>:8080/ws`) → **Lưu & Khởi động lại**.
4. Những lần sau có thể đổi trực tiếp ngay trên LCD tại **`Thú → C.đặt`**.

---

## 🧪 Kiểm thử & Kiểm duyệt chéo

```bash
# Kiểm duyệt chéo dữ liệu ⇄ schema ⇄ server ⇄ web ⇄ protocol ⇄ firmware
node tools/validate.js

# Chạy toàn bộ unit test & integration test server
node --test server/test/battle.test.js server/test/integration.test.js
```

---

## 📚 Tài liệu liên quan

- [GUIDE.md](GUIDE.md) — Hướng dẫn toàn tập: cấu hình board, cách chơi, bảng 14 vật phẩm, chiến lược train & kiếm Tinh Quang.
- [SPEC.md](SPEC.md) — Tài liệu thiết kế tổng thể.
- [CAP_NHAT.md](CAP_NHAT.md) — Nhật ký cập nhật thần thú v2.
- [docs/BOARDS.md](docs/BOARDS.md) — Hướng dẫn đa board & thêm driver LCD mới.
- [docs/protocol.md](docs/protocol.md) — Đặc tả giao thức WebSocket & sự kiện chiến đấu.
- [docs/lore.md](docs/lore.md) — Cốt truyện thế giới Linh Thú.
- [docs/IDF6.md](docs/IDF6.md) — Lưu ý tương thích ESP-IDF 6.x.
- [USAGE.md](USAGE.md) — Hướng dẫn chi tiết AP mode & xử lý lỗi LCD/Touch.

## Video Demo:

https://youtu.be/AGFIk626-Eo

---
Video Demo:
https://youtu.be/AGFIk626-Eo


## 🗺️ Lộ trình tiếp theo (Roadmap)
- [ ] Kích hoạt hiệu ứng thực tế cho các nội tại (`passive`) trong chiến đấu.
- [ ] Vẽ hiệu ứng tuyệt kỹ (`skill_fx`) riêng cho 72 kỹ năng thần thú mới (ID 35–106).
- [ ] Cân bằng chỉ số giữa 30 dòng thú dựa trên thống kê trận đấu.
- [ ] Hỗ trợ đọc `assets.bin` từ thẻ nhớ microSD cho các board Flash nhỏ (4MB/8MB).
