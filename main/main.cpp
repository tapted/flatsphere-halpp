/**
 * @file main.cpp
 * @brief Main entry point for the project
 * @author d4rkmen
 * @license Apache License 2.0
 */

#include <cstdint>
#include <cstdlib>
#include <format>
#include <optional>
#include <string>
#include "espbase/esp_result.hpp"
#include "espbase/main_loop.hpp"
#include "espbase/main_loop_task.hpp"
#include "hal/audio_system.hpp"
#include "halpp/battery/battery.hpp"
#include "halpp/config.hpp"
#include "halpp/display/display.hpp"
#include "halpp/display/touch.hpp"
#include "halpp/exio/exio.hpp"
#include "halpp/gpio/debounced_input.hpp"
#include "halpp/rtc/pcf85063.hpp"
#include "halpp/system/power_management.hpp"
#include "settings/settings.hpp"
#include "sdkconfig.h"
#include "flatsphere_sanotts.h"
#include <lvgl.h>
#include "ui/ui.h"
#include "esp_random.h"
#include "esp_log.h"
#include "sys/time.h"
#include "time.h"
#include "timezone.h"

static const char* TAG = "MAIN";
static bool speech_available = false;

static void speak(const char* text)
{
    if (!speech_available)
        return;
    if (!flatsphere_sanotts_say(text))
        ESP_LOGW(TAG, "Speech unavailable, too long, or queue full; announcement skipped");
}

