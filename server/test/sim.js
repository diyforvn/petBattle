'use strict';
// Đội H (QA & cân bằng): mô phỏng round-robin để kiểm tra mất cân bằng giữa 6 dòng thú.
const D = require('../lib/data');
const { simulate } = require('../lib/battle');
const { defaultSkills } = require('../lib/pet');
const N = +process.env.N || 300;
function mk(sp, lvl, mastery) {
  return { name: sp.name, species: sp.id, lvl, iv: [12, 12, 12, 12, 12, 12], tp: [34, 34, 34, 34, 34, 30], nature: 0, bond: 100,
    skills: defaultSkills(sp.id, lvl, mastery) };
}
function run(stage, lvl, mastery, quiet) {
  const sps = D.species.filter(s => s.stage === stage);
  const win = sps.map(() => 0), tot = sps.map(() => 0), turns = [];
  const M = sps.map(() => sps.map(() => 0));
  for (let i = 0; i < sps.length; i++) for (let j = 0; j < sps.length; j++) {
    if (i === j) continue;
    let w = 0;
    for (let s = 0; s < N; s++) {
      // đổi bên để loại bỏ lợi thế vị trí
      const b = (s & 1) ? simulate(mk(sps[j], lvl, mastery), mk(sps[i], lvl, mastery), s * 7919 + 13) : simulate(mk(sps[i], lvl, mastery), mk(sps[j], lvl, mastery), s * 7919 + 13);
      const iWon = (s & 1) ? b.winner === 1 : b.winner === 0;
      if (iWon) w++; turns.push(b.turn);
    }
    M[i][j] = w / N; win[i] += w; tot[i] += N;
  }
  const avgT = turns.reduce((a, b) => a + b, 0) / turns.length;
  const rows = sps.map((s, i) => ({ name: s.name, line: s.line, wr: win[i] / tot[i] }));
  if (!quiet) {
    console.log(`\n== Stage ${stage} @Lv${lvl} (mastery ${mastery}) — ${N} trận/cặp, trung bình ${avgT.toFixed(1)} lượt ==`);
    rows.forEach(r => console.log(r.name.padEnd(11), (r.wr * 100).toFixed(1).padStart(5) + '%'));
    console.log('Ma trận thắng (hàng thắng cột):');
    console.log('          ' + sps.map(s => s.line.slice(0, 5).padEnd(6)).join(''));
    M.forEach((r, i) => console.log(sps[i].line.slice(0, 5).padEnd(10) + r.map((v, j) => (i === j ? '  -   ' : (v * 100).toFixed(0).padStart(3) + '%  ')).join('')));
  }
  return { rows, avgT, M };
}
if (require.main === module) {
  const out = [run(1, 10, 0), run(2, 30, 1), run(3, 60, 2)];
  let bad = 0;
  for (const o of out) for (const r of o.rows) if (r.wr < 0.38 || r.wr > 0.62) { bad++; console.log('⚠ lệch cân bằng:', r.name, (r.wr * 100).toFixed(1) + '%'); }
  for (const o of out) if (o.avgT < 3 || o.avgT > 16) { bad++; console.log('⚠ độ dài trận bất thường:', o.avgT.toFixed(1)); }
  console.log(bad ? `\nKẾT QUẢ: ${bad} cảnh báo` : '\nKẾT QUẢ: cân bằng trong ngưỡng 38–62% ✅');
  process.exitCode = bad ? 1 : 0;
}
module.exports = { run, mk };
