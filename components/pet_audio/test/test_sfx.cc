// g++ -std=c++17 -I../include test_sfx.cc ../sfx.cc && ./a.out
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "audio.h"
using namespace lt::audio;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s ", #c); printf(" " __VA_ARGS__); printf("\n"); } } while (0)
int main() {
  static int16_t a[kRate * 2], b[kRate * 2]; size_t total = 0;
  for (int i = 0; i < (int)Sfx::Count; i++) {
    size_t n = render((Sfx)i, a, kRate * 2, 70), n2 = render((Sfx)i, b, kRate * 2, 70); CHECK(n == n2);
    CHECK(n == duration_ms((Sfx)i) * kRate / 1000, "sfx %d độ dài %zu ≠ %zu", i, n, duration_ms((Sfx)i) * kRate / 1000);
    CHECK(n > 0 && n <= (size_t)kRate * 2, "sfx %d dài %zu", i, n);
    CHECK(memcmp(a, b, n * 2) == 0, "sfx %d phải xác định", i);
    int peak = 0; long energy = 0; for (size_t k = 0; k < n; k++) { int v = abs(a[k]); if (v > peak) peak = v; energy += v; }
    CHECK(peak > 1500 && peak <= 12000, "sfx %d peak %d", i, peak); CHECK(energy / (long)n > 300, "sfx %d quá nhỏ", i);
    CHECK(abs(a[0]) < 3000 && abs(a[n - 1]) < 400, "sfx %d đầu/cuối phải êm (đầu %d, cuối %d)", i, a[0], a[n - 1]);
    total += n;
  }
  CHECK(render(Sfx::Hit, a, 100, 70) == 100, "cắt theo cap");
  CHECK(render(Sfx::Count, a, 100, 70) == 0);
  size_t n0 = render(Sfx::Tap, a, kRate, 0); int peak0 = 0; for (size_t k = 0; k < n0; k++) if (abs(a[k]) > peak0) peak0 = abs(a[k]); CHECK(peak0 == 0, "volume 0 = im lặng");
  printf("pet_audio: %d hiệu ứng, tổng %.1f giây, %d lỗi\n", (int)Sfx::Count, total / (double)kRate, fails);
  return fails ? 1 : 0;
}
