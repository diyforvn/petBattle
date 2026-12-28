#include "battle_engine.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace lt {
namespace {

constexpr int kNeutral = 6;
constexpr int kMaxTurns = 60;
constexpr double kCritBase = 0.0417;
constexpr double kCritBoost = 0.125;
constexpr double kCritMult = 1.5;
constexpr double kStab = 1.5;
constexpr double kBurnDot = 0.0625;
constexpr double kBurnAtkMult = 0.75;
constexpr double kParaSkip = 0.25;
constexpr double kParaSpdMult = 0.5;
constexpr double kTypeSuper = 1.6;
constexpr double kTypeResist = 0.7;
constexpr double kBondCritBonus = 0.05;
constexpr double kMasteryBonus = 0.08;

// Exact copy of data/types.json chart (2 = super, 1 = normal, 0.5 = resist)
constexpr float kChart[7][7] = {
  {1.f, 0.5f, 2.f, 1.f, 0.5f, 2.f, 1.f},  // fire
  {2.f, 1.f, 0.5f, 0.5f, 2.f, 1.f, 1.f},  // water
  {0.5f, 2.f, 1.f, 2.f, 1.f, 0.5f, 1.f},  // wood
  {1.f, 2.f, 0.5f, 1.f, 0.5f, 2.f, 1.f},  // electric
  {2.f, 0.5f, 1.f, 2.f, 1.f, 0.5f, 1.f},  // earth
  {0.5f, 1.f, 2.f, 0.5f, 2.f, 1.f, 1.f},  // wind
  {1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f},    // neutral
};

constexpr SkillDef kStruggle = {0, kNeutral, 0, 50, 100, 1, 0, 0, "Vùng Vẫy"};
constexpr SkillDef kBasicAtk = {0, kNeutral, 0, 40, 100, 99, 0, 0, "Đánh Thường"};

static double stage_mult(int s) { return s >= 0 ? (2.0 + s) / 2.0 : 2.0 / (2.0 - s); }
static double type_mult(int atk, int def) {
  if (atk == kNeutral || def == kNeutral || atk < 0 || atk > 6 || def < 0 || def > 6) return 1.0;
  float c = kChart[atk][def];
  return c > 1.f ? kTypeSuper : c < 1.f ? kTypeResist : 1.0;
}

static const char* status_str(uint8_t s) {
  switch (s) {
    case 1: return "burn";
    case 2: return "paralysis";
    case 3: return "sleep";
    default: return nullptr;
  }
}

static const char* stat_name_of(int idx) {
  switch (idx) {
    case 0: return "atk";
    case 1: return "def";
    case 2: return "mag";
    case 3: return "res";
    case 4: return "spd";
    default: return "atk";
  }
}

static void calc_battle_stats(const BattlePetData& p, int16_t out[6]) {
  const SpeciesDef* sp = species_def(p.species);
  if (!sp) { for (int i = 0; i < 6; i++) out[i] = 10; return; }
  for (int i = 0; i < 6; i++) {
    int core = 2 * sp->base[i] + p.iv[i] + p.tp[i] / bal::kTpDivisor;
    int v = core * p.lvl / 100;
    if (i == 0) v += p.lvl + 10;
    else {
      v += 5;
      if (bal::kNatureUp[p.nature % 7] == i) v = (int)floor(v * 1.1);
      if (bal::kNatureDown[p.nature % 7] == i) v = (int)floor(v * 0.9);
    }
    out[i] = (int16_t)(v < 1 ? 1 : v);
  }
}

}  // namespace

uint32_t BattleEngine::next_u32() {
  // Mulberry32-style deterministic RNG
  uint32_t z = (rng_ += 0x6D2B79F5u);
  z = (z ^ (z >> 15)) * (z | 1u);
  z ^= z + (z ^ (z >> 7)) * (z | 61u);
  return z ^ (z >> 14);
}
double BattleEngine::rand01() { return (double)next_u32() / 4294967296.0; }
int BattleEngine::rand_int(int lo, int hi) { return lo + (int)(rand01() * (hi - lo + 1)); }

