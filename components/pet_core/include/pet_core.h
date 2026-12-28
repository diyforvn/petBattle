// pet_core — logic game thuần (không phụ thuộc ESP-IDF/LVGL) => chạy test trên máy.
// Tầng "core" theo kiến trúc hal/core/app: mọi hằng số lấy từ game_data_gen.h (sinh từ data/*.json).
#pragma once
#include <stdint.h>
#include <stddef.h>
#include "game_data_gen.h"

namespace lt {

enum Phase : uint8_t { PH_NONE = 0, PH_EGG = 1, PH_PET = 2 };
enum Need { N_HUNGER = 0, N_HAPPY, N_ENERGY, N_CLEAN, N_HEALTH, N_COUNT };
enum Result : uint8_t { R_OK = 0, R_NO_PET, R_SLEEPING, R_SICK, R_TOO_SOON, R_NO_ENERGY, R_HUNGRY, R_FULL, R_NO_ITEM, R_NO_COINS, R_BAD_ARG, R_CAP };

struct SkillSlot { uint8_t id; uint8_t m; uint16_t mxp; };       // m = mastery 0..3

// Trạng thái lưu NVS (blob). Needs lưu ×60 (điểm-phút) để cộng trừ nguyên theo phút.
struct PetSave {
  uint16_t ver;                 // = kSaveVer
  uint8_t phase, egg_type;
  int32_t hatch_left_s;
  char name[17];
  uint8_t species, lvl;
  uint32_t xp, xp_milli;
  uint8_t iv[6], tp[6];
  uint8_t nature, bond;
  SkillSlot slots[4]; uint8_t nslots;
  uint64_t learned[2];          // bit i = đã học skill id i (hỗ trợ 1..127)
  int32_t need[N_COUNT];        // 0..kNeedMax*60
  uint8_t sleeping, sleep_forced, sick;
  int32_t forced_min;           // số phút ngủ chủ động đã trôi qua
  int64_t last_tick, last_train, born_at;
  uint32_t coins;
  uint8_t inv[kItemCount + 1];
  uint8_t bond_today, warm_today; int32_t day_key;
  uint16_t wins, losses;
  uint32_t rng;
  // ---- Nâng cấp ấp trứng & thú đặc biệt (kSaveVer >= 2) ----
  uint16_t hatch_total_s;       // tổng thời gian ấp chuẩn
  uint16_t incubate_s;          // số giây ấp thực sự đã chờ (càng lâu chỉ số sau nở càng cao)
  uint16_t egg_taps;            // số lần gõ trứng để nứt nhanh
  uint8_t egg_crack;            // 0=nguyên, 1=rạn nhẹ, 2=nứt vừa, 3=sắp nở
  uint8_t rarity;               // 0=Thường, 1=Khá, 2=Đặc Biệt, 3=Huyền Thoại
  // ---- AI chiến đấu tự học (Q-Learning gọn nhẹ, kSaveVer >= 4) ----
  uint16_t ai_battles;          // số trận đã học
  int8_t ai_q[12][4];           // [state: hp(2)*sp(2)*matchup(3)][action: basic/dmg/status/heal] (-60..+60)
};

// Cấu trúc lưu nhiều con thú (tối đa 6 - 1 cho mỗi hệ)
constexpr int kMaxPets = 6;

struct MultiPetSave {
  uint16_t ver;                 // = kMultiSaveVer
  PetSave pets[kMaxPets];       // Mảng 6 con thú
  int8_t active_pet;            // Index của con đang hoạt động (-1 = chưa có)
  uint32_t coins;               // Tinh Quang chung
  uint8_t inv[kItemCount + 1];  // Kho vật phẩm chung
  uint8_t admin_pet_mask;       // Bit i = slot i được tạo bằng chức năng Admin (dùng padding cũ)
};
constexpr uint16_t kSaveVer = 4;
constexpr uint16_t kMultiSaveVer = 5;

struct TickResult {
  bool offline_gap = false, hatched = false, leveled = false, evolved = false, fell_asleep = false, woke = false, got_sick = false;
  uint8_t new_skills[4] = {0, 0, 0, 0}; uint8_t n_new = 0;
  int minutes = 0;
};

// ---- công thức (khớp server/lib/pet.js, kiểm bằng test_vectors_gen.h) ----
uint32_t xp_total(int lvl);
uint32_t xp_to_next(int lvl);
uint32_t session_xp(int lvl);
int stage_for_level(int lvl);
inline bool has_learned(const PetSave& p, int skill_id) {
  return skill_id >= 1 && skill_id < 128 && (p.learned[skill_id >> 6] & (1ull << (skill_id & 63))) != 0;
}
inline void set_learned(PetSave& p, int skill_id) {
  if (skill_id >= 1 && skill_id < 128) p.learned[skill_id >> 6] |= (1ull << (skill_id & 63));
}
void calc_stats(const PetSave& p, int out[6]);
int iv_sum(const PetSave& p);
const char* rarity_name(int rarity);
const char* species_rarity_name(int rarity);
int calc_egg_crack(const PetSave& p);
int hatch_chance_pct(int species_id);   // % nở ra đúng loài này khi ấp trứng cùng hệ
int skill_sp_cost(const SkillDef* sk);  // chi phí Nộ (SP) để ra skill
int init_sp_for_species(int species_id);// lượng Nộ ban đầu theo độ hiếm loài
int ai_iq(const PetSave& p);            // chỉ số thông minh chiến đấu 0..100
void ai_update(PetSave& p, int state, int action, int reward);
void ai_finish_battle(PetSave& p, bool won);

// ---- vòng đời ----
void new_game(PetSave& p, uint32_t seed);
bool start_egg(PetSave& p, int type, int64_t now);
TickResult tick(PetSave& p, int64_t now);                         // gọi định kỳ (vài giây/lần); tự tính theo phút
void tick_egg_second(PetSave& p, int64_t now, TickResult* out = nullptr);  // đếm ngược trứng từng giây (không cần NTP)
Result warm_egg(PetSave& p, int64_t now);
Result knock_egg(PetSave& p, int64_t now, TickResult* out = nullptr);      // gõ vào trứng để nứt nhanh (có thể nở ngay!)
// ---- hành động ----
Result use_item(PetSave& p, int item_id, int64_t now);            // tiêu 1 vật phẩm trong kho
Result buy_item(PetSave& p, int item_id, int qty);
Result play(PetSave& p);
Result train_stat(PetSave& p, int stat, int mult_x100, int64_t now, TickResult* out = nullptr);
Result train_skill(PetSave& p, int slot, int mult_x100, int64_t now, TickResult* out = nullptr);
Result put_to_sleep(PetSave& p);
Result wake_up(PetSave& p, int64_t now);
Result equip_skill(PetSave& p, int slot, int skill_id);
void apply_battle_result(PetSave& p, int xp, int coins, bool won, TickResult* out = nullptr);
void debug_set_level(PetSave& p, int lvl, TickResult* out = nullptr);  // chỉ dùng cho test/menu dev
bool release_pet(MultiPetSave& mp, int index);                         // xoá/thả 1 thú trong slot 0..kMaxPets-1
bool admin_spawn_pet(PetSave& p, int species_id, int lvl, int64_t now); // nhánh admin: tạo thẳng thú không cần ấp
bool local_is_night(int64_t t);                                   // 22:00–06:00 theo giờ địa phương
bool local_is_nap(int64_t t);
const SpeciesDef* species_def(int id);
const SkillDef* skill_def(int id);
const ItemDef* item_def(int id);
// ---- tuần tự hóa ----
size_t to_battle_json(const PetSave& p, char* buf, size_t cap); // BattlePet theo schema/pet.schema.json
inline int need_pts(const PetSave& p, int n) { return p.need[n] / 60; }
}  // namespace lt
