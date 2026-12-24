#include "screen.h"
#include "cat_status.h"
#include "info_panel.h"
#include <zephyr/drivers/display.h>
#include <zmk/display.h>


#define LOG_LEVEL CONFIG_LOG_DEFAULT_LEVEL
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(epaper_screen, LOG_LEVEL_INF);

static const struct device *display_dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_display));

#define SMALL_SCREEN_HEIGHT 100 /* the e-paper is 122 pixels high, the OLED modules 64 (0.96inch) or 32 (2.23inch) */
#define TINY_SCREEN_HEIGHT 48   /* below this, four lines of 8 pixels */

static lv_font_t small_font; /* unscii 8 with a fallback for the symbols, for the OLED modules */

sys_slist_t widgets = SYS_SLIST_STATIC_INIT(&widgets);


void ui_create(struct zmk_widget_screen *widget) {
    lv_obj_t *scr = widget->obj;
    LOG_INF("ui_create start");

    if (scr == NULL) {
        LOG_ERR("scr is NULL!");
        return;
    }

    memset(&widget->state, 0, sizeof(widget->state));
    widget->state.battery = 0;
    widget->state.layer_index = 0;
    widget->state.profile_index = 0;
    widget->state.is_bluetooth_connected = false;
    widget->state.is_split_connected = false;
    widget->state.is_sleeping = false;

    lv_obj_set_style_bg_color(scr, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);

    /* 1. Initialize Information Panel (Top 60%) */
    zmk_widget_info_panel_init(&widget->info_panel, scr);
    lv_obj_set_size(widget->info_panel.obj, LV_PCT(100), LV_PCT(60));
    lv_obj_set_pos(widget->info_panel.obj, 0, 0);

    /* 2. Initialize Cat Status Widget (Bottom 40%) */
    /* For simplicity, we'll pass NULL for cbuf as we are using image assets directly */
    zmk_widget_cat_status_init(&widget->cat_status, scr);
    lv_obj_set_size(widget->cat_status.obj, LV_PCT(100), LV_PCT(40));
    lv_obj_set_pos(widget->cat_status.obj, 0, LV_PCT(60));

    /* If using canvas-based drawing, cbuf would be used here.
       For now, we use image-based switching in cat_status.c */

    /* 3. An OLED module (with screen_detect): the information alone, lit on black, in unscii 8 (a pixel font: smaller
       anti-aliased ones lose strokes on a one-bit display) with the LV_SYMBOL_* glyphs, which it has not, from
       Montserrat 8. 128 x 64 (0.96inch) gives each label a line; 128 x 32 (2.23inch) has four lines of 8 pixels,
       so the half's role, which does not change, gives way. */
    lv_coord_t height = lv_display_get_vertical_resolution(lv_obj_get_display(scr));
    if (height < SMALL_SCREEN_HEIGHT) {
        small_font = lv_font_unscii_8;
        small_font.fallback = &lv_font_montserrat_8;
        if (height < TINY_SCREEN_HEIGHT) {
            small_font.line_height = 8; /* its glyphs are 8 high; the ninth line is spacing */
        }
        lv_obj_add_flag(widget->cat_status.obj, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_bg_color(scr, lv_color_black(), 0);
        lv_obj_set_size(widget->info_panel.obj, LV_PCT(100), LV_PCT(100));
        lv_obj_set_style_pad_all(widget->info_panel.obj, 0, 0); /* "Role: Peripheral" is 128 wide */
        lv_obj_set_style_pad_row(widget->info_panel.obj, height < TINY_SCREEN_HEIGHT ? 0 : 3, 0);
        for (int i = 0; i < INFO_ITEM_COUNT; i++) {
            lv_obj_set_style_text_font(widget->info_panel.labels[i], &small_font, 0);
            lv_obj_set_style_text_color(widget->info_panel.labels[i], lv_color_white(), 0);
        }
#if IS_ENABLED(CONFIG_ZMK_SPLIT)
        if (height < TINY_SCREEN_HEIGHT) {
            lv_obj_add_flag(widget->info_panel.labels[INFO_ITEM_ROLE], LV_OBJ_FLAG_HIDDEN);
        }
#endif
    }

    sys_slist_append(&widgets, &widget->node);

}


int zmk_widget_screen_init(struct zmk_widget_screen *widget, lv_obj_t *parent) {
    LOG_INF("zmk_widget_screen_init entry");

    if (!device_is_ready(display_dev)) {
        LOG_ERR("Display device not ready");
        return -ENODEV;
    }

    display_blanking_off(display_dev);

    lv_display_t *disp = lv_display_get_default();
    if (!disp) {
        LOG_ERR("No default LVGL display found");
        return -ENODEV;
    }

    widget->obj = parent;
    ui_create(widget);

    lv_obj_invalidate(widget->obj);
    lv_refr_now(disp);

    LOG_INF("zmk_widget_screen_init Done");
    return 0;
}

lv_obj_t *zmk_widget_screen_obj(struct zmk_widget_screen *widget) {
    return widget->obj;
}
