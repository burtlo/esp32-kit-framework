# Host tests for the kits on real LVGL, built 32-bit like the boards (kitfw/host_build.py).
# LVGL comes from build/lvgl (kitfw/fetch_lvgl.py), the release the board packages use.
cmake_minimum_required(VERSION 3.16)
project(kit_host_tests C CXX)
get_filename_component(REPO "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
set(KITS "${REPO}/kits")
set(LV_BUILD_CONF_PATH "${CMAKE_CURRENT_LIST_DIR}/lv_conf.h" CACHE PATH "" FORCE)
set(CONFIG_LV_BUILD_DEMOS OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(LV_BUILD_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory("${REPO}/build/lvgl" lvgl)

add_executable(kit_core_test "${KITS}/kit_core/test_host/kit_core_test.cpp")
target_include_directories(kit_core_test PRIVATE "${KITS}/kit_core/include")
target_compile_features(kit_core_test PRIVATE cxx_std_14)

add_executable(kit_ui_test "${KITS}/kit_ui/test_host/kit_ui_test.cpp" "${KITS}/kit_ui/src/kit_ui_view_kit.cpp")
target_include_directories(kit_ui_test PRIVATE "${KITS}/kit_ui/include")
target_compile_features(kit_ui_test PRIVATE cxx_std_14)
target_link_libraries(kit_ui_test PRIVATE lvgl m)

add_executable(kit_sound_test "${KITS}/kit_sound/test_host/kit_sound_test.cpp" "${KITS}/kit_sound/src/kit_sound.cpp")
target_include_directories(kit_sound_test PRIVATE "${KITS}/kit_sound/include")
target_compile_features(kit_sound_test PRIVATE cxx_std_14)
target_link_libraries(kit_sound_test PRIVATE m)

add_executable(kit_probe_test "${KITS}/kit_probe/test_host/kit_probe_test.cpp")
target_include_directories(kit_probe_test PRIVATE "${KITS}/kit_probe/include")
target_compile_features(kit_probe_test PRIVATE cxx_std_14)

add_executable(kit_link_test "${KITS}/kit_link/test_host/kit_link_test.cpp")
target_include_directories(kit_link_test PRIVATE "${KITS}/kit_link/include")
target_compile_features(kit_link_test PRIVATE cxx_std_14)
