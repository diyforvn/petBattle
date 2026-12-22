#include "assets.h"
#include <string.h>
#include <vector>
#include <esp_partition.h>
#include <esp_log.h>
static const char* TAG = "lt_assets";
namespace lt::assets {
struct Ent { char name[28]; uint32_t off, size; uint16_t w, h; uint8_t fmt, pad[3]; } __attribute__((packed));
static const uint8_t* g_base = nullptr; static std::vector<lv_image_dsc_t> g_dsc; static std::vector<const Ent*> g_ent;
bool init() {
  const esp_partition_t* p = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, (esp_partition_subtype_t)0x40, "assets");
  if (!p) { ESP_LOGE(TAG, "thiếu partition assets"); return false; }
  esp_partition_mmap_handle_t h; const void* m;
  esp_err_t err = esp_partition_mmap(p, 0, p->size, ESP_PARTITION_MMAP_DATA, &m, &h);
  if (err != ESP_OK) { ESP_LOGE(TAG, "mmap assets lỗi: %s (off=0x%lx size=0x%lx)", esp_err_to_name(err), (unsigned long)p->address, (unsigned long)p->size); return false; }
  g_base = (const uint8_t*)m;
  if (memcmp(g_base, "LTAS", 4) != 0) {
    ESP_LOGE(TAG, "sai magic assets tại 0x%lx: %02X %02X %02X %02X (hãy flash assets.bin vào partition 'assets'!)",
             (unsigned long)p->address, g_base[0], g_base[1], g_base[2], g_base[3]);
    g_base = nullptr;
    return false;
  }
  uint16_t cnt = *(const uint16_t*)(g_base + 6); const Ent* e = (const Ent*)(g_base + 12);
  g_dsc.resize(cnt); g_ent.resize(cnt);
  for (int i = 0; i < cnt; i++) {
    g_ent[i] = &e[i]; lv_image_dsc_t& d = g_dsc[i]; memset(&d, 0, sizeof d);
    d.header.magic = LV_IMAGE_HEADER_MAGIC; d.header.w = e[i].w; d.header.h = e[i].h; d.data = g_base + e[i].off; d.data_size = e[i].size;
    if (e[i].fmt == 0) { d.header.cf = LV_COLOR_FORMAT_I8; d.header.stride = e[i].w; } else { d.header.cf = LV_COLOR_FORMAT_RGB565; d.header.stride = e[i].w * 2; }
  }
  ESP_LOGI(TAG, "%d asset loaded from 0x%lx", cnt, (unsigned long)p->address); return true;
}
const lv_image_dsc_t* get(const char* name) {
  if (!g_base) return nullptr;
  for (size_t i = 0; i < g_ent.size(); i++) if (strncmp(g_ent[i]->name, name, 28) == 0) return &g_dsc[i];
  return nullptr;
}
}  // namespace lt::assets
