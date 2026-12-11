/**
 * @file hal_185c.h
 * @brief HAL facade for Waveshare KNOB 1.85C board backed by halpp
 * @author d4rkmen
 * @license Apache License 2.0
 */
#pragma once

#include "espbase/esp_result.hpp"
#include "hal/audio_system.hpp"
#include "halpp/battery/battery.hpp"
#include "halpp/config.hpp"
#include "halpp/display/display.hpp"
#include "halpp/gpio/debounced_input.hpp"
#include "halpp/rtc/pcf85063.hpp"
#include "halpp/system/power_management.hpp"

class Hal185C
{
public:
    constexpr Hal185C() = default;

    void init() const;

    halpp::Battery& battery() const { return halpp::Battery::default_instance(); }
    halpp::Display& display() const { return halpp::Display::instance(); }
    halpp::Pcf85063A& rtc() const { return halpp::Pcf85063A::default_instance(); }
    halpp::audio::Mixer& speaker() const { return audio_system.mixer(); }

    void playButtonSound() const { audio_system.mixer().play_tone(1023.0f, 50, 0.25f); }
};
