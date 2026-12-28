'use strict';
const D = require('./data');
const rng = require('./rng');
const { stageForLevel, defaultSkills } = require('./pet');

const NAMES = ['Mochi', 'Kiki', 'Bống', 'Tép', 'Susu', 'Bơ', 'Nấm', 'Cốm', 'Lụa', 'Mít', 'Sóc', 'Na', 'Tí', 'Bí', 'Xíu', 'Kẹo'];

function resolveSpeciesForLevel(sp, lvl) {
  const st = stageForLevel(lvl);
  // Ưu tiên đúng dòng của loài được chọn ở giai đoạn khớp với level
  const exact = D.species.find(s => s.line === sp.line && s.stage === st);
  if (exact) return exact;
  // Nếu dòng chỉ có dạng 3..4 (18 thần thú mới) thì lấy dạng thấp nhất >= stage hoặc dạng cao nhất <= stage
  const sameLine = D.species.filter(s => s.line === sp.line).sort((a, b) => a.stage - b.stage);
  if (!sameLine.length) return sp;
  const ge = sameLine.find(s => s.stage >= st);
  return ge || sameLine[sameLine.length - 1];
}

function clampLvlForSpecies(sp, lvl) {
  const minLv = D.B.stage_levels[Math.max(0, sp.stage - 1)] || 1;
  const nextLv = D.B.stage_levels[sp.stage];
  const maxLv = (sp.evolves_to && nextLv) ? nextLv - 1 : D.B.level_cap;
  return Math.max(minLv, Math.min(maxLv, lvl));
}

// Tạo thú ảo hỗ trợ đủ 84 loài / 30 dòng / Lv1..100 + chọn loài & độ khó.
// opts: { species?, line?, rarity?, exactLvl?, diff?: 'easy'|'normal'|'pro' }
function makeBot(playerLvl, seed, opts = {}) {
  const r = rng(seed);
  const diff = opts.diff || 'normal';
  const baseLvl = opts.exactLvl ? +playerLvl : (+playerLvl + r.int(-3, 3));
  let lvl = Math.max(1, Math.min(D.B.level_cap, baseLvl));
  let sp = null;

  if (opts.species && D.speciesById.has(+opts.species)) {
    const picked = D.speciesById.get(+opts.species);
    if (opts.exactLvl) {
      // Nếu người dùng chọn đúng loài cụ thể, tự kẹp level hợp lệ với stage của loài đó
      sp = picked;
      lvl = clampLvlForSpecies(sp, lvl);
    } else {
      sp = resolveSpeciesForLevel(picked, lvl);
      lvl = clampLvlForSpecies(sp, lvl);
    }
  } else if (typeof opts.line === 'string' && D.lines[opts.line]) {
    const first = D.species.find(s => s.line === opts.line);
    if (first) {
      sp = resolveSpeciesForLevel(first, lvl);
      lvl = clampLvlForSpecies(sp, lvl);
    }
  } else if (typeof opts.line === 'number' && opts.line >= 0 && opts.line < 6) {
    const cands = D.species.filter(s => s.type === opts.line);
    const pick = cands.find(s => s.stage === stageForLevel(lvl)) || cands[0];
    sp = pick || null;
  }

  if (!sp) {
    // Ngẫu nhiên trên toàn bộ 30 dòng theo tỉ lệ độ hiếm (80/15/5) nếu không chỉ định
    const hw = (D.B.rarity && D.B.rarity.hatch_weight) || { thuong: 80, hiem: 15, cuc_hiem: 5 };
    const total = hw.thuong + hw.hiem + hw.cuc_hiem;
    const roll = r.int(0, Math.max(0, total - 1));
    const wantRarity = opts.rarity || (roll < hw.cuc_hiem ? 'cuc_hiem' : roll < hw.cuc_hiem + hw.hiem ? 'hiem' : 'thuong');
    const poolLines = [...new Set(D.species.filter(s => s.rarity === wantRarity).map(s => s.line))];
    const chosenLine = poolLines.length ? poolLines[r.int(0, poolLines.length - 1)] : 'fire';
    const seedSp = D.species.find(s => s.line === chosenLine) || D.species[0];
    sp = resolveSpeciesForLevel(seedSp, lvl);
    lvl = clampLvlForSpecies(sp, lvl);
  }

  const tpMult = diff === 'pro' ? 3.5 : diff === 'easy' ? 1.0 : 2.5;
  const ivMin = diff === 'pro' ? 12 : diff === 'easy' ? 2 : 6;
  const ivMax = diff === 'pro' ? D.B.stats.iv_max : diff === 'easy' ? 11 : D.B.stats.iv_max;
  const mastery = diff === 'pro' ? 3 : diff === 'easy' ? 0 : Math.min(3, Math.floor(lvl / 20));
  const bond = diff === 'pro' ? 220 : diff === 'easy' ? 30 : r.int(40, 160);

  const tpBudget = Math.min(D.B.stats.tp_total_cap, Math.floor(lvl * tpMult));
  const tp = [0, 0, 0, 0, 0, 0];
  for (let i = 0; i < tpBudget; i++) {
    const k = r.int(0, 5);
    if (tp[k] < D.B.stats.tp_per_stat_cap) tp[k]++;
  }

  return {
    name: (opts.label || sp.name) + (diff === 'pro' ? '·PRO' : '·bot'),
    species: sp.id,
    lvl,
    iv: [0, 0, 0, 0, 0, 0].map(() => r.int(ivMin, ivMax)),
    tp,
    nature: r.int(0, D.B.natures.length - 1),
    bond,
    skills: defaultSkills(sp.id, lvl, mastery),
  };
}

module.exports = { makeBot, resolveSpeciesForLevel, clampLvlForSpecies };
