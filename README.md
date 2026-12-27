# Linh Thú
Game nuôi thú ảo kiểu Pokemon/Tamagotchi cho ESP32-S3 + LCD 320×240, đấu qua web server local hoặc P2P LAN.
- **84 loài** / **30 dòng** (6 dòng hệ thường, 6 dòng thần thú hiếm, 18 dòng thần thú đặc biệt)
- **4 giai đoạn tiến hóa** (Lv1 / Lv16 / Lv36 / Thần Hóa Lv70), **cấp tối đa Lv100**
- **106 kỹ năng** (data-driven `SkillEffectDef` trên cả firmware & server)

Đọc `GUIDE.md` (hướng dẫn chơi & nạp firmware), `SPEC.md` (thiết kế), `CAP_NHAT.md` (nhật ký cập nhật thần thú v2), `docs/protocol.md` (giao thức), `docs/lore.md` (cốt truyện).
Chạy thử nhanh: `cd server && npm install && node index.js` → mở `http://localhost:8080` → "Trận demo".
