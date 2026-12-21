// Test logic thuần trên máy: g++ -std=c++17 -I../include test_pet_core.cc ../pet_core.cc && ./a.out
#include <stdio.h>
#include <string.h>
#include "pet_core.h"
#include "test_vectors_gen.h"
using namespace lt;
using namespace lt::bal;
static int fails = 0, checks = 0;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d  %s  ", __FILE__, __LINE__, #c); printf(" " __VA_ARGS__); printf("\n"); } } while (0)
static const int64_t T9 = 1797472800LL;                 // 09:00 giờ VN (ban ngày, thú thức)
static const int64_t T23 = T9 + 14 * 3600;        // 23:00 giờ VN (ban đêm)

static void advance(PetSave& p, int64_t& now, int seconds, int step = 10) { for (int s = 0; s < seconds; s += step) { now += step; tick(p, now); } }
static PetSave hatched(int type, int64_t& now) {
  PetSave p; new_game(p, 12345); now = T9; start_egg(p, type, now); advance(p, now, kHatchSeconds + 120); return p;
}
static void set_lvl(PetSave& p, int lvl) { TickResult r; p.xp = xp_total(lvl); p.lvl = (uint8_t)lvl; r.leveled = true; (void)r; }

int main() {
  // 1) công thức khớp server (vector sinh từ JS)
  for (auto& v : lt_test::kStatVecs) {
    PetSave p; memset(&p, 0, sizeof p); p.species = v.species; p.lvl = v.lvl; p.nature = v.nature; memcpy(p.iv, v.iv, 6); memcpy(p.tp, v.tp, 6);
    int out[6]; calc_stats(p, out);
    for (int i = 0; i < 6; i++) CHECK(out[i] == v.expect[i], "sp%d L%d stat%d: C++=%d JS=%d", v.species, v.lvl, i, out[i], v.expect[i]);
  }
  for (auto& v : lt_test::kXpVecs) { CHECK(xp_total(v.lvl) == v.total); CHECK(xp_to_next(v.lvl) == v.to_next); CHECK(session_xp(v.lvl) == v.session, "L%d: %u vs %u", v.lvl, session_xp(v.lvl), v.session); }

  // 2) ấp trứng: chưa đủ giờ thì chưa nở; đủ giờ nở ra dạng 1 đúng hệ, học đúng skill Lv1
  { PetSave p; new_game(p, 7); int64_t now = T9; start_egg(p, 0, now);
    advance(p, now, kHatchSeconds - 300); CHECK(p.phase == PH_EGG);
    advance(p, now, 600); CHECK(p.phase == PH_PET); CHECK(p.species == 1, "Embi"); CHECK(p.lvl == 1);
    CHECK(p.nslots == 2 && p.slots[0].id == 1 && p.slots[1].id == 5, "tackle + ember_claw: %d,%d", p.slots[0].id, p.slots[1].id);
    for (int i = 0; i < 6; i++) CHECK(p.iv[i] <= kIvMax); }
  { PetSave p; new_game(p, 9); int64_t now = T9; start_egg(p, 3, now); int guard = 0; while (p.phase == PH_EGG && guard++ < 100) warm_egg(p, now); CHECK(p.hatch_left_s <= kHatchSeconds - kWarmTapDailyCap * kWarmTapSeconds, "giới hạn chạm/ngày"); CHECK(warm_egg(p, now) == R_CAP); }

  // 3) đói theo giờ thực (ban ngày, thú thức)
  { int64_t now; PetSave p = hatched(1, now); int h0 = need_pts(p, N_HUNGER); advance(p, now, 3600);
    int dh = h0 - need_pts(p, N_HUNGER); CHECK(dh >= 38 && dh <= 42, "đói giảm %d/giờ", dh); CHECK(!p.sleeping); }

  // 4) board tắt (gap > 15 phút) KHÔNG tính gì
  { int64_t now; PetSave p = hatched(1, now); int h0 = p.need[N_HUNGER]; uint32_t x0 = p.xp; now += 3 * 3600; TickResult r = tick(p, now);
    CHECK(r.offline_gap); CHECK(p.need[N_HUNGER] == h0); CHECK(p.xp == x0); }

  // 5) ngủ ban đêm: hồi năng lượng + XP thụ động, đói giảm chậm; sáng tự dậy
  { int64_t now; PetSave p = hatched(2, now); now = T23; p.last_tick = now; set_lvl(p, 20); p.need[N_ENERGY] = 100 * 60; uint32_t x0 = p.xp; int h0 = need_pts(p, N_HUNGER);
    advance(p, now, 8 * 3600, 30);
    CHECK(p.sleeping || local_is_night(now) == false); CHECK(need_pts(p, N_ENERGY) >= 750, "năng lượng %d", need_pts(p, N_ENERGY));
    uint32_t gain = p.xp - x0, want = session_xp(20) * 15 * 7 / 100;   // 23:00→06:00 = 7 giờ ngủ
    CHECK(gain + 3 >= want * 90 / 100 && gain <= want * 110 / 100 + 3, "XP ngủ %u (kỳ vọng ~%u)", gain, want);
    int dh = h0 - need_pts(p, N_HUNGER); CHECK(dh < 120, "đói khi ngủ %d", dh);
    advance(p, now, 2 * 3600, 30); CHECK(!p.sleeping, "7:00 phải thức"); }

  // 6) train: cooldown, năng lượng, level-up, tiến hóa Lv16 & Lv36, học skill
  { int64_t now; PetSave p = hatched(0, now); int n = 0; TickResult r;
    CHECK(train_stat(p, 3, 100, now) == R_OK); CHECK(train_stat(p, 3, 100, now + 60) == R_TOO_SOON);
    CHECK(train_skill(p, 0, 100, now + 31 * 60) == R_OK); CHECK(p.slots[0].mxp == 5, "mastery xp %d", p.slots[0].mxp);
    set_lvl(p, 15); p.xp = xp_total(16) - 1; p.need[N_ENERGY] = 1000 * 60; p.need[N_HUNGER] = 900 * 60; now += 3600; p.last_train = 0;
    CHECK(train_stat(p, 0, 150, now, &r) == R_OK); CHECK(p.lvl == 16 && r.evolved && p.species == 2, "Flarix: lvl %d sp %d", p.lvl, p.species);
    CHECK(strcmp(p.name, "Flarix") == 0, "tên mặc định đổi theo dạng mới");
    CHECK(p.learned & (1ull << 6) && p.learned & (1ull << 7), "học Lao Hỏa(Lv14) & đủ skill đến Lv16: %llx", (unsigned long long)p.learned);
    p.xp = xp_total(36) - 1; p.lvl = 35; p.need[N_ENERGY] = 1000 * 60; p.need[N_HUNGER] = 900 * 60; p.last_train = 0; now += 3600;
    CHECK(train_stat(p, 0, 150, now, &r) == R_OK); CHECK(p.species == 3 && p.lvl == 36, "Pyrofang"); CHECK(p.learned & (1ull << 9), "Pyro Nova Lv36");
    for (n = 0; n < 60; n++) { p.need[N_ENERGY] = 1000 * 60; p.need[N_HUNGER] = 900 * 60; p.last_train = 0; now += 3600; train_stat(p, 1, 150, now); }
    CHECK(p.lvl <= kLevelCap); }

  // 7) cho ăn / vitamin / giới hạn tp / mua bán
  { int64_t now; PetSave p = hatched(1, now); p.need[N_HUNGER] = 300 * 60;
    CHECK(use_item(p, 1, now) == R_OK); CHECK(need_pts(p, N_HUNGER) == 450, "no %d", need_pts(p, N_HUNGER)); CHECK(p.inv[1] == 2);
    p.need[N_HUNGER] = 990 * 60; CHECK(use_item(p, 1, now) == R_FULL); CHECK(use_item(p, 3, now) == R_NO_ITEM);
    CHECK(buy_item(p, 9, 1) == R_NO_COINS); p.coins = 200; CHECK(buy_item(p, 9, 1) == R_OK && p.coins == 80u, "coins %u", p.coins);
    p.coins = 100000; for (int i = 0; i < 40; i++) { buy_item(p, 9, 1); use_item(p, 9, now); }
    CHECK(p.tp[0] <= kTpPerStatCap, "tp cap %d", p.tp[0]); CHECK(buy_item(p, 9, 100) == R_BAD_ARG); }

  // 8) đánh thức giữa đêm bị phạt; ngủ chủ động ban ngày tự kết thúc sau giới hạn
  { int64_t now; PetSave p = hatched(4, now); now = T23; p.last_tick = now; advance(p, now, 120, 30); CHECK(p.sleeping);
    int hp0 = need_pts(p, N_HAPPY); wake_up(p, now); CHECK(!p.sleeping && need_pts(p, N_HAPPY) == hp0 - kWakePenalty); }
  { int64_t now; PetSave p = hatched(4, now); CHECK(put_to_sleep(p) == R_OK); CHECK(train_stat(p, 0, 100, now) == R_SLEEPING); advance(p, now, (kForcedSleepMaxMin + 20) * 60, 60); CHECK(!p.sleeping, "tự dậy sau %d phút", kForcedSleepMaxMin); }

  // 9) bệnh: hết sức khỏe => sick, không train/chơi, thuốc chữa
  { int64_t now; PetSave p = hatched(5, now); p.need[N_HUNGER] = 0; p.need[N_HEALTH] = 5 * 60; advance(p, now, 600, 30);
    CHECK(p.sick); CHECK(train_stat(p, 0, 100, now) == R_SICK); CHECK(play(p) == R_SICK);
    p.need[N_HUNGER] = 800 * 60; p.need[N_CLEAN] = 800 * 60; p.need[N_HAPPY] = 800 * 60; p.inv[7] = 1; CHECK(use_item(p, 7, now) == R_OK); CHECK(!p.sick, "thuốc chữa khỏi"); }

  // 10) phần thưởng trận: bị chặn nếu quá lớn
  { int64_t now; PetSave p = hatched(0, now); uint32_t x0 = p.xp; apply_battle_result(p, 999999, 99999, true); CHECK(p.xp - x0 <= session_xp(1) * 3); CHECK(p.coins <= kStartCoins + 500); CHECK(p.wins == 1); }

  // 11) JSON snapshot
  { int64_t now; PetSave p = hatched(0, now); char b[300]; size_t n = to_battle_json(p, b, sizeof b); CHECK(n > 0 && b[0] == '{' && b[n - 1] == '}'); CHECK(strstr(b, "\"species\":1") && strstr(b, "\"skills\":[{\"id\":1,\"m\":0},{\"id\":5,\"m\":0}]"), "%s", b);
    char tiny[20]; CHECK(to_battle_json(p, tiny, sizeof tiny) == 0, "buffer nhỏ phải trả 0"); }

  printf("pet_core: %d kiểm tra, %d lỗi\n", checks, fails);
  return fails ? 1 : 0;
}
