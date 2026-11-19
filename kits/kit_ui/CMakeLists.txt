# kit_ui: LVGL widget helpers, themed controls, animation presets, view controllers. See ../../README.md.
idf_component_register(
    SRCS "src/kit_ui_view_kit.cpp" "src/kit_ui_layout.cpp" "src/kit_ui_view_controller.cpp"
         "src/kit_ui_transition_coordinator.cpp" "src/kit_ui_split_pane.cpp" "src/kit_ui_screen_keys.cpp"
         "src/kit_ui_depth.cpp"
    INCLUDE_DIRS "include"
    REQUIRES esp_lvgl_port
    PRIV_REQUIRES esp_timer heap)