BattlePetData BattleEngine::from_save(const PetSave& p) {
  BattlePetData d = {};
  strncpy(d.name, p.name, 16);
  d.species = p.species;
  d.lvl = p.lvl;
  memcpy(d.iv, p.iv, 6);
  memcpy(d.tp, p.tp, 6);
  d.nature = p.nature;
  d.bond = p.bond;
  d.nskills = p.nslots > 4 ? 4 : p.nslots;
  for (int i = 0; i < d.nskills; i++) {
    d.skills[i].id = p.slots[i].id;
    d.skills[i].m = p.slots[i].m;
  }
  return d;
}

size_t BattleEngine::to_json(const BattlePetData& p, char* b, size_t cap) {
  char nm[40]; size_t j = 0;
  for (size_t i = 0; p.name[i] && j < sizeof(nm) - 2; i++) {
    unsigned char c = (unsigned char)p.name[i];
    if (c == '"' || c == '\\' || c < 0x20) continue;
    nm[j++] = (char)c;
  }
  nm[j] = 0;
  int n = snprintf(b, cap,
    "{\"name\":\"%s\",\"species\":%d,\"lvl\":%d,\"iv\":[%d,%d,%d,%d,%d,%d],\"tp\":[%d,%d,%d,%d,%d,%d],\"nature\":%d,\"bond\":%d,\"skills\":[",
    nm, p.species, p.lvl,
    p.iv[0], p.iv[1], p.iv[2], p.iv[3], p.iv[4], p.iv[5],
    p.tp[0], p.tp[1], p.tp[2], p.tp[3], p.tp[4], p.tp[5],
    p.nature, p.bond);
  for (int i = 0; i < p.nskills && n > 0 && (size_t)n < cap; i++) {
    n += snprintf(b + n, cap - n, "%s{\"id\":%d,\"m\":%d}", i ? "," : "", p.skills[i].id, p.skills[i].m);
  }
  if (n > 0 && (size_t)n < cap) n += snprintf(b + n, cap - n, "]}");
  return (n > 0 && (size_t)n < cap) ? (size_t)n : 0;
}

// Lightweight zero-dependency parser for compact BattlePet JSON
static const char* find_key(const char* j, const char* k) {
  char pat[32];
  snprintf(pat, sizeof pat, "\"%s\":", k);
  const char* p = strstr(j, pat);
  return p ? p + strlen(pat) : nullptr;
}
static int parse_int_key(const char* j, const char* k, int def = 0) {
  const char* p = find_key(j, k);
  return p ? atoi(p) : def;
}
static void parse_arr6(const char* j, const char* k, uint8_t out[6], int max_v) {
  const char* p = find_key(j, k);
  if (!p || *p != '[') return;
  p++;
  for (int i = 0; i < 6; i++) {
    int v = atoi(p);
    out[i] = (uint8_t)(v < 0 ? 0 : v > max_v ? max_v : v);
    const char* c = strchr(p, i < 5 ? ',' : ']');
    if (!c) break;
    p = c + 1;
  }
}
bool BattleEngine::from_json(const char* json, BattlePetData& out) {
  if (!json) return false;
  memset(&out, 0, sizeof out);
  const char* np = find_key(json, "name");
  if (np && *np == '"') {
    np++;
    size_t i = 0;
    while (np[i] && np[i] != '"' && i < 16) { out.name[i] = np[i]; i++; }
    out.name[i] = 0;
  }
  int sp = parse_int_key(json, "species", 0);
  int lv = parse_int_key(json, "lvl", 1);
  if (sp < 1 || sp > kSpeciesCount || lv < 1 || lv > bal::kLevelCap) return false;
  out.species = (uint8_t)sp;
  out.lvl = (uint8_t)lv;
  out.nature = (uint8_t)(parse_int_key(json, "nature", 0) % 7);
  out.bond = (uint8_t)parse_int_key(json, "bond", 0);
  parse_arr6(json, "iv", out.iv, bal::kIvMax);
  parse_arr6(json, "tp", out.tp, bal::kTpPerStatCap);
  const char* sk = find_key(json, "skills");
  if (sk && *sk == '[') {
    const char* end = strchr(sk, ']');
    const char* cur = sk;
    while (out.nskills < 4 && cur && (!end || cur < end)) {
      const char* idp = strstr(cur, "\"id\":");
      if (!idp || (end && idp > end)) break;
      int sid = atoi(idp + 5);
      const char* mp = strstr(idp, "\"m\":");
      int m = (mp && (!end || mp < end)) ? atoi(mp + 4) : 0;
      if (sid >= 1 && sid <= kSkillCount) {
        out.skills[out.nskills].id = (uint8_t)sid;
        out.skills[out.nskills].m = (uint8_t)(m < 0 ? 0 : m > 3 ? 3 : m);
        out.nskills++;
      }
      cur = idp + 5;
    }
  }
  if (out.nskills == 0) { out.skills[0] = {1, 0}; out.nskills = 1; }
  return true;
}

