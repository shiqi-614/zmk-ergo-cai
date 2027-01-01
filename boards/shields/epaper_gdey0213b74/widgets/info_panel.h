#ifndef INFO_PANEL_H
#define INFO_PANEL_H

#include <zephyr/kernel.h>
#include <lvgl.h>

/* 信息栏的行，从上到下 */
typedef enum {
#if IS_ENABLED(CONFIG_ZMK_SPLIT)
    INFO_ITEM_ROLE,
#endif
    INFO_ITEM_PROFILE,
#if IS_ENABLED(CONFIG_ZMK_SPLIT)
    INFO_ITEM_SPLIT,
#endif
    INFO_ITEM_BATTERY,
    INFO_ITEM_LAYER,
    INFO_ITEM_COUNT // 自动计算项数 (分体 5，不分体 3)
} info_item_t;


/**
 * @brief The structure for the information panel widget.
 */
struct zmk_widget_info_panel {
    lv_obj_t *obj;          /* The LVGL object (container) */
    lv_obj_t *labels[INFO_ITEM_COUNT];    /* Array of labels for different information types */
};

/* Initialization function */
int zmk_widget_info_panel_init(struct zmk_widget_info_panel *widget, lv_obj_t *parent);

/* 导出各个子监听器的初始化接口 */
void zmk_widget_info_panel_layer_init(void);
void zmk_widget_info_panel_battery_init(void);
void zmk_widget_info_panel_profile_init(void);

#endif /* INFO_PANEL_H */
