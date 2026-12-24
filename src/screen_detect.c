/*
 * Which screen module sits in the screen socket (ErgoCai.modules screen/screen-socket), told by the e-paper's BUSY
 * line: after a reset on RST the e-paper's panel drives it low (idle), the OLED module holds it high through 1k, and
 * it is open without a module. The screen_detect shield defers both panels; this display resets the module once at
 * boot and reads BUSY with the pull-up until it goes low (the e-paper, the first of displays) or busy-timeout-ms
 * passes; then with the pull-down: high is the OLED (the second), low no module, and the display does not start.
 * It is the chosen display, so LVGL and ZMK draw on whichever panel is there: everything a display does is passed
 * on to it. Before the keyboard sleeps (ZMK suspends its devices, then powers off) it holds an OLED module in
 * reset: the pin keeps that level while the chip is off, so the 2.23inch module's 12 V boost, enabled by RST, stays
 * off, and waking up is a boot, which resets the module again. The e-paper is left as it was: it keeps its picture.
 */

#define DT_DRV_COMPAT ergocai_screen_detect

#include <zephyr/device.h>
#include <zephyr/drivers/display.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/pm/device.h>

LOG_MODULE_REGISTER(screen_detect, CONFIG_ZMK_LOG_LEVEL);

#define RESET_MS 10   /* RST low, as the e-paper's maker's own code does */
#define SETTLE_US 100 /* the pull's time to charge the open line */

struct screen_detect_config {
    struct gpio_dt_spec reset;
    struct gpio_dt_spec busy;
    int32_t busy_timeout_ms;
    const struct device *panels[2]; /* by BUSY after the reset: low, high */
};

struct screen_detect_data {
    const struct device *panel;
};

static int read_busy(const struct gpio_dt_spec *busy, gpio_flags_t pull) {
    int err = gpio_pin_configure_dt(busy, GPIO_INPUT | pull);
    if (err < 0) {
        return err;
    }
    k_busy_wait(SETTLE_US);
    return gpio_pin_get_raw(busy->port, busy->pin);
}

static int screen_detect_init(const struct device *dev) {
    const struct screen_detect_config *config = dev->config;
    struct screen_detect_data *data = dev->data;

    if (!gpio_is_ready_dt(&config->reset) || !gpio_is_ready_dt(&config->busy)) {
        return -ENODEV;
    }
    int err = gpio_pin_configure_dt(&config->reset, GPIO_OUTPUT_ACTIVE);
    if (err < 0) {
        return err;
    }
    k_msleep(RESET_MS);
    gpio_pin_set_dt(&config->reset, 0);
    int64_t until = k_uptime_get() + config->busy_timeout_ms;
    int up = read_busy(&config->busy, GPIO_PULL_UP);
    while (up == 1 && k_uptime_get() < until) {
        k_msleep(1);
        up = gpio_pin_get_raw(config->busy.port, config->busy.pin);
    }
    int down = up == 1 ? read_busy(&config->busy, GPIO_PULL_DOWN) : up;
    gpio_pin_configure_dt(&config->busy, GPIO_DISCONNECTED);
    if (up < 0 || down < 0) {
        return -EIO;
    }
    if (up != down) {
        LOG_INF("no screen module");
        return -ENODEV;
    }
    data->panel = config->panels[up];
    err = device_init(data->panel);
    LOG_INF("%s%s", data->panel->name, err ? ", which did not start" : "");
    return err;
}

#define PANEL(dev) (((const struct screen_detect_data *)(dev)->data)->panel)

static int screen_detect_blanking_on(const struct device *dev) { return display_blanking_on(PANEL(dev)); }

static int screen_detect_blanking_off(const struct device *dev) { return display_blanking_off(PANEL(dev)); }

static int screen_detect_write(const struct device *dev, const uint16_t x, const uint16_t y,
                               const struct display_buffer_descriptor *desc, const void *buf) {
    return display_write(PANEL(dev), x, y, desc, buf);
}

