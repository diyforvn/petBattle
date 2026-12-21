'use strict';
// Sinh header C++ cho firmware từ /data (nguồn sự thật duy nhất) + vector test chéo JS⇄C++.
const fs = require('fs'), path = require('path');
const D = require('../server/lib/data');
const P = require('../server/lib/pet');
const rng = require('../server/lib/rng');
const OUT = path.join(__dirname, '..', 'components', 'pet_core', 'include');
const B = D.B, esc = s => JSON.stringify(s);
const lineIdx = D.typeKey.slice(0, 6);
const kind = { food: 0, care: 1, vitamin: 2 }, cat = { phys: 0, magic: 1, status: 2 };
const typeIdx = k => D.typeKey.indexOf(k);
const L = [];
const w = s => L.push(s);
w('// SINH TỰ ĐỘNG bởi tools/gen_headers.js từ /data/*.json — KHÔNG SỬA TAY.');
w('#pragma once\n#include <stdint.h>\nnamespace lt {');
w(`constexpr const char* kDataHash = ${esc(D.hash)};`);
w(`constexpr int kSpeciesCount = ${D.species.length};`);
w(`constexpr int kSkillCount = ${D.skills.length};`);
w(`constexpr int kItemCount = ${D.items.length};`);
w('struct SpeciesDef { uint8_t id, line, stage, type, evolves_to, evolve_lvl; uint8_t base[6]; const char* name; };');
w('struct SkillDef { uint8_t id, type, cat, power, acc, pp; int8_t prio; uint8_t crit; const char* name; };');
w('struct LearnEntry { uint8_t lvl, skill; };');
w('struct ItemDef { uint8_t id, kind; uint16_t price; int16_t hunger, happy, clean, health, energy; int8_t stat; uint8_t tp; const char* key; const char* name; };');
w('constexpr SpeciesDef kSpecies[] = {');
for (const s of D.species) w(` {${s.id},${lineIdx.indexOf(s.line)},${s.stage},${s.type},${s.evolves_to},${s.evolve_lvl},{${D.stats.map(k => s.base[k]).join(',')}},${esc(s.name)}},`);
w('};');
w('constexpr SkillDef kSkills[] = {');
for (const k of D.skills) w(` {${k.id},${typeIdx(k.type)},${cat[k.cat]},${k.power},${k.acc},${k.pp},${k.prio},${k.crit},${esc(k.name)}},`);
w('};');
const maxLearn = Math.max(...Object.values(D.lines).map(l => l.learnset.length));
w(`constexpr int kMaxLearn = ${maxLearn};`);
w('constexpr LearnEntry kLearnset[6][kMaxLearn] = {');
for (const l of lineIdx) w(` {${D.lines[l].learnset.map(([a, b]) => `{${a},${b}}`).join(',')}},`);
w('};');
w('constexpr ItemDef kItems[] = {');
for (const i of D.items) w(` {${i.id},${kind[i.kind]},${i.price},${i.hunger || 0},${i.happy || 0},${i.clean || 0},${i.health || 0},${i.energy || 0},${i.stat ? D.stats.indexOf(i.stat) : -1},${i.tp || 0},${esc(i.key)},${esc(i.name)}},`);
w('};');
const N = B.needs, S = B.sleep, T = B.training, C = B.care, H = B.hatch, X = B.xp, ST = B.stats;
w('namespace bal {');
const c = (n, v) => w(`constexpr ${Number.isInteger(v) ? 'int' : 'double'} ${n} = ${v};`);
c('kLevelCap', B.level_cap); c('kStage2Lvl', B.stage_levels[1]); c('kStage3Lvl', B.stage_levels[2]);
c('kNeedMax', N.max);
for (const [i, k] of ['hunger', 'happy', 'energy', 'clean'].entries()) { c(`kAwake_${k}`, N.awake_per_hour[k]); c(`kAsleep_${k}`, N.asleep_per_hour[k]); }
c('kHealthLow', N.health_low_threshold); c('kHealthLoss', N.health_loss_per_hour); c('kHealthStarve', N.health_starve_loss_per_hour);
c('kHealthRegenThr', N.health_regen_threshold); c('kHealthRegen', N.health_regen_per_hour);
c('kNightStart', S.night_start_hour); c('kNightEnd', S.night_end_hour); c('kNapStart', S.nap_start_hour); c('kNapEnd', S.nap_end_hour);
c('kWakePenalty', S.wake_penalty_happy); c('kUtcOffsetMin', S.utc_offset_minutes); c('kMaxOfflineGapMin', S.max_offline_gap_min);
c('kForcedSleepMaxMin', 600);
c('kTrainCooldownMin', T.cooldown_min); c('kTrainCostStat', T.energy_cost_stat); c('kTrainCostSkill', T.energy_cost_skill);
c('kTrainMinHunger', T.min_hunger); c('kTrainHappyCost', T.happy_cost); c('kTpGain', T.tp_gain); c('kMasteryGain', T.mastery_gain);
w(`constexpr int kMasteryThr[3] = {${T.mastery_thresholds.join(',')}};`);
c('kBondMax', C.bond_max); c('kBondPerAction', C.bond_per_action); c('kBondDailyCap', C.bond_daily_cap); c('kBondPerBattle', C.bond_per_battle); c('kPlayHappy', C.play_happy);
c('kHatchSeconds', H.seconds); c('kWarmTapSeconds', H.warm_tap_seconds); c('kWarmTapDailyCap', H.warm_tap_daily_cap);
c('kSessionsBase', X.sessions_per_level.base); c('kSessionsPerLevel', X.sessions_per_level.per_level);
c('kFeedXpPermille', Math.round(X.feed_xp_ratio * 1000)); c('kSleepXpPermille', Math.round(X.sleep_xp_per_hour_ratio * 1000));
c('kIvMax', ST.iv_max); c('kTpPerStatCap', ST.tp_per_stat_cap); c('kTpTotalCap', ST.tp_total_cap); c('kTpDivisor', ST.tp_divisor);
c('kStartCoins', B.rewards.start_coins);
w(`constexpr int kNatureUp[7] = {${B.natures.map(n => n.up ? D.stats.indexOf(n.up) : -1).join(',')}};`);
w(`constexpr int kNatureDown[7] = {${B.natures.map(n => n.down ? D.stats.indexOf(n.down) : -1).join(',')}};`);
w('}  // namespace bal\n}  // namespace lt');
fs.writeFileSync(path.join(OUT, 'game_data_gen.h'), L.join('\n') + '\n');

