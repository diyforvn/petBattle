#pragma once
#include "board.h"

namespace lt::hal::boards {

// Mỗi board định nghĩa 1 profile riêng — dễ mở rộng mà không sửa core HAL / UI.
const BoardProfile& get_active_profile();

const BoardProfile& diyfor_xz_m();
const BoardProfile& cyd_2432s028();
const BoardProfile& st7789_240x240();
const BoardProfile& st7789_240x280();
const BoardProfile& st7789_240x320();
const BoardProfile& st7789_320x170();
const BoardProfile& generic_custom();

}  // namespace lt::hal::boards
