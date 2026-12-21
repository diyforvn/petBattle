#pragma once
#include <lvgl.h>
namespace lt::assets {
bool init();                                       // mmap partition 'assets' (tools/pack_assets.py)
const lv_image_dsc_t* get(const char* name);       // vd "fire_1_idle0", "bg_day", "icon_food", "egg_fire_idle"; nullptr nếu không có
}