static int screen_detect_read(const struct device *dev, const uint16_t x, const uint16_t y,
                              const struct display_buffer_descriptor *desc, void *buf) {
    return display_read(PANEL(dev), x, y, desc, buf);
}

static void *screen_detect_get_framebuffer(const struct device *dev) {
    return display_get_framebuffer(PANEL(dev));
}

static int screen_detect_set_brightness(const struct device *dev, const uint8_t brightness) {
    return display_set_brightness(PANEL(dev), brightness);
}

static int screen_detect_set_contrast(const struct device *dev, const uint8_t contrast) {
    return display_set_contrast(PANEL(dev), contrast);
}

static void screen_detect_get_capabilities(const struct device *dev, struct display_capabilities *caps) {
    display_get_capabilities(PANEL(dev), caps);
}

static int screen_detect_set_pixel_format(const struct device *dev, const enum display_pixel_format format) {
    return display_set_pixel_format(PANEL(dev), format);
}

static int screen_detect_set_orientation(const struct device *dev, const enum display_orientation orientation) {
    return display_set_orientation(PANEL(dev), orientation);
}

#ifdef CONFIG_PM_DEVICE
static int screen_detect_pm_action(const struct device *dev, enum pm_device_action action) {
    const struct screen_detect_config *config = dev->config;

    if (PANEL(dev) != config->panels[1]) {
        return -ENOTSUP;
    }
    switch (action) {
    case PM_DEVICE_ACTION_SUSPEND:
        return gpio_pin_set_dt(&config->reset, 1);
    case PM_DEVICE_ACTION_RESUME: /* only if the keyboard did not power off after all: dark until the next boot */
        return gpio_pin_set_dt(&config->reset, 0);
    default:
        return -ENOTSUP;
    }
}
#endif

static DEVICE_API(display, screen_detect_api) = {
    .blanking_on = screen_detect_blanking_on,
    .blanking_off = screen_detect_blanking_off,
    .write = screen_detect_write,
    .read = screen_detect_read,
    .get_framebuffer = screen_detect_get_framebuffer,
    .set_brightness = screen_detect_set_brightness,
    .set_contrast = screen_detect_set_contrast,
    .get_capabilities = screen_detect_get_capabilities,
    .set_pixel_format = screen_detect_set_pixel_format,
    .set_orientation = screen_detect_set_orientation,
};

#define SCREEN_DETECT_DEFINE(n)                                                                    \
    BUILD_ASSERT(DT_INST_PROP_LEN(n, displays) == 2, "displays: BUSY low's panel, BUSY high's");   \
    static const struct screen_detect_config screen_detect_config_##n = {                          \
        .reset = GPIO_DT_SPEC_INST_GET(n, reset_gpios),                                            \
        .busy = GPIO_DT_SPEC_INST_GET(n, busy_gpios),                                              \
        .busy_timeout_ms = DT_INST_PROP(n, busy_timeout_ms),                                       \
        .panels = {DEVICE_DT_GET(DT_INST_PHANDLE_BY_IDX(n, displays, 0)),                          \
                   DEVICE_DT_GET(DT_INST_PHANDLE_BY_IDX(n, displays, 1))},                         \
    };                                                                                             \
    static struct screen_detect_data screen_detect_data_##n;                                      \
    PM_DEVICE_DT_INST_DEFINE(n, screen_detect_pm_action);                                          \
    DEVICE_DT_INST_DEFINE(n, screen_detect_init, PM_DEVICE_DT_INST_GET(n), &screen_detect_data_##n, \
                          &screen_detect_config_##n, POST_KERNEL,                                  \
                          CONFIG_ZMK_SCREEN_DETECT_INIT_PRIORITY, &screen_detect_api);

DT_INST_FOREACH_STATUS_OKAY(SCREEN_DETECT_DEFINE)
