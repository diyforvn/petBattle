#!/usr/bin/env bash
# Tạo font LVGL có đủ dấu tiếng Việt (Montserrat mặc định KHÔNG có).
# Cần: npm i -g lv_font_conv. Font mặc định: tools/fonts/NotoSans-Bold.ttf (OFL).
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
TTF="${1:-$SCRIPT_DIR/fonts/NotoSans-Bold.ttf}"
SIZE="${2:-14}"
FONT_DIR="$ROOT_DIR/components/pet_ui/fonts"

if ! command -v lv_font_conv >/dev/null 2>&1; then
  echo "Không tìm thấy lv_font_conv. Cài bằng: npm i -g lv_font_conv" >&2
  exit 1
fi
if [[ ! -f "$TTF" ]]; then
  echo "Không tìm thấy font TTF: $TTF" >&2
  exit 1
fi

mkdir -p "$FONT_DIR"
OUT="$FONT_DIR/lt_font_vi_${SIZE}.c"
lv_font_conv --font "$TTF" --size "$SIZE" --bpp 4 --format lvgl --no-compress \
  -r 0x20-0x7E -r 0xA0-0x24F -r 0x2000-0x206F -r 0x20A0-0x20CF -r 0x1E00-0x1EFF \
  --lv-font-name "lt_font_vi_${SIZE}" -o "$OUT"

echo "Đã tạo $OUT"
echo "Đã thêm SRCS và LT_HAS_VI_FONT trong components/pet_ui/CMakeLists.txt"
