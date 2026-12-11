#pragma once

#include <cstdint>

#include "espbase/esp_result.hpp"

namespace flatsphere
{

    struct SystemSettings
    {
        int32_t brightness = 40; // 10..100
        int32_t volume = 127;    // 0..255 (mapped to ES8311 0..100%)
        int32_t dim_time_s = 30; // 0..3600 seconds
        uint8_t timezone = 12;   // Timezone table index
        bool boot_sound = true;
        bool show_bat = true;
        bool show_date = true;
    };

    class Settings
    {
    public:
        constexpr Settings() = default;

        EspResult<> init();

        const SystemSettings& system() const { return system_; }

        EspResult<> set_brightness(int32_t brightness);
        EspResult<> set_volume(int32_t volume);
        EspResult<> set_dim_time_s(int32_t dim_time_s);
        EspResult<> set_timezone(uint8_t timezone);
        EspResult<> set_boot_sound(bool enabled);
        EspResult<> set_show_bat(bool enabled);
        EspResult<> set_show_date(bool enabled);

    private:
        void load_system();

        SystemSettings system_{};
        bool initialized_ = false;
    };

} // namespace flatsphere
