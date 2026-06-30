/*
 * Copyright (c) 2026 Vincent Franco
 * SPDX-License-Identifier: MIT
 *
 * Sibling of behavior_paw32xx_res_cycle: instead of cycling an index through a
 * fixed list, this sets the PAW32xx resolution to an ABSOLUTE CPI value and
 * persists the raw value. Built for host-driven config (a sensitivity slider)
 * where the host commands an exact CPI.
 *   param1: target CPI (clamped to [min-cpi, max-cpi]).
 *   param2: persist flag - 0 = apply only (live preview), non-zero = apply and
 *           save to flash (when `persistent`).
 *
 * Locality is BEHAVIOR_LOCALITY_EVENT_SOURCE so the central can drive a
 * specific half by invoking with event.source = that peripheral index (or
 * UINT8_MAX for local). Node name must be <= 8 chars (relay truncates to
 * ZMK_SPLIT_RUN_BEHAVIOR_DEV_LEN).
 */
#define DT_DRV_COMPAT zmk_behavior_paw32xx_res_set

#include <stdlib.h>

#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/settings/settings.h>

#include <drivers/behavior.h>
#include <zmk/behavior.h>

#include "paw32xx_res_set.h"

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#if DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT)

/* Exported by zmk-driver-paw3222; see behavior_paw32xx_res_cycle.c. */
int paw32xx_set_resolution(const struct device *dev, uint16_t res_cpi);

#define SETTINGS_PREFIX "paw_set"

struct behavior_paw32xx_res_set_config {
    const struct device *sensor_device;
    const char *settings_key;
    int32_t save_delay;
    int32_t load_delay;
    uint16_t default_cpi;
    uint16_t min_cpi;
    uint16_t max_cpi;
    uint16_t step_cpi;
    bool persistent;
};

struct behavior_paw32xx_res_set_state {
    uint16_t cpi;
};

struct behavior_paw32xx_res_set_data {
    const struct device *dev;
#if IS_ENABLED(CONFIG_SETTINGS)
    struct k_work_delayable load_work;
    struct k_work_delayable save_work;
#endif
    struct behavior_paw32xx_res_set_state state;
};

static uint16_t clamp_cpi(const struct behavior_paw32xx_res_set_config *config, uint32_t cpi) {
    if (cpi < config->min_cpi) {
        return config->min_cpi;
    }
    if (cpi > config->max_cpi) {
        return config->max_cpi;
    }
    return (uint16_t)cpi;
}

#if IS_ENABLED(CONFIG_SETTINGS)

static void save_work_callback(struct k_work *work) {
    struct k_work_delayable *dwork = k_work_delayable_from_work(work);
    struct behavior_paw32xx_res_set_data *data =
        CONTAINER_OF(dwork, struct behavior_paw32xx_res_set_data, save_work);
    const struct behavior_paw32xx_res_set_config *config = data->dev->config;

    int err = settings_save_one(config->settings_key, &data->state,
                                sizeof(struct behavior_paw32xx_res_set_state));
    if (err < 0) {
        LOG_ERR("Failed to save settings %d", err);
    }
}

static void load_work_callback(struct k_work *work) {
    struct k_work_delayable *dwork = k_work_delayable_from_work(work);
    struct behavior_paw32xx_res_set_data *data =
        CONTAINER_OF(dwork, struct behavior_paw32xx_res_set_data, load_work);
    const struct behavior_paw32xx_res_set_config *config = data->dev->config;

    int err = paw32xx_set_resolution(config->sensor_device, data->state.cpi);
    if (err < 0) {
        LOG_ERR("Failed to restore resolution on %s (err %d)", config->sensor_device->name, err);
    }
}

#endif

static int behavior_paw32xx_res_set_init(const struct device *dev) {
    struct behavior_paw32xx_res_set_data *data = dev->data;
    const struct behavior_paw32xx_res_set_config *config = dev->config;
    data->dev = dev;
    data->state.cpi = config->default_cpi;

#if IS_ENABLED(CONFIG_SETTINGS)
    if (config->persistent) {
        k_work_init_delayable(&data->save_work, save_work_callback);
    }
#endif
    return 0;
}

