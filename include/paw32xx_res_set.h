/*
 * Copyright (c) 2026 Vincent Franco
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <zephyr/device.h>

/* Introspection for host-facing config UIs that render from device truth.
 * These operate on a zmk,behavior-paw32xx-res-set device. */

/* Current CPI (last applied, or the boot default). */
uint16_t paw32xx_res_set_get(const struct device *dev);

/* Configured slider bounds / granularity for this sensor. */
uint16_t paw32xx_res_set_min(const struct device *dev);
uint16_t paw32xx_res_set_max(const struct device *dev);
uint16_t paw32xx_res_set_step(const struct device *dev);
