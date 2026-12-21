#pragma once
// Âm thanh chiptune: tổng hợp từ bảng nốt (không cần file âm thanh). Lõi `sfx.cc` thuần C++ (test được trên máy).
#include <stddef.h>
#include <stdint.h>
namespace lt::audio {
enum class Sfx : uint8_t {
  Tap, Eat, Happy, LevelUp, Evolve, Hit, Crit, Faint, Win, Lose, Error,
  EggTap, EggCrack, Hatch, Special, Bath, Play, Sleep, Wake,
  Attack, Buff, Debuff, Heal, Miss, P2pSeek, MatchFound, Rematch,
  Cry0, Cry1, Cry2, Cry3, Cry4, Cry5,
  Count
};
constexpr int kRate = 16000;
// Render vào out (mono int16). Trả số mẫu ghi (≤ cap). volume 0..100.
size_t render(Sfx s, int16_t* out, size_t cap, int volume = 70);
// Render tiếng kêu theo hệ + cấp tiến hóa (stage 1..3: càng cao càng trầm & vang!)
size_t render_cry(int type, int stage, int16_t* out, size_t cap, int volume = 70);
size_t duration_ms(Sfx s);
inline Sfx cry_for_type(int type) { return (Sfx)((int)Sfx::Cry0 + (type < 0 ? 0 : type > 5 ? 5 : type)); }
// --- driver I2S (chỉ trong ESP-IDF; xem audio_out.cc) ---
void init();                      // loa I2S theo pin map diyfor_xz_m (BCLK11 WS12 DOUT13)
void play(Sfx s);                 // không chặn; bỏ qua nếu đang mute
void play_cry(int type, int stage = 1);  // phát tiếng kêu theo hệ + dạng tiến hóa
void play_force(Sfx s);           // phát kể cả khi thú vừa đi ngủ (vd tiếng ru ngủ)
void set_mute(bool m);            // gọi khi thú ngủ
void set_volume(int pct);
}
