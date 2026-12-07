# LAB-02 in the PC renderer (tools/sim, kit lab sim lab02): the link screen in each state.
# The lab's own screen code runs unchanged on the UI kit; lab02_sim.cpp stands in for
# the board and lab kits (display size, touch minimum) and lists the scenes to draw.
set(LAB00 "${CMAKE_CURRENT_LIST_DIR}/..")
set(KITS "${REPO}/kits")
list(APPEND LAB_SIM_SOURCES
    "${LAB00}/main/link_screen.cpp"
    "${KITS}/kit_ui/src/kit_ui_view_kit.cpp"
    "${KITS}/kit_ui/src/kit_ui_layout.cpp"
    "${KITS}/kit_ui/src/kit_ui_view_controller.cpp"
    "${KITS}/kit_ui/src/kit_ui_transition_coordinator.cpp"
    "${KITS}/kit_ui/src/kit_ui_split_pane.cpp"
    "${KITS}/kit_ui/src/kit_ui_screen_keys.cpp"
    "${KITS}/kit_ui/src/kit_ui_depth.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/lab02_sim.cpp")
list(APPEND LAB_SIM_INCLUDES "${LAB00}/main"
    "${KITS}/kit_ui/include"
    "${KITS}/kit_board/include"
    "${KITS}/kit_lab/include")
