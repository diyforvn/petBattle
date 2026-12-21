// Ghép mọi hiệu ứng (cách nhau 0.3 s) ra WAV 16 kHz mono để nghe thử: ./dump_wav out.wav
#include <stdio.h>
#include <string.h>
#include <vector>
#include "audio.h"
using namespace lt::audio;
int main(int, char** v) {
  std::vector<int16_t> all, buf(kRate * 2);
  for (int i = 0; i < (int)Sfx::Count; i++) { size_t n = render((Sfx)i, buf.data(), buf.size(), 70); all.insert(all.end(), buf.begin(), buf.begin() + n); all.insert(all.end(), kRate * 3 / 10, 0); }
  FILE* f = fopen(v[1], "wb"); uint32_t db = all.size() * 2, rt = kRate, br = kRate * 2, fs = 16, ck = 36 + db; uint16_t pcm = 1, ch = 1, ba = 2, bp = 16;
  fwrite("RIFF", 1, 4, f); fwrite(&ck, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f); fwrite(&fs, 4, 1, f); fwrite(&pcm, 2, 1, f); fwrite(&ch, 2, 1, f); fwrite(&rt, 4, 1, f); fwrite(&br, 4, 1, f); fwrite(&ba, 2, 1, f); fwrite(&bp, 2, 1, f);
  fwrite("data", 1, 4, f); fwrite(&db, 4, 1, f); fwrite(all.data(), 2, all.size(), f); fclose(f); return 0; }
