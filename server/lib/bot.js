'use strict';
const D = require('./data');
const rng = require('./rng');
const { stageForLevel, defaultSkills } = require('./pet');
const NAMES = ['Mochi', 'Kiki', 'Bống', 'Tép', 'Susu', 'Bơ', 'Nấm', 'Cốm', 'Lụa', 'Mít', 'Sóc', 'Na'];

// Tạo thú ảo gần level của người chơi cho chế độ tập luyện / lấp chỗ trống.
function makeBot(playerLvl, seed, opts = {}) {
  const r = rng(seed);
  const lvl = Math.max(1, Math.min(D.B.level_cap, playerLvl + r.int(-3, 3)));
  const stage = stageForLevel(lvl);
  const line = opts.line != null ? opts.line : r.int(0, 5);
  const sp = D.species.find(s => s.type === line && s.stage === stage);
  const tpBudget = Math.min(D.B.stats.tp_total_cap, Math.floor(lvl * 2.5));
  const tp = [0, 0, 0, 0, 0, 0];
  for (let i = 0; i < tpBudget; i++) { const k = r.int(0, 5); if (tp[k] < D.B.stats.tp_per_stat_cap) tp[k]++; }
  return {
    name: NAMES[r.int(0, NAMES.length - 1)] + '·bot', species: sp.id, lvl,
    iv: [0, 0, 0, 0, 0, 0].map(() => r.int(6, D.B.stats.iv_max)), tp,
    nature: r.int(0, D.B.natures.length - 1), bond: r.int(40, 160),
    skills: defaultSkills(sp.id, lvl, Math.min(3, Math.floor(lvl / 15))),
  };
}
module.exports = { makeBot };
