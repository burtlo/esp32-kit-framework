cmake_minimum_required(VERSION 3.16)
# The framework is at KIT_FRAMEWORK_PATH (relative to this folder); KIT_FRAMEWORK in the environment
# overrides it. Kits come from main/idf_component.yml; the board from -DKIT_BOARD=<type>.
if(DEFINED ENV{KIT_FRAMEWORK})
    set(KIT_FRAMEWORK "$ENV{KIT_FRAMEWORK}")
else()
    get_filename_component(KIT_FRAMEWORK "KIT_FRAMEWORK_PATH" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_LIST_DIR}")
endif()
if(NOT EXISTS "${KIT_FRAMEWORK}/cmake/kit_project.cmake")
    message(FATAL_ERROR "No esp32-kit-framework at ${KIT_FRAMEWORK}; set KIT_FRAMEWORK")
endif()
# Only what main requires is built.
set(COMPONENTS main)
include("${KIT_FRAMEWORK}/cmake/kit_project.cmake")
project(APP_NAME)
kit_project_finish()
