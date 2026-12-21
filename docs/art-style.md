# Style guide pixel art (Đội F)

- **Sprite thú** 64×64 px, hiển thị 2× (128 px) trên LCD 320×240. Nhìn trực diện, đối xứng (đối thủ chỉ cần lật ngang). 10 tư thế: `idle0 idle1 blink happy sad eat sleep attack hurt win`.
- **Trứng** 64×64, 4 trạng thái: `idle wobble_l wobble_r crack`; hoa văn theo hệ (lửa, sóng, lá, tia sét, nứt đá, xoáy gió).
- **Nền** 320×240, 5 cảnh `dawn day dusk evening night` cùng bố cục, chỉ đổi bảng màu ⇒ chuyển cảnh mượt; thêm `arena` cho trận đấu.
- **Quy tắc**: viền 1 px đậm theo hệ · 3 mức sáng (sáng/gốc/tối), nguồn sáng trên-trái · mắt chibi 4×5 với điểm sáng 2×1 · má hồng · màu chủ đạo mỗi hệ không đổi qua 3 giai đoạn · mỗi giai đoạn thêm 1–2 chi tiết nhận dạng (đuôi lửa, vây, gạc lá, gai/tia sét, tinh thể, lông cánh).
- **Ngân sách màu**: mỗi sprite ≤ 256 màu (thực tế ~20) ⇒ định dạng I8 indexed trên board; tổng `assets.bin` ≈ 1.9 MB.
- **Nguồn**: `art/gen_sprites.py`, `art/gen_backgrounds.py` (sinh bằng mã ⇒ sửa bảng màu/hình rồi chạy lại là mọi nơi cập nhật). Nếu có họa sĩ: thay PNG trong `art/out/sprites` với đúng tên file, chạy `tools/pack_assets.py` và copy atlas.
