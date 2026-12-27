'use strict';
const test = require('node:test'), assert = require('node:assert');
const D = require('../lib/data');
const { Battle, simulate, typeMult } = require('../lib/battle');
const { validatePet, calcStats, defaultSkills, sessionXp, xpToNext } = require('../lib/pet');
const rewards = require('../lib/rewards');
const mk = (sp, lvl, o = {}) => ({ name: 'T', species: sp, lvl, iv: [10, 10, 10, 10, 10, 10], tp: [0, 0, 0, 0, 0, 0], nature: 0, bond: 0, skills: defaultSkills(sp, lvl, 0), ...o });

test('bảng hệ: mỗi hệ thắng 2, thua 2, hòa 1 (không tính Vô hệ)', () => {
  for (let a = 0; a < 6; a++) {
    let w = 0, l = 0, n = 0;
    for (let d = 0; d < 6; d++) { if (a === d) continue; const c = D.chart[a][d]; (c > 1 ? w++ : c < 1 ? l++ : n++); }
    assert.deepStrictEqual([w, l, n], [2, 2, 1], D.typeKey[a]);
  }
});
test('bảng hệ đối xứng: A thắng D <=> D thua A', () => {
  for (let a = 0; a < 6; a++) for (let d = 0; d < 6; d++) if (a !== d) assert.strictEqual(D.chart[a][d] > 1, D.chart[d][a] < 1);
});
test('hệ số hệ lấy từ balance', () => { assert.strictEqual(typeMult(0, 2), D.B.battle.type_super); assert.strictEqual(typeMult(0, 1), D.B.battle.type_resist); assert.strictEqual(typeMult(6, 1), 1); });
test('trận đấu xác định theo seed', () => {
  const a = simulate(mk(3, 40), mk(6, 40), 1234), b = simulate(mk(3, 40), mk(6, 40), 1234);
  assert.deepStrictEqual(a.log, b.log); assert.ok(a.over && a.winner >= 0);
});
test('mọi trận đều kết thúc, HP không âm/không vượt max', () => {
  const { stageForLevel } = require('../lib/pet');
  const fullLines = Object.keys(D.lines).filter(l => D.species.some(q => q.line === l && q.stage === 1));
  for (let s = 0; s < 200; s++) {
    const l1 = fullLines[s % fullLines.length], l2 = fullLines[(s * 7) % fullLines.length];
    const lvl = [5, 20, 40, 75, 100][s % 5];
    const st = stageForLevel(lvl);
    const sp1 = D.species.find(q => q.line === l1 && q.stage === st);
    const sp2 = D.species.find(q => q.line === l2 && q.stage === st);
    const b = simulate(mk(sp1.id, lvl), mk(sp2.id, lvl), s);
    assert.ok(b.over); b.c.forEach(c => assert.ok(c.hp >= 0 && c.hp <= c.max));
  }
});
test('lợi thế hệ: Nước (Tidalord) thắng Lửa (Pyrofang) áp đảo khi cùng cấp', () => {
  let w = 0; for (let s = 0; s < 100; s++) if (simulate(mk(6, 60), mk(3, 60), s).winner === 0) w++;
  assert.ok(w > 70, 'thắng ' + w);
});
test('skill Phấn Ngủ làm đối thủ bỏ lượt', () => {
  const sleep = D.skills.find(s => s.key === 'spore_dust').id;
  const p = mk(8, 20, { skills: [{ id: sleep, m: 0 }] });
  let slept = false;
  for (let s = 0; s < 40 && !slept; s++) { const b = new Battle(p, mk(1, 20), s); b.submit(0, 0); b.submit(1, 0); const ev = b.resolveTurn(); if (ev.some(e => e.e === 'status' && e.status === 'sleep')) slept = true; }
  assert.ok(slept);
});
test('validatePet chặn gian lận', () => {
  assert.deepStrictEqual(validatePet(mk(1, 10)), []);
  assert.ok(validatePet(mk(1, 20)).length, 'stage 1 không thể ở Lv20');
  assert.ok(validatePet(mk(1, 10, { tp: [100, 100, 100, 0, 0, 0] })).length, 'tp vượt tổng');
  assert.ok(validatePet(mk(1, 10, { iv: [99, 0, 0, 0, 0, 0] })).length);
  const pyro = D.skills.find(s => s.key === 'pyro_nova').id;
  assert.ok(validatePet(mk(1, 10, { skills: [{ id: pyro, m: 0 }] })).length, 'chưa học Pyro Nova');
  assert.ok(validatePet(mk(1, 10, { skills: [{ id: D.skills.find(s => s.key === 'splash_jet').id, m: 0 }] })).length, 'skill của dòng khác');
});
test('chỉ số tăng theo level, nature +10%/-10%', () => {
  assert.ok(calcStats(mk(3, 60)).hp > calcStats(mk(3, 36)).hp);
  const base = calcStats(mk(3, 60, { nature: 0 })), brave = calcStats(mk(3, 60, { nature: 1 }));
  assert.ok(brave.atk > base.atk && brave.spd < base.spd);
});
test('XP: thời gian lên cấp hợp lý (số buổi train/level)', () => {
  for (const L of [1, 15, 35, 59, 69, 99]) { const n = xpToNext(L) / sessionXp(L); assert.ok(n >= 2 && n <= 20, `L${L}: ${n}`); }
});
test('phần thưởng: thắng > thua; bot < PvP', () => {
  assert.ok(rewards.calc(20, 20, true, false).xp > rewards.calc(20, 20, false, false).xp);
  assert.ok(rewards.calc(20, 20, true, true).coins < rewards.calc(20, 20, true, false).coins);
});
