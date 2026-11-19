# Include this in a project's CMakeLists.txt in place of ESP-IDF's project.cmake:
#
#   cmake_minimum_required(VERSION 3.16)
#   set(KIT_FRAMEWORK "<path to esp32-kit-framework>")
#   include("${KIT_FRAMEWORK}/cmake/kit_project.cmake")
#   project(my_app)
#   kit_project_finish()
#
# Pick the board with -DKIT_BOARD=<type> (a folder under boards/; box3 when not given). This file
#   - sets IDF_TARGET from boards/<type>/board.yaml;
#   - reads boards/<type>/sdkconfig.defaults first, then the project's sdkconfig.defaults and
#     sdkconfig.defaults.<type>, then any KIT_SDKCONFIG_EXTRA files (the kit tool's overlays);
#   - keeps sdkconfig in the build folder unless SDKCONFIG is given, so boards never share one;
#   - puts the board's component on the component path and records the board for kit_board;
#   - keeps one dependency lock per board (dependencies.lock.<type>).
# Kits come in through main/idf_component.yml (path: or git: dependencies), not from here.
cmake_minimum_required(VERSION 3.16)

if(NOT KIT_FRAMEWORK)
    get_filename_component(KIT_FRAMEWORK "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
endif()

if(NOT KIT_BOARD)
    set(KIT_BOARD "box3")
endif()
set(KIT_BOARD "${KIT_BOARD}" CACHE STRING "Board type: a folder under boards/" FORCE)
set(KIT_BOARD_DIR "${KIT_FRAMEWORK}/boards/${KIT_BOARD}")
if(NOT EXISTS "${KIT_BOARD_DIR}/board.yaml")
    file(GLOB _kit_boards RELATIVE "${KIT_FRAMEWORK}/boards" "${KIT_FRAMEWORK}/boards/*/board.yaml")
    string(REPLACE "/board.yaml" "" _kit_boards "${_kit_boards}")
    message(FATAL_ERROR "No board '${KIT_BOARD}' in ${KIT_FRAMEWORK}/boards (boards: ${_kit_boards})")
endif()

file(STRINGS "${KIT_BOARD_DIR}/board.yaml" _kit_target_line REGEX "^target:")
string(REGEX REPLACE "^target:[ \t]*([a-z0-9]+).*$" "\\1" KIT_BOARD_TARGET "${_kit_target_line}")
if(IDF_TARGET AND NOT IDF_TARGET STREQUAL KIT_BOARD_TARGET)
    message(FATAL_ERROR "KIT_BOARD=${KIT_BOARD} is an ${KIT_BOARD_TARGET}, but IDF_TARGET is ${IDF_TARGET}. "
                        "Use a separate build folder per board.")
endif()
set(IDF_TARGET "${KIT_BOARD_TARGET}" CACHE STRING "From boards/${KIT_BOARD}/board.yaml" FORCE)

set(_kit_defaults "${KIT_BOARD_DIR}/sdkconfig.defaults")
foreach(_kit_file "${CMAKE_SOURCE_DIR}/sdkconfig.defaults" "${CMAKE_SOURCE_DIR}/sdkconfig.defaults.${KIT_BOARD}")
    if(EXISTS "${_kit_file}")
        list(APPEND _kit_defaults "${_kit_file}")
    endif()
endforeach()
list(APPEND _kit_defaults ${KIT_SDKCONFIG_EXTRA})
set(SDKCONFIG_DEFAULTS "${_kit_defaults}")
if(NOT SDKCONFIG)
    set(SDKCONFIG "${CMAKE_BINARY_DIR}/sdkconfig")
endif()

list(APPEND EXTRA_COMPONENT_DIRS "${KIT_BOARD_DIR}")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
idf_build_set_property(KIT_BOARD "${KIT_BOARD}")
idf_build_set_property(DEPENDENCIES_LOCK "${CMAKE_SOURCE_DIR}/dependencies.lock.${KIT_BOARD}")

# Call right after project(). ESP-IDF 5.4.2's xtensa GCC 14.2.0 can crash compiling esp_lcd's RGB
# panel at -Og (docs/lessons/idf-version-pinning.md); this compiles only that component at -O1.
function(kit_project_finish)
    include("${KIT_FRAMEWORK}/cmake/esp_lcd_rgb_workaround.cmake")
endfunction()
