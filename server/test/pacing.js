'use strict';
// Đội H: ước lượng tiến độ lên cấp theo thói quen chơi (số buổi train mỗi ngày) + XP ngủ thụ động (7 giờ/đêm + 1 giờ ngủ trưa).
const { xpTotal, sessionXp } = require('../lib/pet');
const R = require('../lib/data').B.xp;
function days(perDay, target) {
  let xp = 1, d = 0, L = 1;
  while (L < target && d < 1000) {
    d++;
    const s = sessionXp(L); xp += perDay * s * 1.0 + (8 * R.sleep_xp_per_hour_ratio) * s + perDay * s * R.feed_xp_ratio;   // train + ngủ + cho ăn
    while (xp >= xpTotal(L + 1)) L++;
  }
  return d;
}
console.log('buổi train/ngày →  ngày tới Lv16 / Lv36 / Lv60');
for (const n of [3, 6, 8, 12]) console.log(String(n).padStart(8), '        ', [16, 36, 60].map(t => days(n, t)).join(' / '));
