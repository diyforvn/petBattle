# Cập nhật thần thú (v2)
## Áp vào project
1. Sao lưu `art.zip`, `data.zip` cũ, thay bằng 2 file mới.
2. Sinh lại ảnh (nếu sửa): `cd art && python gen_sprites.py`
3. Thay `tools/gen_headers.js` bằng bản mới (bản cũ làm build lỗi với dữ liệu này), chạy lại rồi build.
4. Code nào giả định `line < 6` cần dùng `lt::kLineCount`.

## Đã đổi
- species.json: thêm thần thú và dạng 4 (Thần Hóa, Lv70). ID 1-18 giữ nguyên. Thêm trường `rarity`, `passive`.
- skills.json: thêm 72 chiêu (ID 35-106), chỉ dùng loại hiệu ứng đã có.
- balance.json: level_cap 100, 4 mốc tiến hóa, đề xuất tỉ lệ nở.
- atlas.png: ô 64px, 10 tư thế. atlas_legend96.png: bản nét 96px của 18 thần thú mới.

## Hiệu ứng đã thay bằng loại có sẵn
choáng/đóng băng -> tê liệt; độc -> giảm Công (30%); né +1 -> Tốc và Kháng +1; giảm chính xác -> giảm Tốc.

## Firmware/server cần làm
- [x] Kiểm tra giả định: `kLineCount` (30 dòng), 4 giai đoạn (`Lv1/16/36/70`), level cap `100`, 84 loài, 106 kỹ năng.
- [x] Mở rộng `PetSave::learned` từ `uint64_t` lên `uint64_t learned[2]` (hỗ trợ 127 skill, tránh tràn bit).
- [x] Đồng bộ `BattleEngine` C++ sang bảng `kSkillEffects` sinh tự động từ `data/skills.json` (hỗ trợ đủ 106 kỹ năng, không còn `switch` cứng).
- [x] Cập nhật `skill_fx.cc` (`kMaxSkills = 128`) kèm fallback hiệu ứng theo hệ cho kỹ năng 35..106.
- [x] Lượng tử hóa sprite > 255 màu trong `pack_assets.py`, sắp xếp bảng để `assets.cc` tìm kiếm nhị phân `O(log N)`, mở rộng partition `assets` lên `0x580000` (5.5 MB).
- [x] Đồng bộ `web/assets/atlas.png`, `web/assets/atlas.json`, `schema/pet.schema.json`, `tools/validate.js`, `server/lib/pet.js`, `server/index.js`.
- [x] Sửa `set_pose()` trong `ui.cc` dùng `kLineKeys[d->line]` (trước đó chỉ có 6 dòng gây đọc tràn bộ nhớ với 24 dòng thần thú mới).
- [x] Nở trứng theo `rarity` với tỉ lệ **80% Thường / 15% Hiếm / 5% Cực Hiếm** (mỗi hệ: 1 dòng thường 80%, 3 dòng hiếm 5%/dòng, 1 dòng cực hiếm 5%).
- [x] Chức năng **Xoá / Thả thú** (có hộp xác nhận) trong danh sách thú và màn chi tiết.
- [x] Màn **Xem thuộc tính chi tiết thú đang nuôi** (`i`), **Bách khoa 84 loài + tỉ lệ nở %**, và **nhánh Admin** (chọn thẳng bất kỳ loài nào + level preset `Auto/Lv1/Lv16/Lv36/Lv70/Lv100` để test/demo không cần ấp).
- [ ] Nội tại (`passive`) đã hiện mô tả trong UI, chưa có tác dụng trong battle engine.
- [ ] Hiệu ứng tuyệt kỹ riêng (vẽ tay) cho kỹ năng 35..106 (hiện đang dùng fallback theo hệ).
- [ ] Đấu thử cân bằng chỉ số.