void BattleEngine::init(const BattlePetData& a, const BattlePetData& b, uint32_t seed) {
  rng_ = seed ? seed : 1;
  turn_ = 0;
  over_ = false;
  winner_ = -1;
  act_[0] = act_[1] = kSlotPending;
  const BattlePetData* ps[2] = {&a, &b};
  for (int i = 0; i < 2; i++) {
    memset(&c_[i], 0, sizeof c_[i]);
    c_[i].pet = *ps[i];
    const SpeciesDef* sp = species_def(ps[i]->species);
    c_[i].type = sp ? sp->type : 0;
    c_[i].max_sp = 100;
    c_[i].sp = (uint8_t)init_sp_for_species(ps[i]->species);
    calc_battle_stats(*ps[i], c_[i].st);
    c_[i].max_hp = c_[i].hp = c_[i].st[0];
    for (int s = 0; s < ps[i]->nskills; s++) {
      const SkillDef* sk = skill_def(ps[i]->skills[s].id);
      c_[i].pp[s] = sk ? sk->pp : 10;
    }
  }
}

bool BattleEngine::submit(int side, int slot) {
  if (side < 0 || side > 1 || over_ || act_[side] != kSlotPending) return false;
  if (slot == kSlotStruggle || slot == kSlotBasic) { act_[side] = slot; return true; }
  if (slot < 0 || slot >= c_[side].pet.nskills) return false;
  if (c_[side].pp[slot] <= 0) return false;
  const SkillDef* sk = skill_def(c_[side].pet.skills[slot].id);
  if (c_[side].sp < skill_sp_cost(sk)) return false;
  act_[side] = slot;
  return true;
}

int BattleEngine::ai_state(int side) const {
  const BattleCombatant& me = c_[side];
  const BattleCombatant& foe = c_[1 - side];
  int hp_low = (me.hp * 2 <= me.max_hp) ? 1 : 0;
  int sp_hi  = (me.sp >= 45) ? 1 : 0;
  double tm = type_mult(me.type, foe.type);
  int matchup = (tm > 1.05) ? 2 : (tm < 0.95) ? 0 : 1;
  return hp_low * 6 + sp_hi * 3 + matchup;  // 0..11
}

int BattleEngine::ai_action_for_slot(int slot, const BattlePetData& pet) {
  if (slot == kSlotBasic || slot == kSlotStruggle) return 0;  // basic
  if (slot < 0 || slot >= pet.nskills) return 0;
  const SkillDef* sk = skill_def(pet.skills[slot].id);
  if (!sk) return 0;
  if (sk->cat != 2) return 1;  // dmg
  for (int i = 0; i < kSkillEffectCount; i++) {
    if (kSkillEffects[i].skill_id == sk->id && kSkillEffects[i].kind == EFF_HEAL) return 3;  // heal
  }
  return 2;  // status / buff / debuff
}

