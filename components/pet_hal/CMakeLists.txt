idf_component_register(SRCS "board.cc" "boards/board_profiles.cc" INCLUDE_DIRS "include" REQUIRES esp_driver_gpio esp_driver_spi esp_driver_ledc esp_lcd esp_timer)
