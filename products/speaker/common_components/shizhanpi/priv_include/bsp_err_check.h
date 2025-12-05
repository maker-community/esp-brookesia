/*
 * SPDX-FileCopyrightText: 2024-2025 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#ifdef CONFIG_BSP_ERROR_CHECK
#define BSP_ERROR_CHECK_RETURN_ERR(x) ESP_RETURN_ON_ERROR(x, TAG, "BSP error")
#define BSP_ERROR_CHECK_RETURN_NULL(x) ESP_RETURN_ON_FALSE((x) == ESP_OK, NULL, TAG, "BSP error")
#define BSP_NULL_CHECK(x, ret) ESP_RETURN_ON_FALSE(x, ret, TAG, "Null pointer")
#define BSP_NULL_CHECK_GOTO(x, goto_tag) ESP_GOTO_ON_FALSE(x, goto_tag, TAG, "Null pointer")
#define BSP_ERROR_CHECK(x) ESP_ERROR_CHECK(x)
#else
#define BSP_ERROR_CHECK_RETURN_ERR(x) (x)
#define BSP_ERROR_CHECK_RETURN_NULL(x) (x)
#define BSP_NULL_CHECK(x, ret) (x)
#define BSP_NULL_CHECK_GOTO(x, goto_tag)
#define BSP_ERROR_CHECK(x) (x)
#endif

#ifdef __cplusplus
}
#endif
