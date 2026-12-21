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
  act_[0] = act_[1] = -2;
  const BattlePetData* ps[2] = {&a, &b};
  for (int i = 0; i < 2; i++) {
    memset(&c_[i], 0, sizeof c_[i]);
    c_[i].pet = *ps[i];
    const SpeciesDef* sp = species_def(ps[i]->species);
    c_[i].type = sp ? sp->type : 0;
    calc_battle_stats(*ps[i], c_[i].st);
    c_[i].max_hp = c_[i].hp = c_[i].st[0];
    for (int s = 0; s < ps[i]->nskills; s++) {
      const SkillDef* sk = skill_def(ps[i]->skills[s].id);
      c_[i].pp[s] = sk ? sk->pp : 10;
    }
  }
}

bool BattleEngine::submit(int side, int slot) {
  if (side < 0 || side > 1 || over_ || act_[side] != -2) return false;
  if (slot == -1) { act_[side] = -1; return true; }
  if (slot < 0 || slot >= c_[side].pet.nskills) return false;
  if (c_[side].pp[slot] <= 0) return false;
  act_[side] = slot;
  return true;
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
      n += snprintf(buf + n, cap - n, "%s{\"name\":\"%s\",\"species\":%d,\"lvl\":%d,\"hp\":%d,\"max\":%d,\"status\":\"%s\"}",
                    i ? "," : "", c_[i].pet.name, c_[i].pet.species, c_[i].pet.lvl, c_[i].hp, c_[i].max_hp, st);
    } else {
      n += snprintf(buf + n, cap - n, "%s{\"name\":\"%s\",\"species\":%d,\"lvl\":%d,\"hp\":%d,\"max\":%d,\"status\":null}",
                    i ? "," : "", c_[i].pet.name, c_[i].pet.species, c_[i].pet.lvl, c_[i].hp, c_[i].max_hp);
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
  return dmg;
}

void BattleEngine::apply_drain_recoil(int side, int skill_id, int dealt, char* buf, size_t& pos, size_t cap) {
  if (dealt <= 0) return;
  BattleCombatant& me = c_[side];
  // Recoil skills: Struggle (0), Blaze Dash (7) -> 25%
  if (skill_id == 0 || skill_id == 7) {
    int amt = dealt / 4; if (amt < 1) amt = 1;
    me.hp = (int16_t)(me.hp > amt ? me.hp - amt : 0);
    append(buf, pos, cap, "{\"e\":\"recoil\",\"side\":%d,\"amt\":%d,\"hp\":%d}", side, amt, me.hp);
  } else if (skill_id == 18) {  // Sap Drain -> 50%
    int amt = dealt / 2; if (amt < 1) amt = 1;
    if (amt > me.max_hp - me.hp) amt = me.max_hp - me.hp;
    if (amt > 0) {
      me.hp = (int16_t)(me.hp + amt);
      append(buf, pos, cap, "{\"e\":\"heal\",\"side\":%d,\"amt\":%d,\"hp\":%d}", side, amt, me.hp);
    }
  }
}

void BattleEngine::use_skill(int side, int slot, char* buf, size_t& pos, size_t cap) {
  BattleCombatant& me = c_[side];
  BattleCombatant& foe = c_[1 - side];
  const SkillDef* skp = (slot == -1) ? &kStruggle : skill_def(me.pet.skills[slot].id);
  const SkillDef& sk = skp ? *skp : kStruggle;
  int mastery = (slot >= 0) ? me.pet.skills[slot].m : 0;
  if (slot >= 0 && me.pp[slot] > 0) me.pp[slot]--;
  append(buf, pos, cap, "{\"e\":\"use\",\"side\":%d,\"skill\":%d}", side, sk.id);
  if (sk.acc < 100 && rand01() * 100.0 >= sk.acc) {
    append(buf, pos, cap, "{\"e\":\"miss\",\"side\":%d}", side);
    return;
  }
  int dealt = 0;
  if (sk.cat != 2) {
    int hits = (sk.id == 23) ? rand_int(2, 4) : 1;  // Mưa Gai multi-hit
    for (int h = 0; h < hits && foe.hp > 0; h++) dealt += strike(side, sk, mastery, buf, pos, cap);
  }
  if (foe.hp <= 0 && sk.cat != 2) {
    apply_drain_recoil(side, sk.id, dealt, buf, pos, cap);
    return;
  }
  // Secondary/status effects matching data/skills.json
  auto inflict = [&](uint8_t st, int chance) {
    if (sk.cat != 2 && dealt == 0) return;
    if (chance < 100 && rand01() * 100.0 >= chance) return;
    if (foe.status) { if (sk.cat == 2) append(buf, pos, cap, "{\"e\":\"nofx\",\"side\":%d}", 1 - side); return; }
    foe.status = st;
    if (st == 3) foe.sleep_left = (uint8_t)rand_int(1, 3);
    append(buf, pos, cap, "{\"e\":\"status\",\"side\":%d,\"status\":\"%s\"}", 1 - side, status_str(st));
  };
  switch (sk.id) {
    case 2: change_stage(1 - side, 0, "atk", -1, buf, pos, cap); break;
    case 3: {
      int amt = me.max_hp / 2;
      if (amt > me.max_hp - me.hp) amt = me.max_hp - me.hp;
      me.hp = (int16_t)(me.hp + amt);
      append(buf, pos, cap, "{\"e\":\"heal\",\"side\":%d,\"amt\":%d,\"hp\":%d}", side, amt, me.hp);
      break;
    }
    case 4: change_stage(side, 0, "atk", 1, buf, pos, cap); change_stage(side, 2, "mag", 1, buf, pos, cap); break;
    case 5: inflict(1, 10); break;
    case 6: change_stage(1 - side, 1, "def", -1, buf, pos, cap); break;
    case 8: inflict(1, 40); break;
    case 9: change_stage(side, 2, "mag", -1, buf, pos, cap); break;
    case 11: change_stage(side, 1, "def", 1, buf, pos, cap); change_stage(side, 3, "res", 1, buf, pos, cap); break;
    case 14: change_stage(1 - side, 4, "spd", -1, buf, pos, cap); break;
    case 16: inflict(3, 100); break;
    case 19: change_stage(side, 4, "spd", -1, buf, pos, cap); break;
    case 20: inflict(2, 10); break;
    case 21: change_stage(side, 2, "mag", 1, buf, pos, cap); change_stage(side, 3, "res", 1, buf, pos, cap); break;
    case 22: inflict(2, 20); break;
    case 24: inflict(2, 30); break;
    case 26: change_stage(side, 1, "def", 2, buf, pos, cap); break;
    case 27: if (rand01() < 0.2) change_stage(1 - side, 4, "spd", -1, buf, pos, cap); break;
    case 28: change_stage(side, 0, "atk", 1, buf, pos, cap); change_stage(side, 1, "def", 1, buf, pos, cap); break;
    case 29: change_stage(side, 4, "spd", -1, buf, pos, cap); break;
    case 31: change_stage(side, 4, "spd", 1, buf, pos, cap); break;
    case 34: if (rand01() < 0.3) change_stage(1 - side, 4, "spd", -1, buf, pos, cap); break;
    default: break;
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
  act_[0] = act_[1] = -2;
  const SkillDef* k0 = s0 == -1 ? &kStruggle : skill_def(c_[0].pet.skills[s0].id);
  const SkillDef* k1 = s1 == -1 ? &kStruggle : skill_def(c_[1].pet.skills[s1].id);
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
