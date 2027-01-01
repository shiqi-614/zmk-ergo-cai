#pragma once
#ifndef SCREEN_H_
#define SCREEN_H_

#include <lvgl.h>
#include <zephyr/kernel.h>
#include "cat_status.h"
#include "info_panel.h"

extern sys_slist_t widgets;

struct screen_state {
    uint8_t battery;
    bool charging;
    uint8_t layer_index;
    uint8_t profile_index;
    bool is_split_connected;
    bool is_bluetooth_connected;
    bool is_sleeping;
};

struct zmk_widget_screen {
    sys_snode_t node;
    lv_obj_t *obj;
    struct zmk_widget_info_panel info_panel;
    struct zmk_widget_cat_status cat_status;
    struct screen_state state;
};

int zmk_widget_screen_init(struct zmk_widget_screen *widget, lv_obj_t *parent);
lv_obj_t *zmk_widget_screen_obj(struct zmk_widget_screen *widget);


#endif /* SCREEN_H_ */
