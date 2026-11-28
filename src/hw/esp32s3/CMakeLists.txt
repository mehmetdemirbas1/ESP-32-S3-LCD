# hw_esp32s3: drivers for the ESP32-S3 peripherals, on ESP-IDF.
# Built only inside the ESP-IDF build (from the board component
# src/port/esp32s3_n16r8), which provides the idf:: targets below.
#
#   esp_rgb_panel   LCD_CAM RGB interface + the software layer compositor
#   esp_twai_can    TWAI (CAN) controller, listen-only unless enabled
#   esp_console     stdout of ESP-IDF (UART0 / USB Serial-JTAG)
add_library(hw_esp32s3 STATIC
    esp_rgb_panel.c
    esp_twai_can.c
    esp_console.c
)
target_include_directories(hw_esp32s3 PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(hw_esp32s3
    PUBLIC  port_api
    PRIVATE hw_common project_warnings
            idf::esp_lcd idf::esp_driver_twai idf::esp_driver_gpio idf::esp_timer
            idf::freertos idf::log idf::esp_common idf::esp_hw_support
)
