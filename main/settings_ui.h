#pragma once

#include <cstdint>
#include <lvgl.h>

class Hal185C;

namespace flatsphere
{

    class Settings;

    class SettingsUi
    {
    public:
        constexpr SettingsUi(Settings& settings, const Hal185C& hal)
            : settings_(settings), hal_(hal)
        {
        }

        // Opens the settings screen (creating it lazily on first use).
        // Must be called with halpp::Display::Guard held or from an LVGL callback.
        void open();

    private:
        void init();
        void refresh();
        void open_set_date();
        void update_brightness_label(int32_t value);
        void update_volume_label(int32_t value);

        static void on_close_clicked(lv_event_t* e);
        static void on_brightness_changed(lv_event_t* e);
        static void on_volume_changed(lv_event_t* e);
        static void on_set_time_clicked(lv_event_t* e);

        Settings& settings_;
        const Hal185C& hal_;

        lv_obj_t* screen_ = nullptr;
        lv_obj_t* slider_brightness_ = nullptr;
        lv_obj_t* label_brightness_val_ = nullptr;
        lv_obj_t* slider_volume_ = nullptr;
        lv_obj_t* label_volume_title_ = nullptr;
        lv_obj_t* label_volume_val_ = nullptr;
        lv_obj_t* label_ntp_status_ = nullptr;
        lv_obj_t* label_set_time_btn_ = nullptr;
    };

} // namespace flatsphere
