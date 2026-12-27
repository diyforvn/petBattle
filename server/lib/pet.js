'use strict';
const D = require('./data');
const B = D.B;
const STATS = D.stats; // hp atk def mag res spd

function xpTotal(L) { return L * L * L; }
function xpToNext(L) { return xpTotal(L + 1) - xpTotal(L); }
function sessionsPerLevel(L) { return B.xp.sessions_per_level.base + B.xp.sessions_per_level.per_level * L; }
function sessionXp(L) { return Math.max(1, Math.floor(xpToNext(L) / sessionsPerLevel(L))); }
function stageForLevel(l) {
  return l >= B.stage_levels[3] ? 4 : l >= B.stage_levels[2] ? 3 : l >= B.stage_levels[1] ? 2 : 1;
}

function calcStats(p) {
  const sp = D.speciesById.get(p.species);
  const nat = B.natures[p.nature] || B.natures[0];
  const out = {};
  STATS.forEach((k, i) => {
    const core = 2 * sp.base[k] + p.iv[i] + Math.floor(p.tp[i] / B.stats.tp_divisor);
    let v = Math.floor(core * p.lvl / 100);
    if (k === 'hp') v += p.lvl + 10;
    else {
      v += 5;
      if (nat.up === k) v = Math.floor(v * 1.1);
      if (nat.down === k) v = Math.floor(v * 0.9);
    }
    out[k] = v;
  });
  return out;
}

// Trả về mảng lỗi (rỗng = hợp lệ). Server KHÔNG tin snapshot từ board.
function validatePet(p) {
  const e = [];
  const isInt = (x, lo, hi) => Number.isInteger(x) && x >= lo && x <= hi;
  if (!p || typeof p !== 'object') return ['pet: không phải object'];
  if (typeof p.name !== 'string' || p.name.length < 1 || p.name.length > 16) e.push('name');
  const sp = D.speciesById.get(p.species);
  if (!sp) { e.push('species'); return e; }
  if (!isInt(p.lvl, 1, B.level_cap)) e.push('lvl');
  else if (sp.stage !== stageForLevel(p.lvl)) e.push(`stage: species stage ${sp.stage} không khớp lvl ${p.lvl}`);
  if (!Array.isArray(p.iv) || p.iv.length !== 6 || !p.iv.every(x => isInt(x, 0, B.stats.iv_max))) e.push('iv');
  if (!Array.isArray(p.tp) || p.tp.length !== 6 || !p.tp.every(x => isInt(x, 0, B.stats.tp_per_stat_cap)) ||
      p.tp.reduce((a, b) => a + b, 0) > B.stats.tp_total_cap) e.push('tp');
  if (!isInt(p.nature, 0, B.natures.length - 1)) e.push('nature');
  if (!isInt(p.bond, 0, B.care.bond_max)) e.push('bond');
  if (!Array.isArray(p.skills) || p.skills.length < 1 || p.skills.length > 4) e.push('skills: số lượng');
  else {
    const allowed = new Set((D.lines[sp.line].learnset || []).filter(([lv]) => lv <= p.lvl).map(([, id]) => id));
    const seen = new Set();
    for (const s of p.skills) {
      if (!s || !allowed.has(s.id)) e.push(`skill ${s && s.id} chưa học được`);
      else if (seen.has(s.id)) e.push(`skill ${s.id} trùng`);
      else seen.add(s.id);
      if (!s || !isInt(s.m, 0, 3)) e.push('skill mastery');
    }
  }
  return e;
}

// Bộ skill mặc định khi tạo thú/bot: 4 skill đã học, ưu tiên skill mới nhất.
function defaultSkills(species, lvl, mastery = 0) {
  const sp = D.speciesById.get(species);
  const learned = D.lines[sp.line].learnset.filter(([lv]) => lv <= lvl).map(([, id]) => id);
  const uniq = [...new Set(learned)];
  const attackers = uniq.filter(id => D.skillById.get(id).cat !== 'status');
  const pick = uniq.slice(-4);
  if (!pick.some(id => attackers.includes(id))) pick[0] = attackers[0];
  return pick.map(id => ({ id, m: mastery }));
}

module.exports = { xpTotal, xpToNext, sessionXp, stageForLevel, calcStats, validatePet, defaultSkills };
