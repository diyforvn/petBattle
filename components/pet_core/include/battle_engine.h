// Deterministic 1v1 Battle Engine for serverless LAN P2P battles.
// Mirrors server/lib/battle.js and emits the exact same JSON events[] format.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include "pet_core.h"

namespace lt {

struct BattlePetData {
  char name[17];
  uint8_t species;
  uint8_t lvl;
  uint8_t iv[6];
  uint8_t tp[6];
  uint8_t nature;
  uint8_t bond;
  struct { uint8_t id, m; } skills[4];
  uint8_t nskills;
};

struct BattleCombatant {
  BattlePetData pet;
  uint8_t type;
  int16_t max_hp, hp;
  int16_t st[6];     // hp, atk, def, mag, res, spd
  int8_t stages[5];  // atk, def, mag, res, spd (-6..+6)
  uint8_t status;    // 0=none, 1=burn, 2=paralysis, 3=sleep
  uint8_t sleep_left;
  uint8_t pp[4];
};

class BattleEngine {
 public:
  void init(const BattlePetData& a, const BattlePetData& b, uint32_t seed);
  bool submit(int side, int slot);  // -1 = Vùng Vẫy (Struggle)
  bool ready() const { return !over_ && act_[0] != -2 && act_[1] != -2; }
  bool over() const { return over_; }
  int winner() const { return winner_; }
  int turn() const { return turn_; }
  void get_pp(int side, int out[4]) const;
  int get_hp(int side) const { return c_[side].hp; }
  int get_max_hp(int side) const { return c_[side].max_hp; }
  // Write match_found info[2] JSON array into buf
  size_t info_json(char* buf, size_t cap) const;
  // Resolve current turn (requires ready()) and serialize events[] JSON array into ev_buf
  size_t resolve_turn_json(char* ev_buf, size_t cap);
  // Extract BattlePetData from PetSave
  static BattlePetData from_save(const PetSave& p);
  // Parse BattlePetData from JSON string (returns false if invalid)
  static bool from_json(const char* json, BattlePetData& out);
  static size_t to_json(const BattlePetData& p, char* buf, size_t cap);

 private:
  uint32_t next_u32();
  double rand01();
  int rand_int(int lo, int hi);
  double eff_spd(int side) const;
  void check_faint(char* buf, size_t& pos, size_t cap);
  void finish(int winner, const char* reason, char* buf, size_t& pos, size_t cap);
  void use_skill(int side, int slot, char* buf, size_t& pos, size_t cap);
  int strike(int side, const SkillDef& sk, int mastery, char* buf, size_t& pos, size_t cap);
  void apply_drain_recoil(int side, int skill_id, int dealt, char* buf, size_t& pos, size_t cap);
  void change_stage(int side, int stat_idx, const char* stat_name, int n, char* buf, size_t& pos, size_t cap);
  void append(char* buf, size_t& pos, size_t cap, const char* fmt, ...);

  BattleCombatant c_[2];
  uint32_t rng_ = 1;
  int turn_ = 0;
  int act_[2] = {-2, -2};  // -2 = pending, -1 = Struggle, 0..3 = skill slot
  bool over_ = false;
  int winner_ = -1;
  bool first_ev_ = true;
};

}  // namespace lt