static int on_keymap_binding_pressed(struct zmk_behavior_binding *binding,
                                     struct zmk_behavior_binding_event event) {
    const struct device *dev = zmk_behavior_get_binding(binding->behavior_dev);
    struct behavior_paw32xx_res_set_data *data = dev->data;
    const struct behavior_paw32xx_res_set_config *config = dev->config;

    uint16_t cpi = clamp_cpi(config, binding->param1);
    bool persist = (binding->param2 != 0);

    int err = paw32xx_set_resolution(config->sensor_device, cpi);
    if (err < 0) {
        LOG_ERR("Failed to set resolution %u on %s (err %d)", cpi, config->sensor_device->name,
                err);
        return err;
    }
    data->state.cpi = cpi;
    LOG_INF("Set %s resolution to %u CPI", config->sensor_device->name, cpi);

#if IS_ENABLED(CONFIG_SETTINGS)
    if (persist && config->persistent) {
        k_work_reschedule(&data->save_work, K_MSEC(config->save_delay));
    }
#endif
    return 0;
}

static int on_keymap_binding_released(struct zmk_behavior_binding *binding,
                                      struct zmk_behavior_binding_event event) {
    return 0;
}

uint16_t paw32xx_res_set_get(const struct device *dev) {
    struct behavior_paw32xx_res_set_data *data = dev->data;
    return data->state.cpi;
}

uint16_t paw32xx_res_set_min(const struct device *dev) {
    const struct behavior_paw32xx_res_set_config *config = dev->config;
    return config->min_cpi;
}

uint16_t paw32xx_res_set_max(const struct device *dev) {
    const struct behavior_paw32xx_res_set_config *config = dev->config;
    return config->max_cpi;
}

uint16_t paw32xx_res_set_step(const struct device *dev) {
    const struct behavior_paw32xx_res_set_config *config = dev->config;
    return config->step_cpi;
}

static const struct behavior_driver_api behavior_paw32xx_res_set_driver_api = {
    .locality = BEHAVIOR_LOCALITY_EVENT_SOURCE,
    .binding_pressed = on_keymap_binding_pressed,
    .binding_released = on_keymap_binding_released,
};

#define RES_SET_INST(n)                                                                            \
    static struct behavior_paw32xx_res_set_data data##n = {};                                      \
    static const struct behavior_paw32xx_res_set_config config##n = {                              \
        .sensor_device = DEVICE_DT_GET(DT_INST_PHANDLE(n, sensor_device)),                         \
        .default_cpi = DT_INST_PROP(n, default_cpi),                                               \
        .min_cpi = DT_INST_PROP(n, min_cpi),                                                       \
        .max_cpi = DT_INST_PROP(n, max_cpi),                                                       \
        .step_cpi = DT_INST_PROP(n, step_cpi),                                                     \
        .save_delay = DT_INST_PROP(n, save_delay),                                                 \
        .load_delay = DT_INST_PROP(n, load_delay),                                                 \
        .persistent = DT_INST_PROP(n, persistent),                                                 \
        .settings_key = SETTINGS_PREFIX "/" #n,                                                    \
    };                                                                                             \
    BEHAVIOR_DT_INST_DEFINE(n, behavior_paw32xx_res_set_init, NULL, &data##n, &config##n,          \
                            POST_KERNEL, 95, &behavior_paw32xx_res_set_driver_api);

DT_INST_FOREACH_STATUS_OKAY(RES_SET_INST)

#if IS_ENABLED(CONFIG_SETTINGS)

#define RES_SET_SETTINGS_INST(n)                                                                   \
    case n: {                                                                                      \
        data = &data##n;                                                                           \
        config = &config##n;                                                                       \
        break;                                                                                     \
    }

static int res_set_settings_load_cb(const char *name, size_t len, settings_read_cb read_cb,
                                    void *cb_arg) {
    struct behavior_paw32xx_res_set_data *data = NULL;
    const struct behavior_paw32xx_res_set_config *config = NULL;
    char *endptr;
    long identifier = strtol(name, &endptr, 10);
    int err = 0;

    if (endptr == name) {
        return -ENOENT;
    }

    switch (identifier) {
        DT_INST_FOREACH_STATUS_OKAY(RES_SET_SETTINGS_INST)
    default:
        return -ENOENT;
    }

    if (config->persistent) {
        err = read_cb(cb_arg, &data->state, sizeof(struct behavior_paw32xx_res_set_state));
        if (err >= 0) {
            data->state.cpi = clamp_cpi(config, data->state.cpi);
            k_work_init_delayable(&data->load_work, load_work_callback);
            k_work_schedule(&data->load_work, K_MSEC(config->load_delay));
        } else {
            LOG_ERR("Failed to load settings %d", err);
        }
    }
    return MIN(err, 0);
}

SETTINGS_STATIC_HANDLER_DEFINE(paw32xx_res_set, SETTINGS_PREFIX, NULL, res_set_settings_load_cb,
                               NULL, NULL);
#endif

#endif /* DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT) */
