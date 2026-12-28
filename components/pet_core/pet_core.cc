#include "pet_core.h"
#include <string.h>
#include <stdio.h>
#include <math.h>

namespace lt {
using namespace bal;

// ---------- tiện ích ----------
static uint32_t rnd(PetSave& p) { uint32_t x = p.rng ? p.rng : 0x9E3779B9u; x ^= x << 13; x ^= x >> 17; x ^= x << 5; p.rng = x; return x; }
template <class T> static T clampv(T v, T lo, T hi) { return v < lo ? lo : v > hi ? hi : v; }
static int local_min_of_day(int64_t t) { int64_t m = (t / 60 + kUtcOffsetMin) % 1440; return (int)(m < 0 ? m + 1440 : m); }
static int32_t day_key_of(int64_t t) { return (int32_t)((t + (int64_t)kUtcOffsetMin * 60) / 86400); }
bool local_is_night(int64_t t) { int h = local_min_of_day(t) / 60; return h >= kNightStart || h < kNightEnd; }
bool local_is_nap(int64_t t) { int h = local_min_of_day(t) / 60; return h >= kNapStart && h < kNapEnd; }

const SpeciesDef* species_def(int id) { return (id >= 1 && id <= kSpeciesCount) ? &kSpecies[id - 1] : nullptr; }
const SkillDef* skill_def(int id) { return (id >= 1 && id <= kSkillCount) ? &kSkills[id - 1] : nullptr; }
const ItemDef* item_def(int id) { return (id >= 1 && id <= kItemCount) ? &kItems[id - 1] : nullptr; }

int iv_sum(const PetSave& p) { int s = 0; for (int i = 0; i < 6; i++) s += p.iv[i]; return s; }
const char* rarity_name(int rarity) {
  switch (rarity) {
    case 3: return "Huyền Thoại";
    case 2: return "Đặc Biệt";
    case 1: return "Khá";
    default: return "Thường";
  }
}
const char* species_rarity_name(int rarity) {
  switch (rarity) {
    case 2: return "Cực Hiếm";
    case 1: return "Hiếm";
    default: return "Thường";
  }
}
// Tìm các loài "gốc" (stage thấp nhất của mỗi dòng) có cùng hệ & cùng độ hiếm loài.
static int collect_hatch_candidates(int type, int rarity, uint8_t out_ids[8]) {
  int n = 0;
  for (int i = 0; i < kSpeciesCount && n < 8; i++) {
    const SpeciesDef& s = kSpecies[i];
    if (s.type != type || s.rarity != rarity) continue;
    // Chỉ giữ stage thấp nhất của dòng đó
    bool has_lower = false;
    for (int j = 0; j < kSpeciesCount; j++) {
      if (kSpecies[j].line == s.line && kSpecies[j].stage < s.stage) { has_lower = true; break; }
    }
    if (!has_lower) out_ids[n++] = s.id;
  }
  return n;
}
int hatch_chance_pct(int species_id) {
  const SpeciesDef* sp = species_def(species_id);
  if (!sp) return 0;
  uint8_t cands[8];
  int n = collect_hatch_candidates(sp->type, sp->rarity, cands);
  if (n <= 0) return 0;
  int total_w = kHatchWeightThuong + kHatchWeightHiem + kHatchWeightCucHiem;
  if (total_w <= 0) return 0;
  int tier_w = (sp->rarity == 2) ? kHatchWeightCucHiem : (sp->rarity == 1) ? kHatchWeightHiem : kHatchWeightThuong;
  return (tier_w * 100) / (total_w * n);
}

int skill_sp_cost(const SkillDef* sk) {
  if (!sk) return 25;
  if (sk->cat == 2 || sk->power <= 45) return 25;
  if (sk->power <= 80) return 45;
  return 70;
}

int init_sp_for_species(int species_id) {
  const SpeciesDef* sp = species_def(species_id);
  if (!sp) return 30;
  if (sp->rarity >= 2) return 55;
  if (sp->rarity == 1) return 40;
  return 30;
}

int ai_iq(const PetSave& p) {
  int pos_sum = 0;
  for (int s = 0; s < 12; s++) {
    for (int a = 0; a < 4; a++) {
      if (p.ai_q[s][a] > 0) pos_sum += p.ai_q[s][a];
    }
  }
  int iq = 10 + (int)p.ai_battles * 2 + pos_sum / 12;
  return clampv<int>(iq, 0, 100);
}

void ai_update(PetSave& p, int state, int action, int reward) {
  if (state < 0 || state >= 12 || action < 0 || action >= 4) return;
  int v = (int)p.ai_q[state][action] + reward;
  p.ai_q[state][action] = (int8_t)clampv<int>(v, -60, 60);
}

void ai_finish_battle(PetSave& p, bool won) {
  if (p.ai_battles < 65000) p.ai_battles++;
  (void)won;
}
int calc_egg_crack(const PetSave& p) {
  if (p.phase != PH_EGG) return 0;
  int total = p.hatch_total_s ? p.hatch_total_s : kHatchSeconds;
  int pct = (total - clampv<int>(p.hatch_left_s, 0, total)) * 100 / total;
  if (pct >= 80 || p.hatch_left_s <= 60) return 3;
  if (pct >= 50 || p.egg_taps >= 6) return 2;
  if (pct >= 20 || p.egg_taps >= 2) return 1;
  return 0;
}

// ---------- công thức ----------
uint32_t xp_total(int l) { return (uint32_t)l * l * l; }
uint32_t xp_to_next(int l) { return xp_total(l + 1) - xp_total(l); }
uint32_t session_xp(int l) {
  double spl = kSessionsBase + kSessionsPerLevel * l;
  double v = floor((double)xp_to_next(l) / spl);
  return v < 1 ? 1u : (uint32_t)v;
}
int stage_for_level(int l) { return l >= kStage4Lvl ? 4 : l >= kStage3Lvl ? 3 : l >= kStage2Lvl ? 2 : 1; }

void calc_stats(const PetSave& p, int out[6]) {
  const SpeciesDef* sp = species_def(p.species);
  for (int i = 0; i < 6; i++) {
    int core = 2 * sp->base[i] + p.iv[i] + p.tp[i] / kTpDivisor;
    int v = core * p.lvl / 100;
    if (i == 0) v += p.lvl + 10;
    else {
      v += 5;
      if (kNatureUp[p.nature] == i) v = (int)floor(v * 1.1);
      if (kNatureDown[p.nature] == i) v = (int)floor(v * 0.9);
    }
    out[i] = v;
  }
}

// ---------- khởi tạo ----------
void new_game(PetSave& p, uint32_t seed) {
  memset(&p, 0, sizeof(p)); p.ver = kSaveVer; p.phase = PH_NONE; p.coins = kStartCoins; p.rng = seed ? seed : 1;
  p.inv[1] = 3;  // 3 Quả Mọng khởi đầu (item id 1)
}
bool start_egg(PetSave& p, int type, int64_t now) {
  if (type < 0 || type > 5) return false;
  p.phase = PH_EGG; p.egg_type = (uint8_t)type;
  p.hatch_total_s = kHatchSeconds; p.hatch_left_s = kHatchSeconds;
  p.incubate_s = 0; p.egg_taps = 0; p.egg_crack = 0; p.rarity = 0;
  p.last_tick = now; p.day_key = day_key_of(now); p.warm_today = 0;
  return true;
}

// ---------- level / tiến hóa / skill ----------
static void learn_due(PetSave& p, TickResult& r) {
  const SpeciesDef* sp = species_def(p.species);
  for (int i = 0; i < kMaxLearn; i++) {
    const LearnEntry& e = kLearnset[sp->line][i];
    if (e.skill == 0 || e.lvl > p.lvl) continue;
    if (has_learned(p, e.skill)) continue;
    set_learned(p, e.skill);
    if (p.nslots < 4) { p.slots[p.nslots++] = SkillSlot{e.skill, 0, 0}; }
    if (r.n_new < 4) r.new_skills[r.n_new++] = e.skill;
  }
}
static void evolve_if_due(PetSave& p, TickResult& r) {
  for (;;) {
    const SpeciesDef* sp = species_def(p.species);
    if (!sp || sp->evolves_to == 0 || p.lvl < sp->evolve_lvl) return;
    bool def_name = strcmp(p.name, sp->name) == 0;
    p.species = sp->evolves_to; r.evolved = true;
    if (def_name) { strncpy(p.name, species_def(p.species)->name, 16); p.name[16] = 0; }
  }
}
static void gain_xp(PetSave& p, uint32_t amount, TickResult& r) {
  if (p.lvl >= kLevelCap) return;
  p.xp += amount;
  while (p.lvl < kLevelCap && p.xp >= xp_total(p.lvl + 1)) { p.lvl++; r.leveled = true; }
  if (r.leveled) { evolve_if_due(p, r); learn_due(p, r); }
}
static void hatch(PetSave& p, TickResult& r) {
  // Quay gacha độ hiếm theo balance.json (mặc định 80% thường / 15% hiếm / 5% cực hiếm)
  int total_w = kHatchWeightThuong + kHatchWeightHiem + kHatchWeightCucHiem;
  int roll = (total_w > 0) ? (int)(rnd(p) % total_w) : 0;
  int target_rarity = 0;  // 0=thuong, 1=hiem, 2=cuc_hiem
  if (roll < kHatchWeightCucHiem) target_rarity = 2;
  else if (roll < kHatchWeightCucHiem + kHatchWeightHiem) target_rarity = 1;
  uint8_t cands[8];
  int nc = collect_hatch_candidates(p.egg_type, target_rarity, cands);
  if (nc == 0) nc = collect_hatch_candidates(p.egg_type, 0, cands);
  const SpeciesDef* sp = (nc > 0) ? species_def(cands[rnd(p) % nc]) : species_def(1);
  if (!sp) sp = &kSpecies[0];
  int start_lvl = (sp->stage >= 4) ? kStage4Lvl : (sp->stage == 3) ? kStage3Lvl : (sp->stage == 2) ? kStage2Lvl : 1;
  p.phase = PH_PET; p.species = sp->id; p.lvl = (uint8_t)start_lvl; p.xp = xp_total(start_lvl); p.xp_milli = 0;
  strncpy(p.name, sp->name, 16); p.name[16] = 0;
  // Tính chất lượng chỉ số sau nở theo thời gian chờ ấp (incubate_s / hatch_total_s)
  // Càng chờ lâu -> giới hạn dưới/trên của random IV càng cao; vẫn giữ random có thể cao hoặc thấp (thú đặc biệt!)
  int total_s = p.hatch_total_s ? p.hatch_total_s : kHatchSeconds;
  int waited = clampv<int>(p.incubate_s, 0, total_s);
  int pct = waited * 100 / total_s;  // 0..100
  int lo = 0, hi = 11;
  if (pct >= 90) { lo = 8; hi = kIvMax; }
  else if (pct >= 60) { lo = 5; hi = kIvMax; }
  else if (pct >= 25) { lo = 2; hi = 13; }
  else { lo = 0; hi = 11; }
  int span = hi - lo + 1;
  for (int i = 0; i < 6; i++) {
    p.iv[i] = (uint8_t)clampv<int>(lo + (int)(rnd(p) % span), 0, kIvMax);
    p.tp[i] = 0;
  }
  // Cơ hội "thú đặc biệt": đột biến 1 chỉ số cao vọt hoặc thấp bất thường (giới hạn 0..kIvMax)
  if ((rnd(p) % 100) < 25) {
    int s = rnd(p) % 6;
    int boost = 3 + (int)(rnd(p) % 4);
    p.iv[s] = (uint8_t)clampv<int>(p.iv[s] + boost, 0, kIvMax);
  }
  if ((rnd(p) % 100) < 15) {
    int s = rnd(p) % 6;
    int dip = 2 + (int)(rnd(p) % 3);
    p.iv[s] = (uint8_t)clampv<int>(p.iv[s] - dip, 0, kIvMax);
  }
  int sum = iv_sum(p);
  p.rarity = (sum >= 72) ? 3 : (sum >= 56) ? 2 : (sum >= 38) ? 1 : 0;
  p.nature = rnd(p) % 7; p.bond = 0; p.nslots = 0; p.learned[0] = p.learned[1] = 0;
  for (int n = 0; n < N_COUNT; n++) p.need[n] = (n == N_HEALTH ? kNeedMax : 700) * 60;
  p.sleeping = 0; p.sleep_forced = 0; p.sick = 0; p.forced_min = 0;
  p.egg_crack = 0;
  p.born_at = p.last_tick; p.wins = p.losses = 0; r.hatched = true;
  learn_due(p, r);
}

// ---------- mô phỏng theo từng phút ----------
static void apply_rates(PetSave& p, bool asleep) {
  const int rate[4] = { asleep ? kAsleep_hunger : kAwake_hunger, asleep ? kAsleep_happy : kAwake_happy,
                        asleep ? kAsleep_energy : kAwake_energy, asleep ? kAsleep_clean : kAwake_clean };
  const int idx[4] = { N_HUNGER, N_HAPPY, N_ENERGY, N_CLEAN };
  for (int i = 0; i < 4; i++) p.need[idx[i]] = clampv<int32_t>(p.need[idx[i]] + rate[i], 0, kNeedMax * 60);   // rate/giờ == điểm-phút/phút
  const int thr = kHealthLow * 60;
  int d = 0;
  if (p.need[N_HUNGER] == 0) d = -kHealthStarve;
  else if (p.need[N_HUNGER] < thr || p.need[N_CLEAN] < thr) d = -kHealthLoss;
  else if (p.need[N_HUNGER] > kHealthRegenThr * 60 && p.need[N_HAPPY] > kHealthRegenThr * 60 && p.need[N_CLEAN] > kHealthRegenThr * 60 && !p.sick) d = kHealthRegen;
  p.need[N_HEALTH] = clampv<int32_t>(p.need[N_HEALTH] + d, 0, kNeedMax * 60);
}
static void step_minute(PetSave& p, int64_t t, TickResult& r) {
  int32_t dk = day_key_of(t);
  if (dk != p.day_key) { p.day_key = dk; p.bond_today = 0; p.warm_today = 0; }
  if (p.phase == PH_EGG) {
    int total_s = p.hatch_total_s ? p.hatch_total_s : kHatchSeconds;
    p.incubate_s = (uint16_t)clampv<int>(p.incubate_s + 60, 0, total_s);
    p.hatch_left_s -= 60;
    p.egg_crack = (uint8_t)calc_egg_crack(p);
    if (p.hatch_left_s <= 0) { p.last_tick = t; hatch(p, r); }
    return;
  }
  if (p.phase != PH_PET) return;
  bool sched = local_is_night(t) || local_is_nap(t);
  if (p.sleep_forced) { if (++p.forced_min >= kForcedSleepMaxMin) { p.sleep_forced = 0; p.forced_min = 0; } }
  bool want = sched || p.sleep_forced;
  if (want && !p.sleeping) { p.sleeping = 1; r.fell_asleep = true; }
  else if (!want && p.sleeping) { p.sleeping = 0; r.woke = true; }
  apply_rates(p, p.sleeping);
  if (p.sleeping) {   // XP thụ động khi ngủ (chỉ cộng trong khoảng board đang bật)
    p.xp_milli += session_xp(p.lvl) * kSleepXpPermille / 60;
    if (p.xp_milli >= 1000) { uint32_t g = p.xp_milli / 1000; p.xp_milli %= 1000; gain_xp(p, g, r); }
  }
  if (p.need[N_HEALTH] == 0 && !p.sick) { p.sick = 1; r.got_sick = true; }
}
TickResult tick(PetSave& p, int64_t now) {
  TickResult r;
  if (p.phase == PH_NONE) { p.last_tick = now; return r; }
  int64_t gap = now - p.last_tick;
  if (gap < 0) { p.last_tick = now; return r; }                                  // đồng hồ lùi (NTP chỉnh): bỏ qua
  if (gap > (int64_t)kMaxOfflineGapMin * 60) { p.last_tick = now; r.offline_gap = true; return r; }   // board đã tắt: KHÔNG tính
  int minutes = (int)(gap / 60);
  for (int i = 0; i < minutes; i++) { int64_t t = p.last_tick + 60LL * (i + 1); step_minute(p, t, r); if (p.phase == PH_NONE) break; }
  p.last_tick += 60LL * minutes; r.minutes = minutes;
  return r;
}
void tick_egg_second(PetSave& p, int64_t now, TickResult* out) {
  if (p.phase != PH_EGG) return;
  TickResult r;
  int total_s = p.hatch_total_s ? p.hatch_total_s : kHatchSeconds;
  if (p.hatch_total_s == 0) p.hatch_total_s = kHatchSeconds;
  if (p.incubate_s < total_s) p.incubate_s++;
  p.hatch_left_s -= 1;
  if (p.hatch_left_s <= 0) {
    p.hatch_left_s = 0;
    p.last_tick = now;
    hatch(p, r);
  } else {
    p.egg_crack = (uint8_t)calc_egg_crack(p);
  }
  if (out) *out = r;
}
Result warm_egg(PetSave& p, int64_t now) {
  (void)now;
  if (p.phase != PH_EGG) return R_NO_PET;
  if (p.warm_today >= kWarmTapDailyCap) return R_CAP;
  p.warm_today++; p.egg_taps++;
  p.hatch_left_s -= kWarmTapSeconds; if (p.hatch_left_s < 0) p.hatch_left_s = 0;
  p.egg_crack = (uint8_t)calc_egg_crack(p);
  return R_OK;
}
Result knock_egg(PetSave& p, int64_t now, TickResult* out) {
  if (p.phase != PH_EGG) return R_NO_PET;
  if (p.hatch_total_s == 0) p.hatch_total_s = kHatchSeconds;
  p.egg_taps++;
  // Mỗi cú gõ giảm 30 giây (đủ để người chơi gõ liên tục cho trứng nứt & nở nhanh)
  p.hatch_left_s -= kWarmTapSeconds;
  if (p.hatch_left_s <= 0) {
    p.hatch_left_s = 0;
    p.last_tick = now;
    TickResult r;
    hatch(p, r);
    if (out) *out = r;
  } else {
    p.egg_crack = (uint8_t)calc_egg_crack(p);
    if (out) *out = TickResult{};
  }
  return R_OK;
}

// ---------- hành động ----------
static void add_need(PetSave& p, int n, int v) { p.need[n] = clampv<int32_t>(p.need[n] + v * 60, 0, kNeedMax * 60); }
static void add_bond(PetSave& p, int v) { if (p.bond_today < kBondDailyCap) { p.bond = (uint8_t)clampv((int)p.bond + v, 0, kBondMax); p.bond_today++; } }
static Result precheck(const PetSave& p, bool allow_sleep = false) {
  if (p.phase != PH_PET) return R_NO_PET;
  if (p.sleeping && !allow_sleep) return R_SLEEPING;
  return R_OK;
}
Result buy_item(PetSave& p, int item_id, int qty) {
  const ItemDef* it = item_def(item_id); if (!it || qty < 1 || qty > 99) return R_BAD_ARG;
  uint32_t cost = (uint32_t)it->price * qty; if (p.coins < cost) return R_NO_COINS;
  if (p.inv[item_id] + qty > 99) return R_CAP;
  p.coins -= cost; p.inv[item_id] = (uint8_t)(p.inv[item_id] + qty); return R_OK;
}
Result use_item(PetSave& p, int item_id, int64_t now) {
  (void)now;
  Result pc = precheck(p); if (pc != R_OK) return pc;
  const ItemDef* it = item_def(item_id); if (!it) return R_BAD_ARG;
  if (p.inv[item_id] == 0) return R_NO_ITEM;
  if (it->kind == 0 && p.need[N_HUNGER] >= (kNeedMax - 50) * 60) return R_FULL;
  if (it->kind == 2) {                                                         // vitamin
    int s = it->stat, total = 0; for (int i = 0; i < 6; i++) total += p.tp[i];
    if (p.tp[s] >= kTpPerStatCap || total >= kTpTotalCap) return R_CAP;
    int add = it->tp; if (p.tp[s] + add > kTpPerStatCap) add = kTpPerStatCap - p.tp[s]; if (total + add > kTpTotalCap) add = kTpTotalCap - total;
    p.tp[s] = (uint8_t)(p.tp[s] + add);
  }
  p.inv[item_id]--;
  add_need(p, N_HUNGER, it->hunger); add_need(p, N_HAPPY, it->happy); add_need(p, N_CLEAN, it->clean); add_need(p, N_HEALTH, it->health); add_need(p, N_ENERGY, it->energy);
  if (it->health > 0 && p.sick && p.need[N_HEALTH] >= kHealthRegenThr * 60) p.sick = 0;
  if (it->kind == 0) { TickResult r; gain_xp(p, session_xp(p.lvl) * kFeedXpPermille / 1000 + 1, r); }
  add_bond(p, kBondPerAction);
  return R_OK;
}
Result play(PetSave& p) {
  Result pc = precheck(p); if (pc != R_OK) return pc; if (p.sick) return R_SICK;
  add_need(p, N_HAPPY, kPlayHappy); add_need(p, N_ENERGY, -50); add_bond(p, kBondPerAction); return R_OK;
}
static Result train_common(PetSave& p, int cost, int64_t now) {
  Result pc = precheck(p); if (pc != R_OK) return pc; if (p.sick) return R_SICK;
  if (p.last_train && now - p.last_train < (int64_t)kTrainCooldownMin * 60) return R_TOO_SOON;
  if (p.need[N_ENERGY] < cost * 60) return R_NO_ENERGY;
  if (p.need[N_HUNGER] < kTrainMinHunger * 60) return R_HUNGRY;
  add_need(p, N_ENERGY, -cost); add_need(p, N_HAPPY, -kTrainHappyCost); p.last_train = now; add_bond(p, kBondPerAction);
  return R_OK;
}
Result train_stat(PetSave& p, int stat, int mult_x100, int64_t now, TickResult* out) {
  if (stat < 0 || stat > 5 || mult_x100 < 50 || mult_x100 > 200) return R_BAD_ARG;
  Result r = train_common(p, kTrainCostStat, now); if (r != R_OK) return r;
  int total = 0; for (int i = 0; i < 6; i++) total += p.tp[i];
  if (p.tp[stat] < kTpPerStatCap && total < kTpTotalCap) p.tp[stat] += kTpGain;
  TickResult tr; gain_xp(p, session_xp(p.lvl) * mult_x100 / 100, tr); if (out) *out = tr; return R_OK;
}
Result train_skill(PetSave& p, int slot, int mult_x100, int64_t now, TickResult* out) {
  if (slot < 0 || slot >= p.nslots || mult_x100 < 50 || mult_x100 > 200) return R_BAD_ARG;
  Result r = train_common(p, kTrainCostSkill, now); if (r != R_OK) return r;
  SkillSlot& s = p.slots[slot];
  if (s.m < 3) { s.mxp = (uint16_t)(s.mxp + kMasteryGain * mult_x100 / 100); if (s.m < 3 && s.mxp >= kMasteryThr[s.m]) s.m++; }
  TickResult tr; gain_xp(p, session_xp(p.lvl) * mult_x100 / 100 / 2, tr); if (out) *out = tr; return R_OK;
}
Result put_to_sleep(PetSave& p) { Result pc = precheck(p); if (pc != R_OK) return pc; p.sleeping = 1; p.sleep_forced = 1; p.forced_min = 0; return R_OK; }
Result wake_up(PetSave& p, int64_t now) {
  Result pc = precheck(p, true); if (pc != R_OK) return pc;
  if (!p.sleeping) return R_OK;
  bool sched = local_is_night(now) || local_is_nap(now);
  p.sleeping = 0; p.sleep_forced = 0; p.forced_min = 0;
  if (sched) add_need(p, N_HAPPY, -kWakePenalty);                              // đánh thức giữa giờ ngủ => cáu
  return R_OK;
}
Result equip_skill(PetSave& p, int slot, int skill_id) {
  if (slot < 0 || slot > 3 || skill_id < 1 || skill_id > kSkillCount || !has_learned(p, skill_id)) return R_BAD_ARG;
  for (int i = 0; i < p.nslots; i++) if (p.slots[i].id == skill_id) return R_BAD_ARG;      // không trùng
  if (slot >= p.nslots) { if (p.nslots >= 4) return R_BAD_ARG; slot = p.nslots++; p.slots[slot] = SkillSlot{(uint8_t)skill_id, 0, 0}; return R_OK; }
  p.slots[slot] = SkillSlot{(uint8_t)skill_id, 0, 0}; return R_OK;
}
void apply_battle_result(PetSave& p, int xp, int coins, bool won, TickResult* out) {
  if (p.phase != PH_PET) return;
  int cap = (int)session_xp(p.lvl) * 3;
  if (xp > cap) xp = cap;
  if (xp < 0) xp = 0;         // chống phần thưởng bất thường
  if (coins < 0) coins = 0;
  if (coins > 500) coins = 500;
  TickResult tr; gain_xp(p, (uint32_t)xp, tr); p.coins += coins; if (won) p.wins++; else p.losses++;
  p.bond = (uint8_t)clampv((int)p.bond + kBondPerBattle, 0, kBondMax); add_need(p, N_ENERGY, -60); add_need(p, N_HAPPY, won ? 80 : -40);
  if (out) *out = tr;
}

void debug_set_level(PetSave& p, int lvl, TickResult* out) {
  if (p.phase != PH_PET || lvl <= p.lvl || lvl > kLevelCap) return;
  TickResult tr; gain_xp(p, xp_total(lvl) - p.xp, tr); if (out) *out = tr;
}

bool release_pet(MultiPetSave& mp, int index) {
  if (index < 0 || index >= kMaxPets) return false;
  if (mp.pets[index].phase == PH_NONE) return false;
  uint32_t seed = mp.pets[index].rng ? mp.pets[index].rng : (uint32_t)(index + 1);
  new_game(mp.pets[index], seed);
  mp.admin_pet_mask &= (uint8_t)~(1u << index);
  if (mp.active_pet == index) {
    mp.active_pet = -1;
    for (int i = 0; i < kMaxPets; i++) {
      if (mp.pets[i].phase != PH_NONE) { mp.active_pet = (int8_t)i; break; }
    }
  }
  return true;
}

bool admin_spawn_pet(PetSave& p, int species_id, int lvl, int64_t now) {
  const SpeciesDef* sp = species_def(species_id);
  if (!sp) return false;
  int min_lvl = (sp->stage >= 4) ? kStage4Lvl : (sp->stage == 3) ? kStage3Lvl : (sp->stage == 2) ? kStage2Lvl : 1;
  int max_lvl = (sp->stage >= 4) ? kLevelCap : (sp->stage == 3) ? (kStage4Lvl - 1) : (sp->stage == 2) ? (kStage3Lvl - 1) : (kStage2Lvl - 1);
  if (lvl <= 0) lvl = min_lvl;
  else if (lvl < min_lvl) lvl = min_lvl;
  else if (lvl > max_lvl && sp->evolves_to == 0) lvl = clampv<int>(lvl, min_lvl, kLevelCap);
  else if (lvl > max_lvl) lvl = max_lvl;

  uint32_t keep_rng = p.rng ? p.rng : (uint32_t)(now ^ (species_id * 2654435761u));
  uint32_t keep_coins = p.coins;
  uint8_t keep_inv[kItemCount + 1];
  memcpy(keep_inv, p.inv, sizeof keep_inv);
  memset(&p, 0, sizeof p);
  p.ver = kSaveVer;
  p.phase = PH_PET;
  p.egg_type = sp->type;
  p.species = sp->id;
  p.lvl = (uint8_t)lvl;
  p.xp = xp_total(lvl);
  p.xp_milli = 0;
  strncpy(p.name, sp->name, 16); p.name[16] = 0;
  for (int i = 0; i < 6; i++) { p.iv[i] = 12; p.tp[i] = 0; }  // IV 72/90 -> Huyền Thoại cho test/demo
  p.rarity = 3;
  p.nature = 0;
  p.bond = 100;
  for (int n = 0; n < N_COUNT; n++) p.need[n] = kNeedMax * 60;
  p.last_tick = now;
  p.born_at = now;
  p.day_key = day_key_of(now);
  p.rng = keep_rng;
  p.coins = keep_coins;
  memcpy(p.inv, keep_inv, sizeof keep_inv);
  TickResult tr;
  learn_due(p, tr);
  return true;
}

// ---------- tuần tự hóa ----------
size_t to_battle_json(const PetSave& p, char* b, size_t cap) {
  char nm[40]; size_t j = 0;
  for (size_t i = 0; p.name[i] && j < sizeof(nm) - 2; i++) { unsigned char c = (unsigned char)p.name[i]; if (c == '"' || c == '\\' || c < 0x20) continue; nm[j++] = (char)c; }
  nm[j] = 0;
  int n = snprintf(b, cap, "{\"name\":\"%s\",\"species\":%d,\"lvl\":%d,\"iv\":[%d,%d,%d,%d,%d,%d],\"tp\":[%d,%d,%d,%d,%d,%d],\"nature\":%d,\"bond\":%d,\"skills\":[",
                   nm, p.species, p.lvl, p.iv[0], p.iv[1], p.iv[2], p.iv[3], p.iv[4], p.iv[5], p.tp[0], p.tp[1], p.tp[2], p.tp[3], p.tp[4], p.tp[5], p.nature, p.bond);
  for (int i = 0; i < p.nslots && n > 0 && (size_t)n < cap; i++) n += snprintf(b + n, cap - n, "%s{\"id\":%d,\"m\":%d}", i ? "," : "", p.slots[i].id, p.slots[i].m);
  if (n > 0 && (size_t)n < cap) n += snprintf(b + n, cap - n, "]}");
  return (n > 0 && (size_t)n < cap) ? (size_t)n : 0;
}
}  // namespace lt
