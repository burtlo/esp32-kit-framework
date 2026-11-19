# kit_lab_net: Wi-Fi join and HTTP to a lab server. See ../../README.md.
# Separate from kit_lab so labs without a server do not link the radio stack (on the Tab5,
# esp_hosted starts the C6 link at boot once it is linked).
set(LAB_NET_REQUIRES esp_wifi esp_netif esp_event nvs_flash esp_http_client kit_board kit_probe)
if(IDF_TARGET STREQUAL "esp32p4")
    list(APPEND LAB_NET_REQUIRES esp_wifi_remote esp_hosted)
endif()
idf_component_register(
    SRCS "src/kit_lab_net.cpp"
    INCLUDE_DIRS "include"
    REQUIRES ${LAB_NET_REQUIRES}
    PRIV_REQUIRES esp_timer)
