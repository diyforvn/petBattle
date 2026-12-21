# Thay đổi: Cấu hình qua WiFi AP Mode

## 📝 Tóm tắt

Thêm chức năng **cấu hình qua WiFi AP** cho phép người dùng cấu hình board Linh Thú **mà không cần build & flash lại** firmware. Board sẽ tự động chạy chế độ Access Point (AP) khi chưa có cấu hình, cho phép thiết lập các tham số qua trình duyệt web.

---

## 🎯 Điểm mới chính

### 1. Chế độ AP tự động
- **Tự kích hoạt** khi chưa có cấu hình lưu trong NVS
- **SSID**: `LinhThu_Config`
- **Password**: `linhthu123`
- **IP**: `192.168.4.1`
- **HTTP Server**: Port 80

### 2. Web Interface
- **URL**: `http://192.168.4.1`
- **Giao diện**: Trang web đơn giản, thân thiện
- **Thông tin cấu hình**:
  - WiFi SSID
  - WiFi Password
  - Server URL (WebSocket)

### 3. Lưu cấu hình vĩnh viễn
- **NVS Storage**: Cấu hình được lưu vào Non-Volatile Storage
- **Tự động load**: Khi khởi động, board sẽ load cấu hình từ NVS
- **Không mất khi tắt nguồn**: Cấu hình vẫn tồn tại sau khi restart

---

## 📁 Files được thêm/sửa

### ✨ Files mới

```
firmware/components/pet_config/
├── include/
│   ├── config.h           # Định nghĩa cấu trúc config & hàm quản lý NVS
│   └── ap_mode.h         # Khai báo hàm AP mode
├── config.cc             # Implement load/save config từ NVS
├── ap_mode.cc            # Implement AP mode + HTTP server
└── CMakeLists.txt        # Component build config

firmware/web/ap/
└── config.html           # Web interface cho AP mode

firmware/main/
├── app_main.cc           # Sửa: Thêm logic check config & khởi động AP mode
└── CMakeLists.txt        # Sửa: Thêm phụ thuộc pet_config

firmware/USAGE.md         # Cập nhật: Hướng dẫn sử dụng AP mode
firmware/CHANGES_AP_MODE.md # File này
```

---

## 🔧 Cách hoạt động

### Luồng khởi động

```
Board khởi động
    ↓
Khởi tạo NVS
    ↓
Load cấu hình từ NVS
    ↓
└── Có cấu hình?
    ├─ ✅ Có → Khởi động chế độ bình thường (kết nối WiFi + Server)
    └─ ❌ Không → Khởi động AP mode
            ↓
            Khởi tạo LCD + hiển thị UI AP
            ↓
            Khởi động WiFi AP (LinhThu_Config)
            ↓
            Khởi động HTTP Server
            ↓
            Đợi user cấu hình qua web
            ↓
            [User submit form]
            ↓
            Lưu config → NVS
            ↓
            Khởi động lại board
            ↓
            Quay lại luồng bình thường
```

---

## 🛠️ Sửa đổi chi tiết

### 1. `components/pet_config/include/config.h`

Định nghĩa cấu trúc `AppConfig` chứa:
- `wifi_ssid[33]` - Tên mạng WiFi
- `wifi_pass[65]` - Mật khẩu WiFi
- `server_url[65]` - URL WebSocket server
- `lcd_st7789` - Cấu hình LCD
- `touch_cs/irq/miso` - Cấu hình Touch
- `configured` - Flag đã cấu hình

Các hàm:
- `init_default()` - Khởi tạo config mặc định
- `load()` - Load config từ NVS
- `save()` - Save config đến NVS
- `clear()` - Xóa config
- `is_configured()` - Kiểm tra đã cấu hình

### 2. `components/pet_config/config.cc`

Implement các hàm làm việc với NVS:
- Sử dụng namespace `lt_config` trong NVS
- Load/save các trường config
- URL encode/decode cơ bản

### 3. `components/pet_config/ap_mode.cc`

Implement AP mode:
- `start_ap_mode()` - Khởi động WiFi AP + HTTP Server
- `stop_ap_mode()` - Dừng AP mode
- HTTP handlers:
  - `/` - Trang cấu hình HTML
  - `/save` - POST handler lưu config
- HTML template với JavaScript

### 4. `main/app_main.cc`

Sửa đổi:
- Thêm include `config.h`
- Thêm logic check config khi khởi động
- Nếu chưa config → khởi động AP mode + hiển thị UI
- Nếu có config → dùng config từ NVS thay cho CONFIG_*

---

## 📋 Cấu hình mặc định

| Tham số | Giá trị | Mô tả |
|---|---|---|
| AP SSID | `LinhThu_Config` | Tên AP |
| AP Password | `linhthu123` | Mật khẩu AP |
| AP IP | `192.168.4.1` | IP của AP |
| Default Server URL | `ws://192.168.1.10:8080/ws` | Server URL mặc định |

