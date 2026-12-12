SET(SOURCES screens/ui_WatchFace.c
    screens/ui_SetTime.c
    screens/ui_SetDate.c
    ui.c
    components/ui_comp_hook.c
    ui_helpers.c
    images/ui_images.c)

add_library(ui ${SOURCES})