int BattleEngine::auto_pick(int side, const int8_t q_table[12][4]) const {
  const BattleCombatant& me = c_[side];
  const BattleCombatant& foe = c_[1 - side];
  int st = ai_state(side);
  auto q_bonus = [&](int act) { return q_table ? (double)q_table[st][act] * 0.6 : 0.0; };

  // Mặc định luôn có lựa chọn đánh thường tích Nộ
  int best = kSlotBasic;
  double best_score = 18.0 + (me.sp < 45 ? 16.0 : 0.0) + q_bonus(0);

  for (int i = 0; i < me.pet.nskills; i++) {
    if (me.pp[i] <= 0) continue;
    const SkillDef* sk = skill_def(me.pet.skills[i].id);
    if (!sk) continue;
    if (me.sp < skill_sp_cost(sk)) continue;

    double score = 0.0;
    int act = ai_action_for_slot(i, me.pet);
    if (sk->cat == 2) {
      if (act == 3) score = (me.hp * 100 / me.max_hp < 45) ? 75.0 : 4.0;
      else score = (turn_ <= 2) ? 28.0 : 12.0;
    } else {
      bool phys = (sk->cat == 0);
      double A = phys ? me.st[1] : me.st[3];
      double D = phys ? foe.st[2] : foe.st[4];
      if (D < 1.0) D = 1.0;
      double tm = type_mult(sk->type, foe.type);
      double stab = (sk->type != kNeutral && sk->type == me.type) ? kStab : 1.0;
      double mast = 1.0 + kMasteryBonus * me.pet.skills[i].m;
      score = sk->power * (A / D) * tm * stab * (sk->acc / 100.0) * mast;
      if (foe.hp * 100 / foe.max_hp < 35) score *= 1.3;  // ưu tiên kết liễu
    }
    score += q_bonus(act);
    if (score > best_score) { best_score = score; best = i; }
  }
  return best;
}

void BattleEngine::gain_sp(int side, int amt, char* buf, size_t& pos, size_t cap) {
  BattleCombatant& me = c_[side];
  int nw = (int)me.sp + amt;
  if (nw > me.max_sp) nw = me.max_sp;
  if (nw < 0) nw = 0;
  if (nw == me.sp) return;
  me.sp = (uint8_t)nw;
  append(buf, pos, cap, "{\"e\":\"sp\",\"side\":%d,\"sp\":%d}", side, me.sp);
}

void BattleEngine::get_pp(int side, int out[4]) const {
  for (int i = 0; i < 4; i++) out[i] = (side >= 0 && side <= 1 && i < c_[side].pet.nskills) ? c_[side].pp[i] : 0;
}

double BattleEngine::eff_spd(int side) const {
  double v = c_[side].st[5] * stage_mult(c_[side].stages[4]);
  if (c_[side].status == 2) v *= kParaSpdMult;
  return v;
}

size_t BattleEngine::info_json(char* buf, size_t cap) const {
  int n = snprintf(buf, cap, "[");
  for (int i = 0; i < 2 && n > 0 && (size_t)n < cap; i++) {
    const char* st = status_str(c_[i].status);
    if (st) {
      n += snprintf(buf + n, cap - n, "%s{\"name\":\"%s\",\"species\":%d,\"lvl\":%d,\"hp\":%d,\"max\":%d,\"sp\":%d,\"status\":\"%s\"}",
                    i ? "," : "", c_[i].pet.name, c_[i].pet.species, c_[i].pet.lvl, c_[i].hp, c_[i].max_hp, c_[i].sp, st);
    } else {
      n += snprintf(buf + n, cap - n, "%s{\"name\":\"%s\",\"species\":%d,\"lvl\":%d,\"hp\":%d,\"max\":%d,\"sp\":%d,\"status\":null}",
                    i ? "," : "", c_[i].pet.name, c_[i].pet.species, c_[i].pet.lvl, c_[i].hp, c_[i].max_hp, c_[i].sp);
    }
  }
  if (n > 0 && (size_t)n < cap) n += snprintf(buf + n, cap - n, "]");
  return (n > 0 && (size_t)n < cap) ? (size_t)n : 0;
}

void BattleEngine::append(char* buf, size_t& pos, size_t cap, const char* fmt, ...) {
  if (pos + 2 >= cap) return;
  if (!first_ev_) buf[pos++] = ',';
  first_ev_ = false;
  va_list ap;
  va_start(ap, fmt);
  int w = vsnprintf(buf + pos, cap - pos, fmt, ap);
  va_end(ap);
  if (w > 0) pos += (pos + w < cap) ? (size_t)w : (cap - pos - 1);
}

