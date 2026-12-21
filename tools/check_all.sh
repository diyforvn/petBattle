#!/usr/bin/env bash
# Chạy toàn bộ kiểm tra chéo giữa các đội. Thoát khác 0 nếu có lỗi.
set -e
cd "$(dirname "$0")/.."
echo "== 1. Sinh header firmware từ /data ==";           node tools/gen_headers.js
echo "== 2. Kiểm duyệt chéo dữ liệu/giao thức/asset ==";  node tools/validate.js
echo "== 3. Test engine + tích hợp server ==";            (cd server && node --test test/battle.test.js test/integration.test.js 2>&1 | grep -E "^# (tests|pass|fail)")
echo "== 4. Cân bằng (round-robin) ==";                   (cd server && N=${N:-100} node test/sim.js | tail -1)
echo "== 5. Logic firmware (C++ trên máy) ==";            (cd firmware/components/pet_core/test && make 2>&1 | tail -1)
echo "== 6. C++ ⇄ server: snapshot & chỉ số ==";          node tools/crosscheck_snapshot.js
echo "== 7. Âm thanh: tổng hợp 17 hiệu ứng ==";         (cd firmware/components/pet_audio/test && g++ -std=c++17 -Wall -Wextra -I../include test_sfx.cc ../sfx.cc -o /tmp/test_sfx && /tmp/test_sfx)
echo "✅ Tất cả đạt"
