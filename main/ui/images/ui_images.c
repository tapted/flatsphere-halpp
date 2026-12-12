#include "../ui.h"

extern const uint8_t watchface360_rgb565_start[] asm("_binary_watchface360_rgb565_start");
extern const uint8_t arm_hour_rgb565a8_start[] asm("_binary_arm_hour_rgb565a8_start");
extern const uint8_t arm_minute_rgb565a8_start[] asm("_binary_arm_minute_rgb565a8_start");
extern const uint8_t arm_second_rgb565a8_start[] asm("_binary_arm_second_rgb565a8_start");

const lv_image_dsc_t ui_img_watchface360_png = {
    .header = {
        .magic = LV_IMAGE_HEADER_MAGIC,
        .cf = LV_COLOR_FORMAT_RGB565,
        .w = 360,
        .h = 360,
    },
    .data_size = 360 * 360 * 2,
    .data = watchface360_rgb565_start,
};

const lv_image_dsc_t ui_img_armhour_png = {
    .header = {
        .magic = LV_IMAGE_HEADER_MAGIC,
        .cf = LV_COLOR_FORMAT_RGB565A8,
        .w = 29,
        .h = 131,
    },
    .data_size = 29 * 131 * 3,
    .data = arm_hour_rgb565a8_start,
};

const lv_image_dsc_t ui_img_armminute_png = {
    .header = {
        .magic = LV_IMAGE_HEADER_MAGIC,
        .cf = LV_COLOR_FORMAT_RGB565A8,
        .w = 29,
        .h = 173,
    },
    .data_size = 29 * 173 * 3,
    .data = arm_minute_rgb565a8_start,
};

const lv_image_dsc_t ui_img_armsecond_png = {
    .header = {
        .magic = LV_IMAGE_HEADER_MAGIC,
        .cf = LV_COLOR_FORMAT_RGB565A8,
        .w = 17,
        .h = 209,
    },
    .data_size = 17 * 209 * 3,
    .data = arm_second_rgb565a8_start,
};
