# Only the Tab5 (esp32p4) build needs this shim. Other targets get an empty component
# so the IDF usb host is never compiled twice.
if(NOT IDF_TARGET STREQUAL "esp32p4")
    idf_component_register()
    return()
endif()

# Wrap ESP-IDF 5.4.x in-tree usb host sources. Registry espressif/usb ^1 resolves to 1.4.x
# which expects USB DWC HAL helpers not present in IDF 5.4.2 — see README toolchain note.
if(NOT DEFINED ENV{IDF_PATH})
    message(FATAL_ERROR "IDF_PATH must be set")
endif()

file(TO_CMAKE_PATH "$ENV{IDF_PATH}/components/usb" _usb)
if(NOT IS_DIRECTORY "${_usb}")
    message(FATAL_ERROR "Missing IDF usb host at ${_usb}")
endif()
file(TO_CMAKE_PATH "${_usb}/hcd_dwc.c" _hcd)
file(TO_CMAKE_PATH "${_usb}/enum.c" _enum)
file(TO_CMAKE_PATH "${_usb}/hub.c" _hub)
file(TO_CMAKE_PATH "${_usb}/usb_helpers.c" _helpers)
file(TO_CMAKE_PATH "${_usb}/usb_host.c" _host)
file(TO_CMAKE_PATH "${_usb}/usb_private.c" _private)
file(TO_CMAKE_PATH "${_usb}/usbh.c" _usbh)
file(TO_CMAKE_PATH "${_usb}/usb_phy.c" _phy)
file(TO_CMAKE_PATH "${_usb}/include" _inc)
file(TO_CMAKE_PATH "${_usb}/private_include" _pinc)

idf_component_register(
    SRCS
        "${_hcd}"
        "${_enum}"
        "${_hub}"
        "${_helpers}"
        "${_host}"
        "${_private}"
        "${_usbh}"
        "${_phy}"
    INCLUDE_DIRS "${_inc}"
    PRIV_INCLUDE_DIRS "${_pinc}"
    PRIV_REQUIRES esp_driver_gpio esp_mm esp_psram
)
