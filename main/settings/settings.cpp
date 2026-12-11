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

        template <typename WriteFn>
        EspResult<> write_system(WriteFn&& write_fn)
        {
            auto store = NvsStore::open(kSystemNs, NVS_READWRITE);
            if (!store)
            {
                return store.strip().log_error(TAG, "Failed to open system NVS");
            }
            if (EspError err = write_fn(*store))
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

        system_.brightness = std::clamp<int32_t>(store->get_i32("brightness").log_warn(TAG, "read brightness", ESP_ERR_NVS_NOT_FOUND).value_or(system_.brightness), 10, 100);
        system_.volume = std::clamp<int32_t>(store->get_i32("volume").log_warn(TAG, "read volume", ESP_ERR_NVS_NOT_FOUND).value_or(system_.volume), 0, 255);
        system_.dim_time_s = std::clamp<int32_t>(store->get_i32("dim_time").log_warn(TAG, "read dim_time", ESP_ERR_NVS_NOT_FOUND).value_or(system_.dim_time_s), 0, 3600);
        system_.timezone = store->get_u8("timezone").log_warn(TAG, "read timezone", ESP_ERR_NVS_NOT_FOUND).value_or(system_.timezone);
        system_.boot_sound = store->get_bool("boot_sound").log_warn(TAG, "read boot_sound", ESP_ERR_NVS_NOT_FOUND).value_or(system_.boot_sound);
        system_.show_bat = store->get_bool("show_bat").log_warn(TAG, "read show_bat", ESP_ERR_NVS_NOT_FOUND).value_or(system_.show_bat);
        system_.show_date = store->get_bool("show_date").log_warn(TAG, "read show_date", ESP_ERR_NVS_NOT_FOUND).value_or(system_.show_date);

        ESP_LOGI(TAG,
                 "Loaded system settings: brightness=%" PRId32 " volume=%" PRId32 " dim=%" PRId32 "s tz=%u boot_sound=%d",
                 system_.brightness,
                 system_.volume,
                 system_.dim_time_s,
                 static_cast<unsigned>(system_.timezone),
                 system_.boot_sound ? 1 : 0);
    }

    EspResult<> Settings::set_brightness(int32_t brightness)
    {
        brightness = std::clamp<int32_t>(brightness, 10, 100);
        system_.brightness = brightness;
        return write_system([brightness](NvsStore& store) { return store.set_i32("brightness", brightness); });
    }

    EspResult<> Settings::set_volume(int32_t volume)
    {
        volume = std::clamp<int32_t>(volume, 0, 255);
        system_.volume = volume;
        return write_system([volume](NvsStore& store) { return store.set_i32("volume", volume); });
    }

    EspResult<> Settings::set_dim_time_s(int32_t dim_time_s)
    {
        dim_time_s = std::clamp<int32_t>(dim_time_s, 0, 3600);
        system_.dim_time_s = dim_time_s;
        return write_system([dim_time_s](NvsStore& store) { return store.set_i32("dim_time", dim_time_s); });
    }

    EspResult<> Settings::set_timezone(uint8_t timezone)
    {
        system_.timezone = timezone;
        return write_system([timezone](NvsStore& store) { return store.set_u8("timezone", timezone); });
    }

    EspResult<> Settings::set_boot_sound(bool enabled)
    {
        system_.boot_sound = enabled;
        return write_system([enabled](NvsStore& store) { return store.set_bool("boot_sound", enabled); });
    }

    EspResult<> Settings::set_show_bat(bool enabled)
    {
        system_.show_bat = enabled;
        return write_system([enabled](NvsStore& store) { return store.set_bool("show_bat", enabled); });
    }

    EspResult<> Settings::set_show_date(bool enabled)
    {
        system_.show_date = enabled;
        return write_system([enabled](NvsStore& store) { return store.set_bool("show_date", enabled); });
    }

} // namespace flatsphere
