#include "settings_ui.h"

#include <cstdio>
#include <ctime>

#include "hal/audio_system.hpp"
#include "hal/hal_185c.h"
#include "network/clock_network.hpp"
#include "settings/settings.hpp"
#include "ui/ui.h"
#include "ui/ui_helpers.h"

namespace flatsphere
{

    namespace
    {
        constexpr const char* TAG = "SETTINGS_UI";

        uint8_t volume_raw_to_percent(int32_t raw)
        {
            return static_cast<uint8_t>((raw * 100 + 127) / 255);
        }

        int32_t volume_percent_to_raw(uint8_t percent)
        {
            return (static_cast<int32_t>(percent) * 255 + 50) / 100;
        }

        void style_slider(lv_obj_t* slider, uint32_t accent_hex)
        {
            lv_obj_set_width(slider, 248);
            lv_obj_set_height(slider, 16);
            lv_obj_set_align(slider, LV_ALIGN_CENTER);

            lv_obj_set_style_bg_color(slider, lv_color_hex(0x252D3D), LV_PART_MAIN);
            lv_obj_set_style_bg_opa(slider, LV_OPA_COVER, LV_PART_MAIN);
            lv_obj_set_style_radius(slider, LV_RADIUS_CIRCLE, LV_PART_MAIN);

            lv_obj_set_style_bg_color(slider, lv_color_hex(accent_hex), LV_PART_INDICATOR);
            lv_obj_set_style_bg_opa(slider, LV_OPA_COVER, LV_PART_INDICATOR);
            lv_obj_set_style_radius(slider, LV_RADIUS_CIRCLE, LV_PART_INDICATOR);

            lv_obj_set_style_bg_color(slider, lv_color_hex(0xFFFFFF), LV_PART_KNOB);
            lv_obj_set_style_bg_opa(slider, LV_OPA_COVER, LV_PART_KNOB);
            lv_obj_set_style_border_color(slider, lv_color_hex(accent_hex), LV_PART_KNOB);
            lv_obj_set_style_border_width(slider, 3, LV_PART_KNOB);
            lv_obj_set_style_pad_all(slider, 6, LV_PART_KNOB);
            lv_obj_set_style_shadow_width(slider, 10, LV_PART_KNOB);
            lv_obj_set_style_shadow_opa(slider, LV_OPA_40, LV_PART_KNOB);
        }
    } // namespace

    void SettingsUi::open()
    {
        ui_reset_last_touch();
        if (!screen_)
        {
            init();
        }
        refresh();
        lv_scr_load_anim(screen_, LV_SCR_LOAD_ANIM_MOVE_BOTTOM, 250, 0, false);
    }

    void SettingsUi::update_brightness_label(int32_t value)
    {
        char buf[8];
        std::snprintf(buf, sizeof(buf), "%d%%", static_cast<int>(value));
        lv_label_set_text(label_brightness_val_, buf);
    }

    void SettingsUi::update_volume_label(int32_t value)
    {
        char buf[8];
        std::snprintf(buf, sizeof(buf), "%d%%", static_cast<int>(value));
        lv_label_set_text(label_volume_val_, buf);
        lv_label_set_text(label_volume_title_, value == 0 ? LV_SYMBOL_MUTE " Volume" : LV_SYMBOL_VOLUME_MAX " Volume");
    }

    void SettingsUi::refresh()
    {
        const uint8_t brightness = static_cast<uint8_t>(settings_.system().brightness);
        lv_slider_set_value(slider_brightness_, brightness, LV_ANIM_OFF);
        update_brightness_label(brightness);

        const uint8_t volume = volume_raw_to_percent(settings_.system().volume);
        lv_slider_set_value(slider_volume_, volume, LV_ANIM_OFF);
        update_volume_label(volume);

        if (is_ntp_synced())
        {
            lv_label_set_text(label_ntp_status_, LV_SYMBOL_WIFI " NTP: Active");
            lv_obj_set_style_text_color(label_ntp_status_, lv_color_hex(0x66BB6A), LV_PART_MAIN);
            lv_label_set_text(label_set_time_btn_, "Set time anyway");
        }
        else
        {
            lv_label_set_text(label_ntp_status_, LV_SYMBOL_WIFI " NTP: Off (Manual RTC)");
            lv_obj_set_style_text_color(label_ntp_status_, lv_color_hex(0x90A4AE), LV_PART_MAIN);
            lv_label_set_text(label_set_time_btn_, "Set time");
        }
    }