void BattleEngine::check_faint(char* buf, size_t& pos, size_t cap) {
  if (over_) return;
  for (int s = 0; s < 2; s++) {
    if (c_[s].hp <= 0) {
      append(buf, pos, cap, "{\"e\":\"faint\",\"side\":%d}", s);
      finish(1 - s, "ko", buf, pos, cap);
      return;
    }
  }
}

void BattleEngine::finish(int winner, const char* reason, char* buf, size_t& pos, size_t cap) {
  over_ = true;
  winner_ = winner;
  append(buf, pos, cap, "{\"e\":\"end\",\"winner\":%d,\"turns\":%d,\"reason\":\"%s\"}", winner, turn_, reason);
}

void BattleEngine::change_stage(int side, int stat_idx, const char* stat_name, int n, char* buf, size_t& pos, size_t cap) {
  int cur = c_[side].stages[stat_idx];
  int nw = cur + n;
  if (nw > 6) nw = 6;
  if (nw < -6) nw = -6;
  if (nw == cur) {
    append(buf, pos, cap, "{\"e\":\"nofx\",\"side\":%d}", side);
    return;
  }
  c_[side].stages[stat_idx] = (int8_t)nw;
  append(buf, pos, cap, "{\"e\":\"stat\",\"side\":%d,\"stat\":\"%s\",\"n\":%d,\"now\":%d}", side, stat_name, n, nw);
}

int BattleEngine::strike(int side, const SkillDef& sk, int mastery, char* buf, size_t& pos, size_t cap) {
  BattleCombatant& me = c_[side];
  BattleCombatant& foe = c_[1 - side];
  bool phys = (sk.cat == 0);
  double A = (phys ? me.st[1] : me.st[3]) * stage_mult(me.stages[phys ? 0 : 2]);
  double Df = (phys ? foe.st[2] : foe.st[4]) * stage_mult(foe.stages[phys ? 1 : 3]);
  if (phys && me.status == 1) A *= kBurnAtkMult;
  double power = sk.power * (1.0 + kMasteryBonus * mastery);
  double d = floor(floor((floor(2.0 * me.pet.lvl / 5.0) + 2.0) * power * A / (Df < 1.0 ? 1.0 : Df)) / 100.0) + 2.0;
  double tm = type_mult(sk.type, foe.type);
  double stab = (sk.type != kNeutral && sk.type == me.type) ? kStab : 1.0;
  double crit_p = kCritBase + (sk.crit ? kCritBoost : 0.0) + (me.pet.bond / 255.0) * kBondCritBonus;
  bool crit = rand01() < crit_p;
  double r = 0.85 + rand01() * 0.15;
  int dmg = (int)floor(d * stab * tm * r * (crit ? kCritMult : 1.0));
  if (tm > 0 && dmg < 1) dmg = 1;
  if (dmg > foe.hp) dmg = foe.hp;
  foe.hp = (int16_t)(foe.hp - dmg);
  append(buf, pos, cap, "{\"e\":\"hit\",\"side\":%d,\"dmg\":%d,\"hp\":%d,\"max\":%d,\"eff\":%.1f,\"crit\":%s}",
         1 - side, dmg, foe.hp, foe.max_hp, tm, crit ? "true" : "false");
  if (foe.hp > 0) gain_sp(1 - side, kHitSpGain, buf, pos, cap);
  return dmg;
}

void BattleEngine::apply_drain_recoil(int side, int skill_id, int dealt, char* buf, size_t& pos, size_t cap) {
  if (dealt <= 0) return;
  BattleCombatant& me = c_[side];
  if (skill_id == 0) {  // Struggle: 25% recoil
    int amt = dealt / 4; if (amt < 1) amt = 1;
    me.hp = (int16_t)(me.hp > amt ? me.hp - amt : 0);
    append(buf, pos, cap, "{\"e\":\"recoil\",\"side\":%d,\"amt\":%d,\"hp\":%d}", side, amt, me.hp);
    return;
  }
  for (int i = 0; i < kSkillEffectCount; i++) {
    const SkillEffectDef& ef = kSkillEffects[i];
    if (ef.skill_id != skill_id) continue;
    if (ef.kind == EFF_RECOIL) {
      int amt = (int)floor(dealt * (ef.b / 100.0)); if (amt < 1) amt = 1;
      me.hp = (int16_t)(me.hp > amt ? me.hp - amt : 0);
      append(buf, pos, cap, "{\"e\":\"recoil\",\"side\":%d,\"amt\":%d,\"hp\":%d}", side, amt, me.hp);
    } else if (ef.kind == EFF_DRAIN) {
      int amt = (int)floor(dealt * (ef.b / 100.0)); if (amt < 1) amt = 1;
      if (amt > me.max_hp - me.hp) amt = me.max_hp - me.hp;
      if (amt > 0) {
        me.hp = (int16_t)(me.hp + amt);
        append(buf, pos, cap, "{\"e\":\"heal\",\"side\":%d,\"amt\":%d,\"hp\":%d}", side, amt, me.hp);
      }
    }
  }
}