---

## 🔄 Cách reset cấu hình

### Phương pháp 1: Xóa NVS

```bash
# Xóa toàn bộ NVS
idf.py nvs-partition erase

# Khởi động lại
idf.py reset
```

### Phương pháp 2: Sử dụng menuconfig

1. Mở `idf.py menuconfig`
2. Vào **Component config** → **NVS**
3. Bật **Erase NVS on startup**
4. Build & flash
5. Khởi động sẽ xóa NVS và vào AP mode

---

## 🎨 Web Interface

### Trang cấu hình (`web/ap/config.html`)

- **Thiết kế**: Pixel art style, phối màu tím đen
- **Responsive**: Tương thích mobile & desktop
- **Tính năng**:
  - Form nhập liệu đơn giản
  - Validation client-side
  - Feedback trực quan
  - Auto-focus trường đầu tiên

### Màn hình LCD trong AP mode

Khi board ở chế độ AP, LCD sẽ hiển thị:
- Tiêu đề: "Chế độ cấu hình"
- Thông tin WiFi AP
- Địa chỉ IP
- URL truy cập

---

## 📊 Ưu điểm

✅ **Không cần build & flash**: Cấu hình có thể thay đổi bất cứ lúc nào
✅ **Không cần cáp USB**: Cấu hình qua WiFi
✅ **Người dùng thân thiện**: Giao diện web trực quan
✅ **Tương thích**: Hoạt động với tất cả thiết bị có trình duyệt
✅ **Lưu vĩnh viễn**: Cấu hình không mất khi tắt nguồn
✅ **Dễ dàng reset**: Chỉ cần xóa NVS

---

## ⚠️ Hạn chế & Lưu ý

### Hạn chế

- **Chỉ hoạt động lần đầu**: Sau khi cấu hình, board không tự vào AP mode nữa
- **Cần reset thủ công**: Để quay lại AP mode, cần xóa NVS
- **AP mode tạm thời**: Board không thể vừa là AP vừa là STA (client)

### Lưu ý

1. **Bảo mật**: AP mode không mã hóa HTTPS, chỉ nên dùng trong mạng local
2. **Mật khẩu AP**: Có thể đổi trong code (`ap_mode.cc`)
3. **IP AP**: Luôn là `192.168.4.1` (ESP32-S3 default)
4. **Cấu hình LCD/Touch**: Hiện chỉ dùng giá trị mặc định từ menuconfig

---

## 🐛 Khắc phục sự cố

### AP mode không khởi động

1. Kiểm tra log: `idf.py monitor`
2. Đảm bảo NVS được khởi tạo: `nvs_flash_init()`
3. Kiểm tra không gian NVS: `idf.py size-components`

### Không thể kết nối đến AP

1. Chắc chắn WiFi trên thiết bị được bật
2. Quét lại mạng WiFi
3. Thử kết nối với mật khẩu `linhthu123`
4. Kiểm tra khoảng cách giữa thiết bị và board

### Form submit không hoạt động

1. Kiểm tra console trình duyệt (F12)
2. Đảm bảo có kết nối Internet (nếu dùng form validation)
3. Thử tải lại trang

### Config không được lưu

1. Kiểm tra log: `idf.py monitor`
2. Xóa NVS và thử lại: `idf.py nvs-partition erase`
3. Kiểm tra quyền NVS

---

## 📚 Tài liệu liên quan

- [USAGE.md](USAGE.md) - Hướng dẫn sử dụng đầy đủ
- [SPEC.md](SPEC.md) - Thiết kế & phân công
- [ESP-IDF WiFi API](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-reference/network/esp_wifi.html)
- [ESP-IDF HTTP Server](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-reference/protocols/esp_http_server.html)

---

## 🔧 Tùy biến

### Đổi tên SSID & Password

Sửa trong `components/pet_config/ap_mode.cc`:
```cpp
start_ap_mode("Tên_AP_Của_Bạn", "mật_khẩu_của_bạn");
```

### Đổi IP AP

ESP32-S3 mặc định dùng `192.168.4.1`. Để đổi IP, thêm:
```cpp
// Trong start_ap_mode()
esp_netif_ip_info_t ip_info;
ip_info.ip.addr = ipaddr_addr("192.168.10.1");
ip_info.netmask.addr = ipaddr_addr("255.255.255.0");
ip_info.gw.addr = ipaddr_addr("192.168.10.1");
esp_netif_set_ip_info(ap_netif, &ip_info);
```

### Thêm trường cấu hình

1. Thêm trường vào `AppConfig` struct
2. Thêm load/save trong `config.cc`
3. Thêm field vào form HTML
4. Parse thêm trong POST handler

---

*Version: 1.0 - 2024*
