# This app in the PC renderer (kit sim). The app's own screen code runs unchanged on the UI kit;
# app_sim.cpp stands in for the board (display size and name) and lists the scenes to draw.
# REPO is the framework (tools/sim/CMakeLists.txt). Add each new screen's .cpp here too.
set(APP "${CMAKE_CURRENT_LIST_DIR}/..")
set(KITS "${REPO}/kits")
list(APPEND LAB_SIM_SOURCES
    "${APP}/main/home_screen.cpp"
    "${KITS}/kit_ui/src/kit_ui_view_kit.cpp"
    "${KITS}/kit_ui/src/kit_ui_layout.cpp"
    "${KITS}/kit_ui/src/kit_ui_view_controller.cpp"
    "${KITS}/kit_ui/src/kit_ui_transition_coordinator.cpp"
    "${KITS}/kit_ui/src/kit_ui_split_pane.cpp"
    "${KITS}/kit_ui/src/kit_ui_screen_keys.cpp"
    "${KITS}/kit_ui/src/kit_ui_depth.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/app_sim.cpp")
list(APPEND LAB_SIM_INCLUDES "${APP}/main"
    "${KITS}/kit_ui/include"
    "${KITS}/kit_board/include")
