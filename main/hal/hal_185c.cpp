/**
 * @file hal_185c.cpp
 * @brief HAL implementation for Waveshare KNOB 1.85C board backed by halpp
 * @author d4rkmen
 * @license Apache License 2.0
 */
#include "hal/hal_185c.h"

#include "halpp/display/touch.hpp"
#include "halpp/exio/exio.hpp"

static const char* TAG = "HAL";

void Hal185C::init() const
{
    // Trigger EXIO LCD+Touch hardware reset early to overlap the 120ms settle time with boot work.
    display().trigger_hardware_reset().log_error(TAG, "Display::trigger_hardware_reset()");

    // Keep SD_D3 (EXIO_3) high for 1-wire SDIO compatibility.
    halpp::Exio::default_instance()
        .write_pins(halpp::config::Exio::PIN_MASK_SD_D3, halpp::config::Exio::PIN_MASK_SD_D3)
        .log_error(TAG, "Failed to pull SD_D3 high");

    halpp::Pcf85063A::init_default().log_error(TAG, "Pcf85063A::init_default()");
    halpp::Battery::init_default().log_error(TAG, "Battery::init_default()");

    halpp::Display::init_default().log_error(TAG, "Display::init_default()");
    display().init_lvgl().log_error(TAG, "Display::init_lvgl()");
    halpp::display::Touch::init_default([]()
                                        { halpp::wake_up_screen(); })
        .log_error(TAG, "Touch::init_default()");
}
