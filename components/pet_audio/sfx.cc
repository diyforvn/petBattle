#include "audio.h"
namespace lt::audio {
namespace {
enum W : uint8_t { SQ, TRI, NOI };
struct Note { uint16_t hz; uint16_t ms; W w; };
#define C4 262
#define E4 330
#define G4 392
#define A4 440
#define C5 523
#define D5 587
#define E5 659
#define G5 784
#define A5 880
#define C6 1047
#define E6 1319
constexpr Note kTap[] = {{1200, 25, SQ}};
constexpr Note kEat[] = {{400, 50, SQ}, {0, 20, SQ}, {400, 50, SQ}, {0, 20, SQ}, {500, 70, SQ}};
constexpr Note kHappy[] = {{C5, 80, SQ}, {E5, 80, SQ}, {G5, 120, SQ}};
constexpr Note kLevel[] = {{C5, 90, SQ}, {E5, 90, SQ}, {G5, 90, SQ}, {C6, 220, SQ}};
constexpr Note kEvolve[] = {{C4, 100, TRI}, {E4, 100, TRI}, {G4, 100, TRI}, {C5, 100, TRI}, {E5, 100, SQ}, {G5, 100, SQ}, {C6, 100, SQ}, {E6, 100, SQ}, {0, 60, SQ}, {C6, 100, SQ}, {E6, 100, SQ}, {C6, 380, SQ}};
constexpr Note kHit[] = {{0, 60, NOI}, {140, 90, SQ}};
constexpr Note kCrit[] = {{0, 70, NOI}, {900, 40, SQ}, {0, 60, NOI}, {120, 130, SQ}};
constexpr Note kFaint[] = {{G4, 120, TRI}, {E4, 120, TRI}, {C4, 120, TRI}, {196, 320, TRI}};
constexpr Note kWin[] = {{C5, 110, SQ}, {C5, 110, SQ}, {C5, 110, SQ}, {G4, 110, SQ}, {A4, 110, SQ}, {C5, 110, SQ}, {0, 40, SQ}, {A4, 90, SQ}, {C5, 300, SQ}};
constexpr Note kLose[] = {{E4, 160, TRI}, {D5 / 2, 160, TRI}, {C4, 240, TRI}, {A4 / 2, 400, TRI}};
constexpr Note kErr[] = {{200, 90, SQ}, {0, 40, SQ}, {160, 140, SQ}};
// Tiếng kêu theo hệ: Lửa (vút lên, rè), Nước (bong bóng), Mộc (nhẹ, trầm ấm), Điện (nhấp nháy), Đất (trầm nặng), Gió (hót)
constexpr Note kC0[] = {{500, 40, SQ}, {700, 40, SQ}, {900, 60, SQ}, {0, 20, SQ}, {800, 90, NOI}};
constexpr Note kC1[] = {{600, 50, TRI}, {900, 50, TRI}, {500, 50, TRI}, {850, 50, TRI}, {450, 90, TRI}};
constexpr Note kC2[] = {{330, 90, TRI}, {392, 90, TRI}, {330, 140, TRI}};
constexpr Note kC3[] = {{1500, 25, SQ}, {0, 15, SQ}, {1800, 25, SQ}, {0, 15, SQ}, {1500, 25, SQ}, {0, 15, SQ}, {2000, 60, SQ}};
constexpr Note kC4[] = {{110, 120, SQ}, {90, 160, SQ}, {0, 30, NOI}};
constexpr Note kC5[] = {{1400, 40, TRI}, {1800, 40, TRI}, {1600, 40, TRI}, {2100, 70, TRI}, {1700, 90, TRI}};
struct Seq { const Note* n; int cnt; };
#define SEQ(a) {a, (int)(sizeof(a) / sizeof(a[0]))}
constexpr Seq kSeq[] = {SEQ(kTap), SEQ(kEat), SEQ(kHappy), SEQ(kLevel), SEQ(kEvolve), SEQ(kHit), SEQ(kCrit), SEQ(kFaint), SEQ(kWin), SEQ(kLose), SEQ(kErr),
                        SEQ(kC0), SEQ(kC1), SEQ(kC2), SEQ(kC3), SEQ(kC4), SEQ(kC5)};
static_assert(sizeof(kSeq) / sizeof(kSeq[0]) == (size_t)Sfx::Count, "thiếu bảng nốt cho một Sfx");
}  // namespace

size_t duration_ms(Sfx s) { if (s >= Sfx::Count) return 0; size_t t = 0; const Seq& q = kSeq[(int)s]; for (int i = 0; i < q.cnt; i++) t += q.n[i].ms; return t; }

size_t render(Sfx s, int16_t* out, size_t cap, int volume) {
  if (s >= Sfx::Count || !out) return 0;
  const Seq& q = kSeq[(int)s]; size_t pos = 0; uint32_t lfsr = 0xACE1u;
  const int amp = 12000 * (volume < 0 ? 0 : volume > 100 ? 100 : volume) / 100;
  for (int i = 0; i < q.cnt; i++) {
    const Note& n = q.n[i]; size_t len = (size_t)n.ms * kRate / 1000; uint32_t phase = 0;
    for (size_t k = 0; k < len && pos < cap; k++, pos++) {
      int32_t v = 0;
      if (n.w == NOI) { lfsr = (lfsr >> 1) ^ (-(lfsr & 1u) & 0xB400u); v = (lfsr & 1) ? amp : -amp; if (n.hz) { /* noise có nền tần số: lọc thô */ v = v / 2 + ((phase & 0x8000) ? amp / 2 : -amp / 2); phase += (uint32_t)n.hz * 65536u / kRate; } }
      else if (n.hz) {
        phase += (uint32_t)n.hz * 65536u / kRate; uint32_t p = phase & 0xFFFF;
        v = n.w == SQ ? (p < 0x8000 ? amp : -amp) : (int32_t)((p < 0x8000 ? (int32_t)p : (int32_t)(0xFFFF - p)) - 0x4000) * amp / 0x4000;
      }
      // bao hình: vào nhanh 2 ms, ra tuyến tính 25% cuối nốt (tránh tiếng lách cách)
      size_t att = (size_t)2 * kRate / 1000, rel = len / 4; int32_t g = 256;
      if (k < att) g = (int32_t)(256 * k / att); else if (k + rel > len) g = (int32_t)(256 * (len - k) / rel);
      out[pos] = (int16_t)(v * g / 256);
    }
  }
  return pos;
}
}  // namespace lt::audio