// ---- vector test: server (JS) là chuẩn; C++ phải ra cùng kết quả ----
const r = rng(20261217), V = [];
V.push('// SINH TỰ ĐỘNG — vector kiểm tra chéo JS⇄C++\n#pragma once\n#include <stdint.h>\nnamespace lt_test {\nstruct StatVec { uint8_t species, lvl, nature; uint8_t iv[6], tp[6]; int expect[6]; };\nconstexpr StatVec kStatVecs[] = {');
for (let i = 0; i < 60; i++) {
  const sp = r.int(1, 18), s = D.speciesById.get(sp), lvl = s.stage === 1 ? r.int(1, 15) : s.stage === 2 ? r.int(16, 35) : r.int(36, 60);
  const iv = Array.from({ length: 6 }, () => r.int(0, 15)), tp = [0, 0, 0, 0, 0, 0]; let rem = r.int(0, 200);
  while (rem > 0) { const k = r.int(0, 5); if (tp[k] < 100) { tp[k]++; rem--; } }
  const st = P.calcStats({ species: sp, lvl, iv, tp, nature: r.int(0, 6) });
  const nat = 0; const pet = { species: sp, lvl, iv, tp, nature: 0 };
  const natId = r.int(0, 6); const real = P.calcStats({ species: sp, lvl, iv, tp, nature: natId });
  V.push(` {${sp},${lvl},${natId},{${iv}},{${tp}},{${D.stats.map(k => real[k])}}},`);
}
V.push('};\nstruct XpVec { int lvl; uint32_t total, to_next, session; };\nconstexpr XpVec kXpVecs[] = {');
for (const l of [1, 2, 5, 10, 15, 16, 20, 30, 35, 36, 45, 59, 60]) V.push(` {${l},${P.xpTotal(l)},${P.xpToNext(l)},${P.sessionXp(l)}},`);
V.push('};\n}  // namespace lt_test');
fs.writeFileSync(path.join(OUT, '..', 'test', 'test_vectors_gen.h'), V.join('\n') + '\n');
console.log('OK game_data_gen.h (hash', D.hash + ')');
