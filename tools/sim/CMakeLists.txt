# Lab simulator: a lab's real LVGL screen code on the PC, drawn off-screen to PNGs.
# kitfw/sim.py (kit lab sim) configures it with:
#   LVGL_DIR   an LVGL source tree (a managed_components/lvgl__lvgl from any firmware build)
#   LAB_SIM    the project's sim/ folder (a lab's or an app's), whose sim.cmake sets LAB_SIM_SOURCES
#              and LAB_SIM_INCLUDES. REPO below is this framework, so an app elsewhere still finds the kits.
cmake_minimum_required(VERSION 3.16)
project(lab_sim C CXX)
set(CMAKE_CXX_STANDARD 17)

if(NOT LVGL_DIR OR NOT EXISTS "${LVGL_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "LVGL_DIR must point at an LVGL source tree (got '${LVGL_DIR}')")
endif()
if(NOT LAB_SIM OR NOT EXISTS "${LAB_SIM}/sim.cmake")
    message(FATAL_ERROR "LAB_SIM must point at a lab's sim/ folder with a sim.cmake (got '${LAB_SIM}')")
endif()
get_filename_component(REPO "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)

set(LV_BUILD_CONF_PATH "${CMAKE_CURRENT_LIST_DIR}/lv_conf.h" CACHE PATH "" FORCE)
set(CONFIG_LV_BUILD_DEMOS OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(LV_BUILD_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory("${LVGL_DIR}" lvgl)

set(LAB_SIM_SOURCES "")
set(LAB_SIM_INCLUDES "")
include("${LAB_SIM}/sim.cmake")

add_executable(lab_sim "${CMAKE_CURRENT_LIST_DIR}/lab_sim_main.c" ${LAB_SIM_SOURCES})
# shim/ stands in for the few ESP-IDF headers screen code includes (sdkconfig.h, esp_timer.h).
target_include_directories(lab_sim PRIVATE "${CMAKE_CURRENT_LIST_DIR}/shim" "${CMAKE_CURRENT_LIST_DIR}"
                           ${LAB_SIM_INCLUDES})
target_link_libraries(lab_sim PRIVATE lvgl)
