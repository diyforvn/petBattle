idf_component_register(SRCS "assets.cc" "ui.cc" "skill_fx.cc" "fonts/lt_font_vi_14.c" INCLUDE_DIRS "include" REQUIRES pet_core pet_audio pet_hal pet_config spi_flash esp_partition esp_timer)
target_compile_definitions(${COMPONENT_LIB} PRIVATE LT_HAS_VI_FONT LV_LVGL_H_INCLUDE_SIMPLE)
set_source_files_properties("fonts/lt_font_vi_14.c" PROPERTIES COMPILE_OPTIONS "-Wno-bidi-chars")
