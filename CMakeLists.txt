cmake_minimum_required(VERSION 3.16)
# Linh Thú: project ESP-IDF RIÊNG (không chạy cùng xiaozhi); chỉ dùng lại pin map/driver của board diyfor_xz_m.
set(EXTRA_COMPONENT_DIRS ${CMAKE_CURRENT_LIST_DIR}/components)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(linhthu)
if(EXISTS "${CMAKE_CURRENT_LIST_DIR}/assets.bin")
  esptool_py_flash_to_partition(flash "assets" "${CMAKE_CURRENT_LIST_DIR}/assets.bin")
endif()
