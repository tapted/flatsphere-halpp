set(HALPP_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../deps/halpp/src")

set(HALPP_SRCS
    "${HALPP_DIR}/halpp/audio/audio_mixer_sink.cpp"
    "${HALPP_DIR}/halpp/audio/es8311.cpp"
    "${HALPP_DIR}/halpp/audio/i2s_master.cpp"
    "${HALPP_DIR}/halpp/audio/mixer.cpp"
    "${HALPP_DIR}/halpp/audio/speaker.cpp"
    "${HALPP_DIR}/halpp/audio/tts.cpp"
    "${HALPP_DIR}/halpp/battery/battery.cpp"
    "${HALPP_DIR}/halpp/display/backlight.cpp"
    "${HALPP_DIR}/halpp/display/display.cpp"
    "${HALPP_DIR}/halpp/display/dpp_overlay.cpp"
    "${HALPP_DIR}/halpp/display/generic_display.cpp"
    "${HALPP_DIR}/halpp/display/i2c_init.cpp"
    "${HALPP_DIR}/halpp/display/touch.cpp"
    "${HALPP_DIR}/halpp/display/vendors/st77916.cpp"
    "${HALPP_DIR}/halpp/exio/exio.cpp"
    "${HALPP_DIR}/halpp/gpio/debounced_input.cpp"
    "${HALPP_DIR}/halpp/i2c/i2c_device.cpp"
    "${HALPP_DIR}/halpp/i2c/i2c_master.cpp"
    "${HALPP_DIR}/halpp/ledc/channel.cpp"
    "${HALPP_DIR}/halpp/ledc/timer.cpp"
    "${HALPP_DIR}/halpp/network/default_network.cpp"
    "${HALPP_DIR}/halpp/network/net_stack.cpp"
    "${HALPP_DIR}/halpp/network/ntp_client.cpp"
    "${HALPP_DIR}/halpp/network/wifi.cpp"
    "${HALPP_DIR}/halpp/rtc/pcf85063.cpp"
    "${HALPP_DIR}/halpp/system/power_management.cpp"
    "${HALPP_DIR}/halpp/system/power_state_observer.cpp"
)

file(GLOB_RECURSE HAL_SRCS
    hal/*.cpp
)

file(GLOB_RECURSE NETWORK_SRCS
    network/*.cpp
)

file(GLOB_RECURSE SETTINGS_SRCS
    settings/*.cpp
)

file(GLOB_RECURSE UI_SRCS
    ui/*.c
)

idf_component_register(SRCS "main.cpp" "settings_ui.cpp" ${HALPP_SRCS} ${HAL_SRCS} ${NETWORK_SRCS} ${SETTINGS_SRCS} ${UI_SRCS}
    INCLUDE_DIRS "." "ui" "hal" "settings" "${HALPP_DIR}"
    REQUIRES
        espbase
        gmf_audio
        esp_audio_render
        spi_flash
        fatfs
        esp_lcd
        esp_lcd_st77916
        esp_io_expander_tca9554
        esp_lcd_touch_cst816s
        esp_driver_ledc
        esp_driver_i2s
        esp_driver_i2c
        esp_driver_gpio
        driver
        nvs_flash
        esp_timer
        esp_adc
        esp_netif
        esp_wifi
        wpa_supplicant
        usb
        usb_host_msc
        sanotts
    EMBED_FILES
        assets/coin16.wav
        assets/error.wav
        assets/usb_connected.wav
        assets/usb_disconnected.wav
        assets/watchface360.rgb565
        assets/arm_hour.rgb565a8
        assets/arm_minute.rgb565a8
        assets/arm_second.rgb565a8
    LDFRAGMENTS
        "linker.lf"
        "${HALPP_DIR}/halpp/audio/sanotts.lf"
)            

if(CONFIG_FLATSPHERE_FLASH_FACTORY_NVS)
    nvs_create_partition_image(nvs ../nvs.csv FLASH_IN_PROJECT)
else()
    nvs_create_partition_image(nvs ../nvs.csv)
endif()