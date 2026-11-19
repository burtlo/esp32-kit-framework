cmake_minimum_required(VERSION 3.16)
# Kits come from main/idf_component.yml; the board from -DKIT_BOARD=<type> (boards/). See cmake/kit_project.cmake.
get_filename_component(KIT_FRAMEWORK "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
# Only what main requires is built: kits the lab does not use (kit_lab_net) stay out.
set(COMPONENTS main)
include("${KIT_FRAMEWORK}/cmake/kit_project.cmake")
project(lab01_lvgl_memory)
kit_project_finish()