void BattleEngine::use_skill(int side, int slot, char* buf, size_t& pos, size_t cap) {
  BattleCombatant& me = c_[side];
  BattleCombatant& foe = c_[1 - side];
  bool is_basic = (slot == kSlotBasic);
  bool is_struggle = (slot == kSlotStruggle);
  const SkillDef* skp = is_basic ? &kBasicAtk : is_struggle ? &kStruggle : skill_def(me.pet.skills[slot].id);
  const SkillDef& sk = skp ? *skp : kStruggle;
  int mastery = (slot >= 0) ? me.pet.skills[slot].m : 0;
  if (slot >= 0 && me.pp[slot] > 0) me.pp[slot]--;
  if (slot >= 0) {
    int cost = skill_sp_cost(&sk);
    gain_sp(side, -cost, buf, pos, cap);
  }
  append(buf, pos, cap, "{\"e\":\"use\",\"side\":%d,\"skill\":%d%s}", side, sk.id, is_basic ? ",\"basic\":true" : "");
  if (sk.acc < 100 && rand01() * 100.0 >= sk.acc) {
    append(buf, pos, cap, "{\"e\":\"miss\",\"side\":%d}", side);
    return;
  }
  int dealt = 0;
  if (sk.cat != 2) {
    int hits = 1;
    if (!is_basic && !is_struggle) {
      for (int i = 0; i < kSkillEffectCount; i++) {
        if (kSkillEffects[i].skill_id == sk.id && kSkillEffects[i].kind == EFF_MULTI) {
          hits = rand_int(kSkillEffects[i].a, kSkillEffects[i].b);
          break;
        }
      }
    }
    for (int h = 0; h < hits && foe.hp > 0; h++) dealt += strike(side, sk, mastery, buf, pos, cap);
  }
  if (is_basic) {
    gain_sp(side, kBasicSpGain, buf, pos, cap);
    return;
  }
  if (is_struggle) {
    apply_drain_recoil(side, sk.id, dealt, buf, pos, cap);
    return;
  }
  if (foe.hp <= 0 && sk.cat != 2) {
    apply_drain_recoil(side, sk.id, dealt, buf, pos, cap);
    return;
  }
  // Data-driven secondary/status effects from kSkillEffects (generated from data/skills.json)
  for (int i = 0; i < kSkillEffectCount; i++) {
    const SkillEffectDef& ef = kSkillEffects[i];
    if (ef.skill_id != sk.id) continue;
    if (ef.kind == EFF_STAT) {
      if (ef.chance < 100 && rand01() * 100.0 >= ef.chance) continue;
      if (sk.cat != 2 && dealt == 0) continue;
      int tgt = (ef.b & 8) ? (1 - side) : side;
      int st_idx = ef.b & 7;
      change_stage(tgt, st_idx, stat_name_of(st_idx), ef.a, buf, pos, cap);
    } else if (ef.kind == EFF_STATUS) {
      if (sk.cat != 2 && dealt == 0) continue;
      if (ef.chance < 100 && rand01() * 100.0 >= ef.chance) continue;
      if (foe.status) {
        if (sk.cat == 2) append(buf, pos, cap, "{\"e\":\"nofx\",\"side\":%d}", 1 - side);
        continue;
      }
      uint8_t st = (uint8_t)ef.a;
      foe.status = st;
      if (st == 3) foe.sleep_left = (uint8_t)rand_int(1, 3);
      append(buf, pos, cap, "{\"e\":\"status\",\"side\":%d,\"status\":\"%s\"}", 1 - side, status_str(st));
    } else if (ef.kind == EFF_HEAL) {
      int amt = (int)floor(me.max_hp * (ef.b / 100.0));
      if (amt > me.max_hp - me.hp) amt = me.max_hp - me.hp;
      me.hp = (int16_t)(me.hp + amt);
      append(buf, pos, cap, "{\"e\":\"heal\",\"side\":%d,\"amt\":%d,\"hp\":%d}", side, amt, me.hp);
    }
  }
  apply_drain_recoil(side, sk.id, dealt, buf, pos, cap);
}

