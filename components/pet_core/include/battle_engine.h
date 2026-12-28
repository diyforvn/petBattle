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
  uint8_t sp, max_sp; // Nội năng / Nộ (0..100) — đánh thường tích Nộ, đủ Nộ mới ra skill
  int16_t st[6];     // hp, atk, def, mag, res, spd
  int8_t stages[5];  // atk, def, mag, res, spd (-6..+6)
  uint8_t status;    // 0=none, 1=burn, 2=paralysis, 3=sleep
  uint8_t sleep_left;
  uint8_t pp[4];
};

// Giá trị slot đặc biệt khi gọi submit():
//   0..3 = kỹ năng ô 0..3 (cần pp > 0 và sp >= skill_sp_cost)
//   -1   = Vùng Vẫy (Struggle)
//   -2   = Đánh thường tích Nộ (+30 SP)
//   -99  = pending (chưa chọn hành động)
constexpr int kSlotStruggle = -1;
constexpr int kSlotBasic    = -2;
constexpr int kSlotPending  = -99;
constexpr int kBasicSpGain  = 30;
constexpr int kHitSpGain    = 10;

class BattleEngine {
 public:
  void init(const BattlePetData& a, const BattlePetData& b, uint32_t seed);
  bool submit(int side, int slot);  // 0..3 = skill, -1 = Vùng Vẫy, -2 = Đánh thường (+30 SP)
  int auto_pick(int side, const int8_t q_table[12][4] = nullptr) const;
  int ai_state(int side) const;     // 0..11: hp(2)*sp(2)*matchup(3)
  static int ai_action_for_slot(int slot, const BattlePetData& pet);
  bool ready() const { return !over_ && act_[0] != kSlotPending && act_[1] != kSlotPending; }
  bool over() const { return over_; }
  int winner() const { return winner_; }
  int turn() const { return turn_; }
  void get_pp(int side, int out[4]) const;
  int get_sp(int side) const { return (side >= 0 && side <= 1) ? c_[side].sp : 0; }
  int get_hp(int side) const { return c_[side].hp; }
  int get_max_hp(int side) const { return c_[side].max_hp; }
  int get_species(int side) const { return (side >= 0 && side <= 1) ? c_[side].pet.species : 1; }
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
  void gain_sp(int side, int amt, char* buf, size_t& pos, size_t cap);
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
  int act_[2] = {kSlotPending, kSlotPending};
  bool over_ = false;
  int winner_ = -1;
  bool first_ev_ = true;
};

}  // namespace lt
