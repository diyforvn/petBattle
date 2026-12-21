cmake_minimum_required(VERSION 3.16)
# Linh Thú: project ESP-IDF RIÊNG (không chạy cùng xiaozhi); chỉ dùng lại pin map/driver của board diyfor_xz_m.
set(EXTRA_COMPONENT_DIRS ${CMAKE_CURRENT_LIST_DIR}/components)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(linhthu)
