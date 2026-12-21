// In JSON BattlePet cho mọi hệ ở nhiều level; Node (tools/crosscheck_snapshot.js) kiểm bằng validatePet của server.
#include <stdio.h>
#include "pet_core.h"
using namespace lt;
using namespace lt::bal;
int main() {
  const int lv[] = {1, 8, 15, 16, 30, 35, 36, 50, 60};
  for (int t = 0; t < 6; t++) for (int L : lv) {
    PetSave p; new_game(p, 1000 + t * 31 + L); int64_t now = 1797472800LL; start_egg(p, t, now);
    for (int s = 0; s < kHatchSeconds + 120; s += 10) { now += 10; tick(p, now); }
    debug_set_level(p, L);
    for (int i = 0; i < 4; i++) if (i < p.nslots) p.slots[i].m = (uint8_t)(i % 4);
    char b[400]; if (!to_battle_json(p, b, sizeof b)) return 2;
    int st[6]; calc_stats(p, st);
    printf("%s|%d %d %d %d %d %d\n", b, st[0], st[1], st[2], st[3], st[4], st[5]);
  }
}