    void SettingsUi::open_set_date()
    {
        ui_reset_last_touch();
        struct tm timeinfo{};
        ui_load_datetime_from_rtc(&timeinfo);
        // UI years start from 2025
        if (timeinfo.tm_year < (2025 - 1900))
        {
            timeinfo.tm_year = 2025 - 1900;
        }
        lv_roller_set_selected(ui_RollerDay, timeinfo.tm_mday - 1, LV_ANIM_OFF);
        lv_roller_set_selected(ui_RollerMonth, timeinfo.tm_mon, LV_ANIM_OFF);
        lv_roller_set_selected(ui_RollerYear, timeinfo.tm_year + 1900 - 2025, LV_ANIM_OFF);

        _ui_screen_change(&ui_SetDate, LV_SCR_LOAD_ANIM_MOVE_LEFT, 250, 0, &ui_SetDate_screen_init);
    }

    void SettingsUi::on_close_clicked(lv_event_t* e)
    {
        if (lv_event_get_code(e) == LV_EVENT_CLICKED)
        {
            ui_reset_last_touch();
            _ui_screen_change(&ui_WatchFace, LV_SCR_LOAD_ANIM_MOVE_TOP, 250, 0, &ui_WatchFace_screen_init);
        }
    }

    void SettingsUi::on_brightness_changed(lv_event_t* e)
    {
        const lv_event_code_t code = lv_event_get_code(e);
        if (code != LV_EVENT_VALUE_CHANGED && code != LV_EVENT_RELEASED)
        {
            return;
        }
        auto* self = static_cast<SettingsUi*>(lv_event_get_user_data(e));
        ui_reset_last_touch();

        const int32_t val = lv_slider_get_value(self->slider_brightness_);
        self->update_brightness_label(val);
        self->hal_.display()
            .set_backlight(halpp::BacklightState::On, static_cast<uint8_t>(val), 0)
            .log_error(TAG, "set_backlight");

        if (code == LV_EVENT_RELEASED)
        {
            self->settings_.set_brightness(val).log_error(TAG, "save brightness");
        }
    }

    void SettingsUi::on_volume_changed(lv_event_t* e)
    {
        const lv_event_code_t code = lv_event_get_code(e);
        if (code != LV_EVENT_VALUE_CHANGED && code != LV_EVENT_RELEASED)
        {
            return;
        }
        auto* self = static_cast<SettingsUi*>(lv_event_get_user_data(e));
        ui_reset_last_touch();

        const int32_t val = lv_slider_get_value(self->slider_volume_);
        const uint8_t pct = static_cast<uint8_t>(val);
        self->update_volume_label(val);
        audio_system.speaker().set_hardware_volume(pct).log_error(TAG, "set_hardware_volume");

        if (code == LV_EVENT_RELEASED)
        {
            self->settings_.set_volume(volume_percent_to_raw(pct)).log_error(TAG, "save volume");
            if (pct > 0)
            {
                self->hal_.playButtonSound();
            }
        }
    }

    void SettingsUi::on_set_time_clicked(lv_event_t* e)
    {
        if (lv_event_get_code(e) == LV_EVENT_CLICKED)
        {
            auto* self = static_cast<SettingsUi*>(lv_event_get_user_data(e));
            self->open_set_date();
        }
    }