size_t BattleEngine::resolve_turn_json(char* ev_buf, size_t cap) {
  if (!ready() || cap < 16) return 0;
  turn_++;
  size_t pos = 0;
  ev_buf[pos++] = '[';
  first_ev_ = true;
  append(ev_buf, pos, cap, "{\"e\":\"turn\",\"n\":%d}", turn_);

  int s0 = act_[0], s1 = act_[1];
  act_[0] = act_[1] = kSlotPending;
  const SkillDef* k0 = (s0 == kSlotBasic) ? &kBasicAtk : (s0 == kSlotStruggle) ? &kStruggle : skill_def(c_[0].pet.skills[s0].id);
  const SkillDef* k1 = (s1 == kSlotBasic) ? &kBasicAtk : (s1 == kSlotStruggle) ? &kStruggle : skill_def(c_[1].pet.skills[s1].id);
  int p0 = k0 ? k0->prio : 0, p1 = k1 ? k1->prio : 0;
  int order[2] = {0, 1};
  if (p1 > p0 || (p1 == p0 && (eff_spd(1) > eff_spd(0) || (eff_spd(1) == eff_spd(0) && rand01() >= 0.5)))) {
    order[0] = 1; order[1] = 0;
  }
  int slots[2] = {s0, s1};
  for (int i = 0; i < 2 && !over_; i++) {
    int side = order[i];
    BattleCombatant& me = c_[side];
    if (me.hp <= 0) continue;
    if (me.status == 3) {
      if (me.sleep_left > 0) {
        me.sleep_left--;
        append(ev_buf, pos, cap, "{\"e\":\"skip\",\"side\":%d,\"why\":\"sleep\"}", side);
        continue;
      }
      me.status = 0;
      append(ev_buf, pos, cap, "{\"e\":\"wake\",\"side\":%d}", side);
    }
    if (me.status == 2 && rand01() < kParaSkip) {
      append(ev_buf, pos, cap, "{\"e\":\"skip\",\"side\":%d,\"why\":\"paralysis\"}", side);
      continue;
    }
    use_skill(side, slots[side], ev_buf, pos, cap);
    check_faint(ev_buf, pos, cap);
  }
  if (!over_) {
    for (int side = 0; side < 2; side++) {
      if (c_[side].status == 1 && c_[side].hp > 0) {
        int d = (int)floor(c_[side].max_hp * kBurnDot);
        if (d < 1) d = 1;
        c_[side].hp = (int16_t)(c_[side].hp > d ? c_[side].hp - d : 0);
        append(ev_buf, pos, cap, "{\"e\":\"dot\",\"side\":%d,\"why\":\"burn\",\"amt\":%d,\"hp\":%d}", side, d, c_[side].hp);
      }
    }
    check_faint(ev_buf, pos, cap);
  }
  if (!over_ && turn_ >= kMaxTurns) {
    double f0 = (double)c_[0].hp / c_[0].max_hp;
    double f1 = (double)c_[1].hp / c_[1].max_hp;
    int w = (f0 == f1) ? (rand01() < 0.5 ? 0 : 1) : (f0 > f1 ? 0 : 1);
    finish(w, "timeout", ev_buf, pos, cap);
  }
  if (pos + 1 < cap) { ev_buf[pos++] = ']'; ev_buf[pos] = 0; }
  (void)stat_name_of;
  return pos;
}

}  // namespace lt
