#include "audio.h"
namespace lt::audio {
namespace {
enum W : uint8_t { SQ, TRI, NOI, SAW };
struct Note { uint16_t hz; uint16_t ms; W w; };
#define A3 220
#define B3 247
#define C4 262
#define D4 294
#define E4 330
#define F4 349
#define G4 392
#define A4 440
#define B4 494
#define C5 523
#define D5 587
#define E5 659
#define F5 698
#define G5 784
#define A5 880
#define B5 988
#define C6 1047
#define D6 1175
#define E6 1319
#define G6 1568

constexpr Note kTap[] = {{1100, 18, SQ}, {1480, 18, TRI}};
constexpr Note kEat[] = {{380, 45, SQ}, {0, 18, SQ}, {440, 45, SQ}, {0, 18, SQ}, {520, 50, SQ}, {0, 18, SQ}, {660, 75, TRI}};
constexpr Note kHappy[] = {{C5, 65, SQ}, {E5, 65, SQ}, {G5, 70, SQ}, {C6, 130, TRI}};
constexpr Note kLevel[] = {{C5, 80, SQ}, {E5, 80, SQ}, {G5, 80, SQ}, {C6, 90, SQ}, {G5, 60, TRI}, {C6, 220, SQ}};
constexpr Note kEvolve[] = {
  {C4, 85, TRI}, {E4, 85, TRI}, {G4, 85, TRI}, {C5, 85, TRI},
  {E5, 85, SQ}, {G5, 85, SQ}, {C6, 85, SQ}, {E6, 95, SQ},
  {0, 50, SQ}, {C6, 80, SQ}, {E6, 80, SQ}, {G6, 280, SQ}
};
constexpr Note kHit[] = {{160, 35, NOI}, {120, 80, SAW}};
constexpr Note kCrit[] = {{0, 50, NOI}, {980, 35, SQ}, {0, 40, NOI}, {1320, 40, SQ}, {100, 130, SAW}};
constexpr Note kFaint[] = {{G4, 100, TRI}, {F4, 100, TRI}, {E4, 110, TRI}, {D4, 110, TRI}, {C4, 130, TRI}, {180, 300, TRI}};
constexpr Note kWin[] = {{C5, 95, SQ}, {C5, 95, SQ}, {C5, 95, SQ}, {G4, 95, SQ}, {A4, 95, SQ}, {C5, 110, SQ}, {0, 35, SQ}, {A4, 85, SQ}, {C5, 300, SQ}};
constexpr Note kLose[] = {{E4, 150, TRI}, {D4, 150, TRI}, {C4, 210, TRI}, {B3, 210, TRI}, {A3, 380, TRI}};
constexpr Note kErr[] = {{220, 80, SQ}, {0, 35, SQ}, {155, 130, SAW}};

// Âm thanh mới sinh động
constexpr Note kEggTap[] = {{620, 22, TRI}, {0, 10, SQ}, {340, 28, NOI}};
constexpr Note kEggCrack[] = {{900, 18, NOI}, {0, 15, SQ}, {1400, 22, NOI}, {480, 30, SQ}, {1800, 25, NOI}};
constexpr Note kHatch[] = {{C5, 70, TRI}, {D5, 70, TRI}, {E5, 70, TRI}, {G5, 80, SQ}, {0, 25, SQ}, {E5, 65, SQ}, {G5, 65, SQ}, {C6, 260, SQ}};
constexpr Note kSpecial[] = {{E5, 65, TRI}, {G5, 65, TRI}, {B5, 65, TRI}, {E6, 75, SQ}, {D6, 65, SQ}, {E6, 65, SQ}, {G6, 300, TRI}};
constexpr Note kBath[] = {{520, 35, TRI}, {780, 35, TRI}, {640, 35, TRI}, {980, 40, TRI}, {760, 35, TRI}, {1180, 65, TRI}, {0, 20, NOI}, {1020, 80, TRI}};
constexpr Note kPlay[] = {{G5, 55, SQ}, {E5, 55, SQ}, {A5, 60, SQ}, {G5, 55, SQ}, {C6, 120, TRI}};
constexpr Note kSleep[] = {{E5, 140, TRI}, {D5, 140, TRI}, {C5, 160, TRI}, {G4, 240, TRI}};
constexpr Note kWake[] = {{C5, 65, TRI}, {E5, 65, TRI}, {G5, 65, TRI}, {B5, 65, TRI}, {C6, 140, TRI}};
constexpr Note kAttack[] = {{540, 28, SAW}, {380, 28, SAW}, {220, 45, NOI}};
constexpr Note kBuff[] = {{C5, 50, TRI}, {E5, 50, TRI}, {G5, 55, TRI}, {C6, 95, TRI}};
constexpr Note kDebuff[] = {{G4, 65, SAW}, {E4, 65, SAW}, {C4, 110, SAW}};
constexpr Note kHeal[] = {{A4, 65, TRI}, {C5, 65, TRI}, {E5, 65, TRI}, {A5, 120, TRI}};
constexpr Note kMiss[] = {{760, 45, TRI}, {520, 45, TRI}, {320, 75, TRI}};
constexpr Note kP2pSeek[] = {{880, 35, TRI}, {0, 45, SQ}, {1175, 45, TRI}};
constexpr Note kMatchFound[] = {{C5, 65, SQ}, {E5, 65, SQ}, {G5, 65, SQ}, {C6, 65, SQ}, {G5, 45, SQ}, {C6, 180, SQ}};
constexpr Note kRematch[] = {{E5, 60, SQ}, {G5, 60, SQ}, {C6, 140, SQ}};

// Tiếng kêu theo hệ: sinh động và dễ nhận diện!
constexpr Note kC0[] = {{480, 35, SAW}, {680, 40, SAW}, {960, 55, SAW}, {720, 45, NOI}, {880, 75, SAW}};                  // Lửa: rực cháy, gầm nhẹ
constexpr Note kC1[] = {{560, 45, TRI}, {860, 45, TRI}, {480, 40, TRI}, {940, 50, TRI}, {680, 45, TRI}, {1120, 75, TRI}}; // Nước: bong bóng lí lắc
constexpr Note kC2[] = {{330, 75, TRI}, {392, 70, TRI}, {494, 70, TRI}, {392, 110, TRI}};                                 // Mộc: ấm áp như sáo gỗ
constexpr Note kC3[] = {{1480, 22, SQ}, {0, 12, SQ}, {1980, 25, SQ}, {0, 12, SQ}, {1560, 22, SQ}, {0, 12, SQ}, {2220, 55, SQ}, {1760, 45, SQ}}; // Điện: tia sét tí tách
constexpr Note kC4[] = {{130, 95, SAW}, {100, 115, SAW}, {82, 135, SAW}, {110, 55, NOI}};                                 // Đất: trầm hùng, nặng chắc
constexpr Note kC5[] = {{1320, 38, TRI}, {1760, 38, TRI}, {1560, 35, TRI}, {2093, 60, TRI}, {1760, 45, TRI}, {2349, 80, TRI}}; // Gió: hót cao vút

struct Seq { const Note* n; int cnt; };
#define SEQ(a) {a, (int)(sizeof(a) / sizeof(a[0]))}
constexpr Seq kSeq[] = {
  SEQ(kTap), SEQ(kEat), SEQ(kHappy), SEQ(kLevel), SEQ(kEvolve), SEQ(kHit), SEQ(kCrit), SEQ(kFaint), SEQ(kWin), SEQ(kLose), SEQ(kErr),
  SEQ(kEggTap), SEQ(kEggCrack), SEQ(kHatch), SEQ(kSpecial), SEQ(kBath), SEQ(kPlay), SEQ(kSleep), SEQ(kWake),
  SEQ(kAttack), SEQ(kBuff), SEQ(kDebuff), SEQ(kHeal), SEQ(kMiss), SEQ(kP2pSeek), SEQ(kMatchFound), SEQ(kRematch),
  SEQ(kC0), SEQ(kC1), SEQ(kC2), SEQ(kC3), SEQ(kC4), SEQ(kC5)
};
static_assert(sizeof(kSeq) / sizeof(kSeq[0]) == (size_t)Sfx::Count, "thiếu bảng nốt cho một Sfx");

static size_t render_seq(const Seq& q, int pitch_pct, int16_t* out, size_t cap, int volume) {
  if (!out) return 0;
  size_t pos = 0; uint32_t lfsr = 0xACE1u;
  const int amp = 12000 * (volume < 0 ? 0 : volume > 100 ? 100 : volume) / 100;
  for (int i = 0; i < q.cnt; i++) {
    const Note& n = q.n[i];
    size_t len = (size_t)n.ms * kRate / 1000;
    uint32_t hz = n.hz ? (uint32_t)n.hz * pitch_pct / 100 : 0;
    uint32_t phase = 0;
    for (size_t k = 0; k < len && pos < cap; k++, pos++) {
      int32_t v = 0;
      if (n.w == NOI) {
        lfsr = (lfsr >> 1) ^ (-(lfsr & 1u) & 0xB400u);
        v = (lfsr & 1) ? amp : -amp;
        if (hz) { v = v / 2 + ((phase & 0x8000) ? amp / 2 : -amp / 2); phase += hz * 65536u / kRate; }
      } else if (hz) {
        phase += hz * 65536u / kRate;
        uint32_t p = phase & 0xFFFF;
        if (n.w == SQ) v = p < 0x8000 ? amp : -amp;
        else if (n.w == SAW) v = (int32_t)(p - 0x8000) * amp / 0x8000;
        else v = (int32_t)((p < 0x8000 ? (int32_t)p : (int32_t)(0xFFFF - p)) - 0x4000) * amp / 0x4000;
      }
      // bao hình: vào nhanh 2 ms, ra tuyến tính 25% cuối nốt (tránh tiếng lách cách)
      size_t att = (size_t)2 * kRate / 1000, rel = len / 4;
      int32_t g = 256;
      if (k < att && att) g = (int32_t)(256 * k / att);
      else if (rel && k + rel > len) g = (int32_t)(256 * (len - k) / rel);
      out[pos] = (int16_t)(v * g / 256);
    }
  }
  return pos;
}
}  // namespace

size_t duration_ms(Sfx s) {
  if (s >= Sfx::Count) return 0;
  size_t t = 0; const Seq& q = kSeq[(int)s];
  for (int i = 0; i < q.cnt; i++) t += q.n[i].ms;
  return t;
}

size_t render(Sfx s, int16_t* out, size_t cap, int volume) {
  if (s >= Sfx::Count || !out) return 0;
  return render_seq(kSeq[(int)s], 100, out, cap, volume);
}

size_t render_cry(int type, int stage, int16_t* out, size_t cap, int volume) {
  int t = type < 0 ? 0 : type > 5 ? 5 : type;
  // Stage 1: cao/dễ thương (115%), Stage 2: trung (100%), Stage 3: trầm/uy lực (80%)
  int pitch = (stage <= 1) ? 115 : (stage == 2) ? 100 : 80;
  return render_seq(kSeq[(int)Sfx::Cry0 + t], pitch, out, cap, volume);
}
}  // namespace lt::audio