    void SettingsUi::init()
    {
        screen_ = lv_obj_create(nullptr);
        lv_obj_remove_flag(screen_, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_bg_color(screen_, lv_color_hex(0x10141C), LV_PART_MAIN);
        lv_obj_set_style_bg_opa(screen_, LV_OPA_COVER, LV_PART_MAIN);

        // Top circular [X] close button
        lv_obj_t* close_btn = lv_button_create(screen_);
        lv_obj_set_size(close_btn, 48, 44);
        lv_obj_set_align(close_btn, LV_ALIGN_CENTER);
        lv_obj_set_pos(close_btn, 0, -142);
        lv_obj_remove_flag(close_btn, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(close_btn, LV_RADIUS_CIRCLE, LV_PART_MAIN);
        lv_obj_set_style_bg_color(close_btn, lv_color_hex(0xC62828), LV_PART_MAIN);
        lv_obj_set_style_bg_opa(close_btn, LV_OPA_COVER, LV_PART_MAIN);
        lv_obj_set_style_shadow_width(close_btn, 0, LV_PART_MAIN);

        lv_obj_t* close_label = lv_label_create(close_btn);
        lv_label_set_text(close_label, LV_SYMBOL_CLOSE);
        lv_obj_set_style_text_font(close_label, &lv_font_montserrat_22, LV_PART_MAIN);
        lv_obj_set_style_text_color(close_label, lv_color_hex(0xFFFFFF), LV_PART_MAIN);
        lv_obj_center(close_label);

        // --- Brightness section ---
        lv_obj_t* brightness_title = lv_label_create(screen_);
        lv_label_set_text(brightness_title, LV_SYMBOL_EYE_OPEN " Brightness");
        lv_obj_set_style_text_font(brightness_title, &lv_font_montserrat_18, LV_PART_MAIN);
        lv_obj_set_style_text_color(brightness_title, lv_color_hex(0xE0E6F0), LV_PART_MAIN);
        lv_obj_align(brightness_title, LV_ALIGN_CENTER, -56, -86);

        label_brightness_val_ = lv_label_create(screen_);
        lv_label_set_text(label_brightness_val_, "40%");
        lv_obj_set_style_text_font(label_brightness_val_, &lv_font_montserrat_18, LV_PART_MAIN);
        lv_obj_set_style_text_color(label_brightness_val_, lv_color_hex(0xFFB300), LV_PART_MAIN);
        lv_obj_align(label_brightness_val_, LV_ALIGN_CENTER, 96, -86);

        slider_brightness_ = lv_slider_create(screen_);
        lv_slider_set_range(slider_brightness_, 10, 100);
        style_slider(slider_brightness_, 0xFFB300);
        lv_obj_set_pos(slider_brightness_, 0, -54);

        // --- Volume section ---
        label_volume_title_ = lv_label_create(screen_);
        lv_label_set_text(label_volume_title_, LV_SYMBOL_VOLUME_MAX " Volume");
        lv_obj_set_style_text_font(label_volume_title_, &lv_font_montserrat_18, LV_PART_MAIN);
        lv_obj_set_style_text_color(label_volume_title_, lv_color_hex(0xE0E6F0), LV_PART_MAIN);
        lv_obj_align(label_volume_title_, LV_ALIGN_CENTER, -68, -8);

        label_volume_val_ = lv_label_create(screen_);
        lv_label_set_text(label_volume_val_, "50%");
        lv_obj_set_style_text_font(label_volume_val_, &lv_font_montserrat_18, LV_PART_MAIN);
        lv_obj_set_style_text_color(label_volume_val_, lv_color_hex(0x29B6F6), LV_PART_MAIN);
        lv_obj_align(label_volume_val_, LV_ALIGN_CENTER, 96, -8);

        slider_volume_ = lv_slider_create(screen_);
        lv_slider_set_range(slider_volume_, 0, 100);
        style_slider(slider_volume_, 0x29B6F6);
        lv_obj_set_pos(slider_volume_, 0, 24);

        // --- NTP status notice ---
        label_ntp_status_ = lv_label_create(screen_);
        lv_label_set_text(label_ntp_status_, LV_SYMBOL_WIFI " NTP: Off (Manual RTC)");
        lv_obj_set_style_text_font(label_ntp_status_, &lv_font_montserrat_16, LV_PART_MAIN);
        lv_obj_set_style_text_color(label_ntp_status_, lv_color_hex(0x90A4AE), LV_PART_MAIN);
        lv_obj_align(label_ntp_status_, LV_ALIGN_CENTER, 0, 74);

        // --- Set time button ---
        lv_obj_t* set_time_btn = lv_button_create(screen_);
        lv_obj_set_size(set_time_btn, 196, 42);
        lv_obj_set_align(set_time_btn, LV_ALIGN_CENTER);
        lv_obj_set_pos(set_time_btn, 0, 122);
        lv_obj_remove_flag(set_time_btn, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(set_time_btn, LV_RADIUS_CIRCLE, LV_PART_MAIN);
        lv_obj_set_style_bg_color(set_time_btn, lv_color_hex(0x263248), LV_PART_MAIN);
        lv_obj_set_style_bg_opa(set_time_btn, LV_OPA_COVER, LV_PART_MAIN);
        lv_obj_set_style_border_color(set_time_btn, lv_color_hex(0x455A7A), LV_PART_MAIN);
        lv_obj_set_style_border_width(set_time_btn, 2, LV_PART_MAIN);
        lv_obj_set_style_shadow_width(set_time_btn, 0, LV_PART_MAIN);

        label_set_time_btn_ = lv_label_create(set_time_btn);
        lv_label_set_text(label_set_time_btn_, "Set time");
        lv_obj_set_style_text_font(label_set_time_btn_, &lv_font_montserrat_16, LV_PART_MAIN);
        lv_obj_set_style_text_color(label_set_time_btn_, lv_color_hex(0xE0E6F0), LV_PART_MAIN);
        lv_obj_center(label_set_time_btn_);

        // --- Event handlers ---
        lv_obj_add_event_cb(close_btn, on_close_clicked, LV_EVENT_CLICKED, this);
        lv_obj_add_event_cb(slider_brightness_, on_brightness_changed, LV_EVENT_VALUE_CHANGED, this);
        lv_obj_add_event_cb(slider_brightness_, on_brightness_changed, LV_EVENT_RELEASED, this);
        lv_obj_add_event_cb(slider_volume_, on_volume_changed, LV_EVENT_VALUE_CHANGED, this);
        lv_obj_add_event_cb(slider_volume_, on_volume_changed, LV_EVENT_RELEASED, this);
        lv_obj_add_event_cb(set_time_btn, on_set_time_clicked, LV_EVENT_CLICKED, this);
    }

} // namespace flatsphere