#define CLOCK_UPDATE_INTERVAL (1000)
#define BATTERY_UPDATE_INTERVAL (5 * 1000)
#define TIME_ADJUSTMENT_INTERVAL (60 * 1000)
static const char* week_day_names[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
#define GREETING_NUM 8
#if CONFIG_FLATSPHERE_TTS_LANG_UK
const char* greetings[GREETING_NUM] = {
    "Привіт! Гарний час почати свій день",
    "Вітаємо у годиннику флет сфера",
    "Час на вашому боці",
    "Не квап коней",
    "Ця мить безцінна",
    "Час — єдине, що справді цінне",
    "Не дайте часу вислизнути",
    "Гарно проведіть час",
};
#else
const char* greetings[GREETING_NUM] = {
    "Hi! It is a good time to start your day",
    "Welcome to flat sphere clock",
    "Time is on your side",
    "Don't push the horses",
    "This moment is precious",
    "Time is the only thing that is truly valuable",
    "Don't let time slip away",
    "Have a great time",
};
#endif

#if CONFIG_FLATSPHERE_TTS_LANG_UK
static const char* ua_number_fem(int n);
static const char* ua_minutes_form(int n);
static const char* ua_hour_ordinal(int h);
static const char* ua_percent(int n);
#endif

static flatsphere::Settings settings;
static halpp::gpio::DebouncedInput home_button{halpp::config::System::PIN_BOOT};
static int tts_stream_id = -1;

static MainLoopTask<void> clock_task;
static MainLoopTask<void> battery_task;
static MainLoopTask<void> rtc_sync_task;

static std::optional<halpp::ScopedPowerDisable> settings_power_lock;
static std::string last_week_day;
// Timezone management
static uint8_t current_timezone_index = TIMEZONE_DEFAULT_INDEX;

static void play_button_sound(void)
{
    audio_system.mixer().play_tone(1023.0f, 50, 0.25f);
}

static void apply_sleep_state_on_main_loop(void* arg)
{
    const bool sleeping = arg != nullptr;
    auto& display = halpp::Display::instance();
    display.set_idle_mode(sleeping).log_error(TAG, sleeping ? "idle on" : "idle off");
    display.invert(!sleeping).log_error(TAG, sleeping ? "invert off" : "invert on");
    halpp::Display::Guard lock;
    if (sleeping)
    {
        lv_obj_add_flag(ui_BatteryBar, LV_OBJ_FLAG_HIDDEN);
    }
    else
    {
        lv_obj_clear_flag(ui_BatteryBar, LV_OBJ_FLAG_HIDDEN);
    }
}

static void on_power_sleep_changed(bool sleeping)
{
    main_loop.push_func(apply_sleep_state_on_main_loop, sleeping ? reinterpret_cast<void*>(1) : nullptr);
}

static void on_screen_touched(void)
{
    halpp::wake_up_screen();
}

void show_controls(void)
{
    lv_obj_clear_flag(ui_ImageArmSecond, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(ui_ImageArmMinute, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(ui_ImageArmHour, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(ui_LabelDay, LV_OBJ_FLAG_HIDDEN);
}

void hide_controls(void)
{
    lv_obj_add_flag(ui_ImageArmSecond, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(ui_ImageArmMinute, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(ui_ImageArmHour, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(ui_LabelDay, LV_OBJ_FLAG_HIDDEN);
}

static void read_battery_level(void)
{
    static uint8_t last_level = 0;
    auto level_res = halpp::Battery::default_instance().read_level();
    if (!level_res)
    {
        EspError(level_res).log(TAG, "Failed to read battery level");
        return;
    }
    uint8_t level = *level_res;
    lv_color_t color;
    // set color according to level
    if (level > 80)
    {
        color = lv_color_hex(0x01FF2A);
    }
    else if (level > 60)
    {
        color = lv_color_hex(0xFFF200);
    }
    else if (level > 30)
    {
        color = lv_color_hex(0xFF8800);
    }
    else
    {
        color = lv_color_hex(0xFF2600);
    }
    {
        halpp::Display::Guard lock;
        lv_obj_set_style_bg_color(ui_BatteryBar, color, LV_PART_INDICATOR);
        lv_bar_set_value(ui_BatteryBar, level, LV_ANIM_OFF);
    }
    if (std::abs(static_cast<int>(level) - static_cast<int>(last_level)) > 1)
    {
        last_level = level;
#if CONFIG_FLATSPHERE_TTS_LANG_UK
        std::string level_str = std::format("рівень заряду батареї {} {}", level, ua_percent(level));
#else
        std::string level_str = std::format("battery level is {}%", level);
#endif
        ESP_LOGI(TAG, "Saying battery level: %s", level_str.c_str());
        speak(level_str.c_str());
    }
}

static void read_rtc_time(void (*callback)(void))
{
    struct tm timeinfo{};
    if (EspError err = halpp::Pcf85063A::default_instance().read_datetime(&timeinfo))
    {
        err.log(TAG, "Failed to read RTC datetime");
        return;
    }
    struct timeval timeval = {
        .tv_sec = mktime(&timeinfo),
        .tv_usec = 0};
    settimeofday(&timeval, NULL);
    if (callback != NULL)
    {
        callback();
    }

    ESP_LOGI(TAG, "read_rtc_time: %04d-%02d-%02d %02d:%02d:%02d", timeinfo.tm_year + 1900, timeinfo.tm_mon + 1, timeinfo.tm_mday, timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
}

extern "C" void ui_load_datetime_from_rtc(struct tm* timeinfo)
{
    if (EspError err = halpp::Pcf85063A::default_instance().read_datetime(timeinfo))
    {
        err.log(TAG, "Failed to read datetime");
        return;
    }
    ESP_LOGI(TAG, "read_rtc_datetime: %04d-%02d-%02d %02d:%02d:%02d", timeinfo->tm_year + 1900, timeinfo->tm_mon + 1, timeinfo->tm_mday, timeinfo->tm_hour, timeinfo->tm_min, timeinfo->tm_sec);
}

// C-linkage helper function for UI event handlers
extern "C" void ui_save_time_to_rtc(int hour, int minute)
{
    struct tm timeinfo{};
    timeinfo.tm_sec = 0;
    timeinfo.tm_min = minute;
    timeinfo.tm_hour = hour;

    ESP_LOGI(TAG, "Saving time to RTC: %02d:%02d:00", hour, minute);
    if (EspError err = halpp::Pcf85063A::default_instance().set_time(&timeinfo))
    {
        err.log(TAG, "Failed to set time");
        return;
    }
    play_button_sound();
    // set system time from RTC
    read_rtc_time(NULL);
}

extern "C" void ui_save_date_to_rtc(int day, int month, int year)
{
    struct tm timeinfo{};
    timeinfo.tm_mday = day;
    timeinfo.tm_mon = month - 1;
    timeinfo.tm_year = year - 1900;

    if (EspError err = halpp::Pcf85063A::default_instance().set_date(&timeinfo))
    {
        err.log(TAG, "Failed to set date");
        return;
    }
    play_button_sound();
    ESP_LOGI(TAG, "Saving date to RTC: %04d-%02d-%02d", year, month, day);
    // set system time from RTC
    read_rtc_time(NULL);
}

extern "C" void ui_reset_last_touch(void)
{
    on_screen_touched();
}

/**
 * @brief Set timezone by index
 * @param index Timezone index (0 to TIMEZONE_COUNT-1)
 * @return ESP_OK on success
 */
static EspResult<> set_timezone(uint8_t index)
{
    if (index >= timezone_get_count())
    {
        ESP_LOGE(TAG, "Invalid timezone index: %d", index);
        return ESP_ERR_INVALID_ARG;
    }

    const timezone_info_t* tz = timezone_get_info(index);
    if (!tz)
    {
        return ESP_ERR_INVALID_ARG;
    }

    // Set TZ environment variable
    setenv("TZ", tz->posix_tz, 1);
    tzset(); // Apply timezone change

    current_timezone_index = index;

    ESP_LOGI(TAG, "Timezone set to: %s (%s) - %s", tz->name, tz->city, tz->posix_tz);
    ESP_LOGI(TAG, "UTC offset: %+d hours, DST: %s", tz->utc_offset_hours, tz->has_dst ? "Yes" : "No");

    return ESP_OK;
}

/**
 * @brief Get current timezone index
 */
extern "C" uint8_t ui_get_current_timezone_index(void)
{
    return current_timezone_index;
}

/**
 * @brief Get timezone count
 */
extern "C" uint8_t ui_get_timezone_count(void)
{
    return timezone_get_count();
}

/**
 * @brief Get timezone name by index
 */
extern "C" const char* ui_get_timezone_name(uint8_t index)
{
    const timezone_info_t* tz = timezone_get_info(index);
    return tz ? tz->name : "Unknown";
}

/**
 * @brief Get timezone city by index
 */
extern "C" const char* ui_get_timezone_city(uint8_t index)
{
    const timezone_info_t* tz = timezone_get_info(index);
    return tz ? tz->city : "";
}

/**
 * @brief Get timezone info string (formatted)
 * @param index Timezone index
 * @param buffer Buffer to store formatted string
 * @param buffer_size Size of buffer
 * @return Number of characters written
 */
extern "C" int ui_get_timezone_info(uint8_t index, char* buffer, size_t buffer_size)
{
    const timezone_info_t* tz = timezone_get_info(index);
    if (!tz || !buffer || buffer_size == 0)
    {
        return 0;
    }

    return snprintf(buffer, buffer_size, "%s\n%s\nUTC%+d%s", tz->name, tz->city, tz->utc_offset_hours, tz->has_dst ? " (DST)" : "");
}

/**
 * @brief Check if current time is in DST
 */
extern "C" bool ui_is_dst_active(void)
{
    time_t now;
    time(&now);
    struct tm timeinfo;
    localtime_r(&now, &timeinfo);
    return timeinfo.tm_isdst > 0;
}

/**
 * @brief Set timezone from UI
 */
extern "C" void ui_set_timezone(uint8_t index)
{
    if (set_timezone(index))
    {
        settings.set_timezone(index).log_error(TAG, "save timezone");
        play_button_sound();
        // Update display with new timezone
        read_rtc_time(NULL);
    }
}

extern "C" void ui_open_settings(void)
{
    ui_reset_last_touch();
    struct tm timeinfo;
    ui_load_datetime_from_rtc(&timeinfo);
    // ui years started from 2025
    if (timeinfo.tm_year < (2025 - 1900))
        timeinfo.tm_year = 2025 - 1900;
    lv_roller_set_selected(ui_RollerDay, timeinfo.tm_mday - 1, LV_ANIM_OFF);
    lv_roller_set_selected(ui_RollerMonth, timeinfo.tm_mon, LV_ANIM_OFF);
    lv_roller_set_selected(ui_RollerYear, timeinfo.tm_year + 1900 - 2025, LV_ANIM_OFF);

    _ui_screen_change(&ui_SetDate, LV_SCR_LOAD_ANIM_MOVE_BOTTOM, 250, 0, &ui_SetDate_screen_init);
}

static int on_sano_samples(const int16_t* samples, size_t size, void*)
{
    if (tts_stream_id < 0 || !samples || size == 0)
    {
        return 1;
    }
    return audio_system.mixer().write_chunk(tts_stream_id, samples, size) == size ? 0 : 1;
}

#if CONFIG_FLATSPHERE_TTS_LANG_UK
// Ukrainian numeral agreement helpers (feminine nominative for the clock).
static const char* ua_number_fem(int n)
{
    static const char* ones[] = {"", "одна", "дві", "три", "чотири", "п'ять", "шість", "сім", "вісім", "дев'ять"};
    static const char* teens[] = {"десять", "одинадцять", "дванадцять", "тринадцять", "чотирнадцять", "п'ятнадцять", "шістнадцять", "сімнадцять", "вісімнадцять", "дев'ятнадцять"};
    static const char* tens[] = {"", "", "двадцять", "тридцять", "сорок", "п'ятдесят"};
    static char buf[2][32];
    static int flip = 0;
    char* out = buf[flip ^= 1];
    if (n < 10)
        snprintf(out, 32, "%s", ones[n]);
    else if (n < 20)
        snprintf(out, 32, "%s", teens[n - 10]);
    else if (n % 10 == 0)
        snprintf(out, 32, "%s", tens[n / 10]);
    else
        snprintf(out, 32, "%s %s", tens[n / 10], ones[n % 10]);
    return out;
}
static const char* ua_minutes_form(int n)
{
    int m = n % 100;
    if (m >= 11 && m <= 14)
        return "хвилин";
    int r = n % 10;
    if (r == 1)
        return "хвилина";
    if (r >= 2 && r <= 4)
        return "хвилини";
    return "хвилин";
}
// Clock hours are ordinal feminine: "дев'ята година", not "дев'ять годин".
static const char* ua_hour_ordinal(int h)
{
    static const char* names[] = {"перша", "друга", "третя", "четверта", "п'ята", "шоста", "сьома", "восьма", "дев'ята", "десята", "одинадцята", "дванадцята"};
    return (h >= 1 && h <= 12) ? names[h - 1] : "";
}
static const char* ua_percent(int n)
{
    int m = n % 100;
    if (m >= 11 && m <= 14)
        return "відсотків";
    int r = n % 10;
    if (r == 1)
        return "відсоток";
    if (r >= 2 && r <= 4)
        return "відсотки";
    return "відсотків";
}
#endif

static void say_time(struct tm* timeinfo)
{
    int hour = timeinfo->tm_hour;
    int hour_12 = hour % 12;
    int minute = timeinfo->tm_min;

    std::string time_str;

#if CONFIG_FLATSPHERE_TTS_LANG_UK
    if (hour == 0 && minute == 0)
    {
        time_str = "зараз північ";
    }
    else if (hour == 12 && minute == 0)
    {
        time_str = "зараз полудень";
    }
    else
    {
        int h = hour_12 == 0 ? 12 : hour_12;
        time_str = std::format("зараз {} година", ua_hour_ordinal(h));
        if (minute > 0)
            time_str += std::format(" {} {}", ua_number_fem(minute), ua_minutes_form(minute));
    }
#else
    if (hour == 0 && minute == 0)
    {
        time_str = "It is midnight";
    }
    else if (hour == 12 && minute == 0)
    {
        time_str = "It is noon";
    }
    else if (minute == 0)
    {
        time_str = std::format("It is {} o'clock", hour_12);
    }
    else
    {
        std::string hour_str = hour == 0 ? "midnight" : std::format("{}", hour == 12 ? hour : hour_12);
        int next_hour = (hour + 1) % 24;
        int next_hour_12 = next_hour % 12;
        std::string next_hour_str = next_hour == 0 ? "midnight" : std::format("{}", next_hour == 12 ? next_hour : next_hour_12);
        if (minute == 15)
        {
            time_str = std::format("It is quarter past {}", hour_str);
        }
        else if (minute == 30)
        {
            time_str = std::format("It is half past {}", hour_str);
        }
        else if (minute <= 20)
        {
            time_str = std::format("It is {} {} past {}", minute, minute == 1 ? "minute" : "minutes", hour_str);
        }
        else if (minute == 45)
        {
            time_str = std::format("It is quarter to {}", next_hour_str);
        }
        else if (minute > 45)
        {
            time_str = std::format("It is {} {} to {}", 60 - minute, 60 - minute == 1 ? "minute" : "minutes", next_hour_str);
        }
        // fallback to 24 hour format
        else
        {
            time_str = std::format("It is {}  {}", hour, minute);
        }
    }
#endif

    ESP_LOGI(TAG, "Saying time: %s", time_str.c_str());
    speak(time_str.c_str());
}

static void on_home_button_pressed(void*)
{
    on_screen_touched();
    play_button_sound();
    halpp::Display::Guard lock;
    if (lv_scr_act() == ui_WatchFace)
    {
        ui_open_settings();
    }
    else
    {
        _ui_screen_change(&ui_WatchFace, LV_SCR_LOAD_ANIM_MOVE_TOP, 250, 0, &ui_WatchFace_screen_init);
    }
}

static void on_home_button_changed(bool level, void*)
{
    // Active-low BOOT button: falling edge (level == false) means pressed.
    if (!level)
    {
        main_loop.push_func(on_home_button_pressed);
    }
}

static std::optional<uint32_t> clock_task_step(MainLoopTask<void>&)
{
    time_t now_time;
    time(&now_time);
    struct tm cur;
    localtime_r(&now_time, &cur);

    bool on_watch_face = false;
    {
        halpp::Display::Guard lock;

            int16_t angle = (cur.tm_sec) * 3600 / 60;
            lv_img_set_angle(ui_ImageArmSecond, angle);
            angle = (angle + (cur.tm_min * 3600)) / 60;
            lv_img_set_angle(ui_ImageArmMinute, angle);
            angle = (angle + (cur.tm_hour * 3600)) / 12;
            lv_img_set_angle(ui_ImageArmHour, angle);

            // update week/month day
            std::string week_day = std::format("{} {:02d}", week_day_names[cur.tm_wday], cur.tm_mday);
            if (week_day != last_week_day)
            {
                lv_label_set_text(ui_LabelDay, week_day.c_str());
                last_week_day = week_day;
                // set color of ui_LabelDay to red
                lv_obj_set_style_text_color(ui_LabelDay, lv_color_hex((cur.tm_wday == 0 || cur.tm_wday == 6) ? 0xFF0000 : 0x000000), LV_PART_MAIN);
            }
            on_watch_face = (lv_scr_act() == ui_WatchFace);
        }

            if (on_watch_face && (cur.tm_sec == 0))
            {
                say_time(&cur);
            }

        // Prevent dimming while settings screens are open
            if (!on_watch_face)
            {
                if (!settings_power_lock)
                {
                    settings_power_lock.emplace(halpp::PowerLock::PreventScreenFade);
                }
            }
            else
            {
                settings_power_lock.reset();
            }

        return CLOCK_UPDATE_INTERVAL;
    }

    static std::optional<uint32_t> battery_task_step(MainLoopTask<void>&)
    {
        read_battery_level();
        return BATTERY_UPDATE_INTERVAL;
    }

    static std::optional<uint32_t> rtc_sync_task_step(MainLoopTask<void>&)
    {
        read_rtc_time(NULL);
        return TIME_ADJUSTMENT_INTERVAL;
    }

    static EspResult<> setup()
    {
        if (EspError err = settings.init())
        {
            return err.log(TAG, "Failed to initialize settings");
        }

        // Trigger EXIO LCD+Touch hardware reset early to overlap the 120ms settle time with boot work.
        if (EspError err = halpp::Display::instance().trigger_hardware_reset())
        {
            return err.log(TAG, "Failed to trigger display hardware reset");
        }

        // Keep SD_D3 (EXIO_3) high for 1-wire SDIO compatibility.
        halpp::Exio::default_instance()
            .write_pins(halpp::config::Exio::PIN_MASK_SD_D3, halpp::config::Exio::PIN_MASK_SD_D3)
            .log_error(TAG, "Failed to pull SD_D3 high");

        if (EspError err = halpp::Pcf85063A::init_default())
        {
            return err.log(TAG, "Failed to initialize RTC");
        }
        if (EspError err = halpp::Battery::init_default())
        {
            return err.log(TAG, "Failed to initialize battery ADC");
        }

        // Initialize timezone
        set_timezone(static_cast<uint8_t>(settings.system().timezone)).log_error(TAG, "set_timezone");

        if (EspError err = halpp::Display::init_default())
        {
            return err.log(TAG, "Failed to initialize display");
        }
        halpp::Display::instance()
            .set_backlight(halpp::BacklightState::On, static_cast<uint8_t>(settings.system().brightness), 0)
            .log_error(TAG, "set_backlight");

        if (EspError err = halpp::Display::instance().init_lvgl())
        {
            return err.log(TAG, "Failed to initialize LVGL");
        }
        if (EspError err = halpp::display::Touch::init_default(on_screen_touched))
        {
            err.log(TAG, "Failed to initialize touch");
        }

        if (EspError err = audio_system.begin_tx())
        {
            err.log(TAG, "Failed to start audio mixer; continuing without audio");
        }
        else
        {
            const uint8_t vol_pct = static_cast<uint8_t>((settings.system().volume * 100) / 255);
            audio_system.speaker()
                .set_hardware_volume(vol_pct > 0 ? vol_pct : halpp::config::Audio::DEFAULT_VOLUME)
                .log_error(TAG, "set_hardware_volume");
            tts_stream_id = audio_system.mixer().acquire_stream(true, halpp::config::Audio::SAMPLE_RATE, 1, 16);
            if (tts_stream_id < 0)
            {
                ESP_LOGE(TAG, "Failed to acquire mixer stream for TTS");
            }
        }

        // A speech failure must not prevent the clock UI from starting.
        speech_available = flatsphere_sanotts_init(on_sano_samples, nullptr) == ESP_OK;
        if (!speech_available)
        {
            ESP_LOGE(TAG, "Speech unavailable; continuing with clock UI");
        }

        if (EspError err = home_button.begin({
                .debounce_ms = 100,
                .intr_type = GPIO_INTR_ANYEDGE,
                .pull_mode = GPIO_PULLUP_ONLY,
                .on_changed = on_home_button_changed,
                .ctx = nullptr,
            }))
        {
            err.log(TAG, "Failed to initialize home button");
        }

        // init LVGL UI
        {
            halpp::Display::Guard lock;
            ui_init();
            // hide controls before we have correct time
            hide_controls();
            // init time from rtc
            read_rtc_time(show_controls);
        }
        // init battery level
        read_battery_level();

        halpp::init_power_management({
            .inactivity_timeout_ms = static_cast<uint32_t>(settings.system().dim_time_s) * 1000U,
            .fade_in_ms = 200,
            .fade_out_ms = 200,
            .display_off_delay_ms = 0,
            .dim_backlight_level = 20,
            .disable_touch_on_sleep = false,
            .radio_sleep_timeout_ms = 0,
            .hibernate_timeout_ms = 0,
            .on_sleep_state_changed = on_power_sleep_changed,
        });

        if (settings.system().boot_sound)
        {
            int greeting_index = esp_random() % GREETING_NUM;
            speak(greetings[greeting_index]);
        }

        if (EspError err = clock_task.start({.name = "clock"}, nullptr, clock_task_step))
        {
            return err.log(TAG, "Failed to start clock task");
        }
        if (EspError err = battery_task.start({.name = "battery"}, nullptr, battery_task_step))
        {
            return err.log(TAG, "Failed to start battery task");
        }
        if (EspError err = rtc_sync_task.start({.name = "rtc_sync"}, nullptr, rtc_sync_task_step))
        {
            return err.log(TAG, "Failed to start RTC sync task");
        }

        return ESP_OK;
    }

    extern "C" void app_main(void)
    {
        ESP_ERROR_CHECK(setup().error());
        main_loop.run_forever();
    }
