#include "settings/settings.hpp"

#include <algorithm>
#include <cinttypes>
#include <esp_log.h>

#include "espbase/nvs_store.hpp"

namespace flatsphere
{
    namespace
    {
        constexpr char TAG[] = "SETTINGS";
        constexpr NvsStore::Key kSystemNs = "system";

        int32_t read_i32_or(const NvsStore& store, NvsStore::Key key, int32_t fallback)
        {
            auto res = store.get_i32(key);
            if (res)
            {
                return *res;
            }
            if (res.error() != ESP_ERR_NVS_NOT_FOUND)
            {
                ESP_LOGW(TAG, "NVS read '%s' failed (%s), using default %" PRId32, static_cast<const char*>(key), esp_err_to_name(res.error()), fallback);
            }
            return fallback;
        }

        EspResult<> write_system_i32(NvsStore::Key key, int32_t value)
        {
            auto store = NvsStore::open(kSystemNs, NVS_READWRITE);
            if (!store)
            {
                return store.strip().log_error(TAG, "Failed to open system NVS");
            }
            if (EspError err = store->set_i32(key, value))
            {
                return err.log(TAG, "Failed to write NVS key");
            }
            return store->commit().log_error(TAG, "Failed to commit NVS");
        }
    } // namespace

    EspResult<> Settings::init()
    {
        if (initialized_)
        {
            return ESP_OK;
        }

        if (EspError err = NvsStore::init_flash())
        {
            return err.log(TAG, "Failed to initialize NVS flash");
        }

        load_system();
        initialized_ = true;
        return ESP_OK;
    }

    void Settings::load_system()
    {
        auto store = NvsStore::open(kSystemNs, NVS_READONLY);
        if (!store)
        {
            if (store.error() != ESP_ERR_NVS_NOT_FOUND)
            {
                ESP_LOGW(TAG, "Could not open 'system' NVS namespace (%s); using defaults", esp_err_to_name(store.error()));
            }
            return;
        }

        system_.brightness = std::clamp<int32_t>(read_i32_or(*store, "brightness", system_.brightness), 10, 100);
        system_.volume = std::clamp<int32_t>(read_i32_or(*store, "volume", system_.volume), 0, 255);
        system_.dim_time_s = std::clamp<int32_t>(read_i32_or(*store, "dim_time", system_.dim_time_s), 0, 3600);
        system_.timezone = read_i32_or(*store, "timezone", system_.timezone);
        system_.boot_sound = read_i32_or(*store, "boot_sound", system_.boot_sound ? 1 : 0) != 0;
        system_.show_bat = read_i32_or(*store, "show_bat", system_.show_bat ? 1 : 0) != 0;
        system_.show_date = read_i32_or(*store, "show_date", system_.show_date ? 1 : 0) != 0;

        ESP_LOGI(TAG,
                 "Loaded system settings: brightness=%" PRId32 " volume=%" PRId32 " dim=%" PRId32 "s tz=%" PRId32 " boot_sound=%d",
                 system_.brightness,
                 system_.volume,
                 system_.dim_time_s,
                 system_.timezone,
                 system_.boot_sound ? 1 : 0);
    }

    EspResult<> Settings::set_brightness(int32_t brightness)
    {
        brightness = std::clamp<int32_t>(brightness, 10, 100);
        system_.brightness = brightness;
        return write_system_i32("brightness", brightness);
    }

    EspResult<> Settings::set_volume(int32_t volume)
    {
        volume = std::clamp<int32_t>(volume, 0, 255);
        system_.volume = volume;
        return write_system_i32("volume", volume);
    }

    EspResult<> Settings::set_dim_time_s(int32_t dim_time_s)
    {
        dim_time_s = std::clamp<int32_t>(dim_time_s, 0, 3600);
        system_.dim_time_s = dim_time_s;
        return write_system_i32("dim_time", dim_time_s);
    }

    EspResult<> Settings::set_timezone(int32_t timezone)
    {
        system_.timezone = timezone;
        return write_system_i32("timezone", timezone);
    }

    EspResult<> Settings::set_boot_sound(bool enabled)
    {
        system_.boot_sound = enabled;
        return write_system_i32("boot_sound", enabled ? 1 : 0);
    }

    EspResult<> Settings::set_show_bat(bool enabled)
    {
        system_.show_bat = enabled;
        return write_system_i32("show_bat", enabled ? 1 : 0);
    }

    EspResult<> Settings::set_show_date(bool enabled)
    {
        system_.show_date = enabled;
        return write_system_i32("show_date", enabled ? 1 : 0);
    }

} // namespace flatsphere
