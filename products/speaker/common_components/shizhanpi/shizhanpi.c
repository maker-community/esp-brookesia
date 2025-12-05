/*
 * SPDX-FileCopyrightText: 2024-2025 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdio.h>
#include <string.h>
#include <math.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "driver/spi_master.h"
#include "driver/i2s_std.h"
#include "driver/sdmmc_host.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_check.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_st7789.h"
#include "esp_lcd_touch_ft5x06.h"
#include "esp_lvgl_port.h"
#include "esp_spiffs.h"
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"
#include "esp_codec_dev.h"
#include "esp_codec_dev_defaults.h"

#include "bsp/esp-bsp.h"
#include "bsp_err_check.h"

// Default configuration values if not defined in Kconfig
#ifndef CONFIG_BSP_SPIFFS_MOUNT_POINT
#define CONFIG_BSP_SPIFFS_MOUNT_POINT "/spiffs"
#endif
#ifndef CONFIG_BSP_SPIFFS_PARTITION_LABEL
#define CONFIG_BSP_SPIFFS_PARTITION_LABEL "storage"
#endif
#ifndef CONFIG_BSP_SPIFFS_MAX_FILES
#define CONFIG_BSP_SPIFFS_MAX_FILES 5
#endif
#ifndef CONFIG_BSP_SPIFFS_FORMAT_ON_MOUNT_FAIL
#define CONFIG_BSP_SPIFFS_FORMAT_ON_MOUNT_FAIL 0
#endif
#ifndef CONFIG_BSP_SD_MOUNT_POINT
#define CONFIG_BSP_SD_MOUNT_POINT "/sdcard"
#endif
#ifndef CONFIG_BSP_SD_FORMAT_ON_MOUNT_FAIL
#define CONFIG_BSP_SD_FORMAT_ON_MOUNT_FAIL 0
#endif

static const char *TAG = "BSP_SHIZHANPI";

/******************************************************************************/
/****************************  Global Variables  ******************************/
/******************************************************************************/

// I2C Bus
static i2c_master_bus_handle_t i2c_bus_handle = NULL;
static i2c_master_dev_handle_t qmi8658_handle = NULL;
static i2c_master_dev_handle_t pca9557_handle = NULL;
static bool i2c_initialized = false;

// Display
static esp_lcd_panel_handle_t panel_handle = NULL;
static esp_lcd_panel_io_handle_t io_handle = NULL;
static esp_lcd_touch_handle_t tp = NULL;
static lv_disp_t *disp = NULL;
static lv_indev_t *disp_indev = NULL;

// SD Card
static sdmmc_card_t *bsp_sdcard = NULL;

// Audio
static i2s_chan_handle_t i2s_tx_chan = NULL;
static i2s_chan_handle_t i2s_rx_chan = NULL;
static const audio_codec_data_if_t *i2s_data_if = NULL;
static esp_codec_dev_handle_t play_dev_handle = NULL;

/******************************************************************************/
/****************************  Helper Macros  *********************************/
/******************************************************************************/

#define SET_BITS(_m, _s, _v)  ((_v) ? (_m)|((_s)) : (_m)&~((_s)))
#define LCD_CMD_BITS    (8)
#define LCD_PARAM_BITS  (8)

/******************************************************************************/
/****************************  QMI8658 Registers  *****************************/
/******************************************************************************/

enum qmi8658_reg {
    QMI8658_WHO_AM_I = 0,
    QMI8658_REVISION_ID,
    QMI8658_CTRL1,
    QMI8658_CTRL2,
    QMI8658_CTRL3,
    QMI8658_CTRL4,
    QMI8658_CTRL5,
    QMI8658_CTRL6,
    QMI8658_CTRL7,
    QMI8658_CTRL8,
    QMI8658_CTRL9,
    QMI8658_CATL1_L,
    QMI8658_CATL1_H,
    QMI8658_CATL2_L,
    QMI8658_CATL2_H,
    QMI8658_CATL3_L,
    QMI8658_CATL3_H,
    QMI8658_CATL4_L,
    QMI8658_CATL4_H,
    QMI8658_STATUS0 = 46,
    QMI8658_STATUS1,
    QMI8658_AX_L = 53,
    QMI8658_AX_H,
    QMI8658_AY_L,
    QMI8658_AY_H,
    QMI8658_AZ_L,
    QMI8658_AZ_H,
    QMI8658_GX_L,
    QMI8658_GX_H,
    QMI8658_GY_L,
    QMI8658_GY_H,
    QMI8658_GZ_L,
    QMI8658_GZ_H,
    QMI8658_RESET = 96
};

/******************************************************************************/
/*****************************  I2C Interface  ********************************/
/******************************************************************************/

esp_err_t bsp_power_init(bool enable)
{
    if (!i2c_initialized) {
        ESP_RETURN_ON_ERROR(bsp_i2c_init(), TAG, "I2C init failed");
    }
    
    // Initialize PCA9557 IO expander
    ESP_RETURN_ON_ERROR(bsp_pca9557_init(), TAG, "PCA9557 init failed");

    // Enable/disable power amplifier
    bsp_pa_en(enable ? 1 : 0);
    
    ESP_LOGI(TAG, "Power init: PA %s", enable ? "enabled" : "disabled");
    return ESP_OK;
}

esp_err_t bsp_i2c_init(void)
{
    if (i2c_initialized) {
        return ESP_OK;
    }

    const i2c_master_bus_config_t bus_config = {
        .i2c_port = BSP_I2C_NUM,
        .sda_io_num = BSP_I2C_SDA,
        .scl_io_num = BSP_I2C_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    ESP_RETURN_ON_ERROR(i2c_new_master_bus(&bus_config, &i2c_bus_handle), TAG, "I2C bus init failed");

    // Add QMI8658 device
    i2c_device_config_t qmi8658_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = BSP_QMI8658_ADDR,
        .scl_speed_hz = CONFIG_BSP_I2C_CLK_SPEED_HZ,
    };
    ESP_RETURN_ON_ERROR(i2c_master_bus_add_device(i2c_bus_handle, &qmi8658_cfg, &qmi8658_handle), 
                        TAG, "QMI8658 add failed");

    // Add PCA9557 device
    i2c_device_config_t pca9557_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = BSP_PCA9557_ADDR,
        .scl_speed_hz = CONFIG_BSP_I2C_CLK_SPEED_HZ,
    };
    ESP_RETURN_ON_ERROR(i2c_master_bus_add_device(i2c_bus_handle, &pca9557_cfg, &pca9557_handle),
                        TAG, "PCA9557 add failed");

    i2c_initialized = true;
    ESP_LOGI(TAG, "I2C initialized");
    return ESP_OK;
}

esp_err_t bsp_i2c_deinit(void)
{
    ESP_RETURN_ON_ERROR(i2c_del_master_bus(i2c_bus_handle), TAG, "I2C deinit failed");
    i2c_initialized = false;
    return ESP_OK;
}

i2c_master_bus_handle_t bsp_i2c_get_handle(void)
{
    if (!i2c_initialized) {
        bsp_i2c_init();
    }
    return i2c_bus_handle;
}

/******************************************************************************/
/*************************  PCA9557 IO Expander  ******************************/
/******************************************************************************/

static esp_err_t pca9557_register_read(uint8_t reg_addr, uint8_t *data, size_t len)
{
    return i2c_master_transmit_receive(pca9557_handle, &reg_addr, 1, data, len, 1000);
}

static esp_err_t pca9557_register_write_byte(uint8_t reg_addr, uint8_t data)
{
    uint8_t write_buf[2] = {reg_addr, data};
    return i2c_master_transmit(pca9557_handle, write_buf, sizeof(write_buf), 1000);
}

esp_err_t bsp_pca9557_init(void)
{
    if (!i2c_initialized) {
        ESP_RETURN_ON_ERROR(bsp_i2c_init(), TAG, "I2C init failed");
    }

    // Set default output values: DVP_PWDN=1, PA_EN=0, LCD_CS=1
    ESP_RETURN_ON_ERROR(pca9557_register_write_byte(BSP_PCA9557_OUTPUT_PORT, 0x05),
                        TAG, "PCA9557 output init failed");
    
    // Set IO0, IO1, IO2 as outputs, others as inputs
    ESP_RETURN_ON_ERROR(pca9557_register_write_byte(BSP_PCA9557_CONFIG_PORT, 0xF8),
                        TAG, "PCA9557 config failed");

    ESP_LOGI(TAG, "PCA9557 initialized");
    return ESP_OK;
}

static esp_err_t pca9557_set_output_state(uint8_t gpio_bit, uint8_t level)
{
    uint8_t data;
    ESP_RETURN_ON_ERROR(pca9557_register_read(BSP_PCA9557_OUTPUT_PORT, &data, 1),
                        TAG, "PCA9557 read failed");
    return pca9557_register_write_byte(BSP_PCA9557_OUTPUT_PORT, SET_BITS(data, gpio_bit, level));
}

void bsp_lcd_cs(uint8_t level)
{
    pca9557_set_output_state(BSP_PCA9557_LCD_CS, level);
}

void bsp_pa_en(uint8_t level)
{
    pca9557_set_output_state(BSP_PCA9557_PA_EN, level);
}

void bsp_camera_pwdn(uint8_t level)
{
    pca9557_set_output_state(BSP_PCA9557_DVP_PWDN, level);
}

/******************************************************************************/
/****************************  QMI8658 IMU Sensor  ****************************/
/******************************************************************************/

static esp_err_t qmi8658_register_read(uint8_t reg_addr, uint8_t *data, size_t len)
{
    return i2c_master_transmit_receive(qmi8658_handle, &reg_addr, 1, data, len, 1000);
}

static esp_err_t qmi8658_register_write_byte(uint8_t reg_addr, uint8_t data)
{
    uint8_t write_buf[2] = {reg_addr, data};
    return i2c_master_transmit(qmi8658_handle, write_buf, sizeof(write_buf), 1000);
}

esp_err_t bsp_qmi8658_init(void)
{
    if (!i2c_initialized) {
        ESP_RETURN_ON_ERROR(bsp_i2c_init(), TAG, "I2C init failed");
    }

    uint8_t id = 0;
    uint8_t count = 0;

    // Check device ID
    while (id != 0x05 && count < 3) {
        qmi8658_register_read(QMI8658_WHO_AM_I, &id, 1);
        if (id != 0x05) {
            vTaskDelay(pdMS_TO_TICKS(100));
            count++;
        }
    }

    if (id != 0x05) {
        ESP_LOGE(TAG, "QMI8658 not found");
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "QMI8658 detected");

    // Reset device
    ESP_RETURN_ON_ERROR(qmi8658_register_write_byte(QMI8658_RESET, 0xB0), TAG, "Reset failed");
    vTaskDelay(pdMS_TO_TICKS(10));

    // Configure motion detection
    qmi8658_register_write_byte(QMI8658_CATL1_L, 1);
    qmi8658_register_write_byte(QMI8658_CATL1_H, 1);
    qmi8658_register_write_byte(QMI8658_CATL2_L, 1);
    qmi8658_register_write_byte(QMI8658_CATL2_H, 1);
    qmi8658_register_write_byte(QMI8658_CATL3_L, 1);
    qmi8658_register_write_byte(QMI8658_CATL3_H, 1);
    qmi8658_register_write_byte(QMI8658_CATL4_L, 0x77);
    qmi8658_register_write_byte(QMI8658_CATL4_H, 0x01);
    qmi8658_register_write_byte(QMI8658_CTRL9, 0x0E);

    qmi8658_register_write_byte(QMI8658_CATL1_L, 1);
    qmi8658_register_write_byte(QMI8658_CATL1_H, 1);
    qmi8658_register_write_byte(QMI8658_CATL2_L, 0xE8);
    qmi8658_register_write_byte(QMI8658_CATL2_H, 0x03);
    qmi8658_register_write_byte(QMI8658_CATL3_L, 0xE8);
    qmi8658_register_write_byte(QMI8658_CATL3_H, 0x03);
    qmi8658_register_write_byte(QMI8658_CATL4_H, 0x02);
    qmi8658_register_write_byte(QMI8658_CTRL9, 0x0E);

    // Enable accelerometer and gyroscope
    qmi8658_register_write_byte(QMI8658_CTRL1, 0x40);  // Enable address auto increment
    qmi8658_register_write_byte(QMI8658_CTRL7, 0x03);  // Enable ACC and GYR
    qmi8658_register_write_byte(QMI8658_CTRL2, 0x95);  // ACC: 4g, 250Hz
    qmi8658_register_write_byte(QMI8658_CTRL3, 0xD5);  // GYR: 512dps, 250Hz
    qmi8658_register_write_byte(QMI8658_CTRL8, 0x0E);  // Enable motion detection

    ESP_LOGI(TAG, "QMI8658 initialized");
    return ESP_OK;
}

void bsp_qmi8658_read_data(bsp_qmi8658_data_t *data)
{
    if (data == NULL) return;

    uint8_t status;
    int16_t buf[6];

    qmi8658_register_read(QMI8658_STATUS0, &status, 1);
    if (status & 0x03) {  // Data ready
        qmi8658_register_read(QMI8658_AX_L, (uint8_t *)buf, 12);
        data->acc_x = buf[0];
        data->acc_y = buf[1];
        data->acc_z = buf[2];
        data->gyr_x = buf[3];
        data->gyr_y = buf[4];
        data->gyr_z = buf[5];
    }
}

void bsp_qmi8658_get_angles(bsp_qmi8658_data_t *data)
{
    if (data == NULL) return;

    bsp_qmi8658_read_data(data);

    float temp;
    temp = (float)data->acc_x / sqrtf((float)data->acc_y * data->acc_y + (float)data->acc_z * data->acc_z);
    data->angle_x = atanf(temp) * 57.29578f;

    temp = (float)data->acc_y / sqrtf((float)data->acc_x * data->acc_x + (float)data->acc_z * data->acc_z);
    data->angle_y = atanf(temp) * 57.29578f;

    temp = sqrtf((float)data->acc_x * data->acc_x + (float)data->acc_y * data->acc_y) / (float)data->acc_z;
    data->angle_z = atanf(temp) * 57.29578f;
}

uint8_t bsp_qmi8658_get_motion(void)
{
    uint8_t status = 0;
    qmi8658_register_read(QMI8658_STATUS1, &status, 1);
    return status;
}

/******************************************************************************/
/*****************************  Display Interface  ****************************/
/******************************************************************************/

esp_err_t bsp_display_brightness_init(void)
{
    const ledc_channel_config_t LCD_backlight_channel = {
        .gpio_num = BSP_LCD_BACKLIGHT,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = CONFIG_BSP_DISPLAY_BRIGHTNESS_LEDC_CH,
        .intr_type = LEDC_INTR_DISABLE,
        .timer_sel = LEDC_TIMER_0,
        .duty = 0,
        .hpoint = 0,
        .flags.output_invert = true
    };
    const ledc_timer_config_t LCD_backlight_timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .duty_resolution = LEDC_TIMER_10_BIT,
        .timer_num = LEDC_TIMER_0,
        .freq_hz = 5000,
        .clk_cfg = LEDC_AUTO_CLK
    };

    ESP_RETURN_ON_ERROR(ledc_timer_config(&LCD_backlight_timer), TAG, "LEDC timer config failed");
    ESP_RETURN_ON_ERROR(ledc_channel_config(&LCD_backlight_channel), TAG, "LEDC channel config failed");

    return ESP_OK;
}

esp_err_t bsp_display_brightness_set(int brightness_percent)
{
    if (brightness_percent > 100) {
        brightness_percent = 100;
    } else if (brightness_percent < 0) {
        brightness_percent = 0;
    }

    ESP_LOGD(TAG, "Setting LCD backlight: %d%%", brightness_percent);
    uint32_t duty_cycle = (1023 * brightness_percent) / 100;
    ESP_RETURN_ON_ERROR(ledc_set_duty(LEDC_LOW_SPEED_MODE, CONFIG_BSP_DISPLAY_BRIGHTNESS_LEDC_CH, duty_cycle),
                        TAG, "Set duty failed");
    ESP_RETURN_ON_ERROR(ledc_update_duty(LEDC_LOW_SPEED_MODE, CONFIG_BSP_DISPLAY_BRIGHTNESS_LEDC_CH),
                        TAG, "Update duty failed");

    return ESP_OK;
}

esp_err_t bsp_display_backlight_off(void)
{
    return bsp_display_brightness_set(0);
}

esp_err_t bsp_display_backlight_on(void)
{
    return bsp_display_brightness_set(100);
}

static esp_err_t bsp_display_panel_init(void)
{
    ESP_RETURN_ON_ERROR(bsp_display_brightness_init(), TAG, "Brightness init failed");

    // Initialize SPI bus
    const spi_bus_config_t buscfg = {
        .sclk_io_num = BSP_LCD_SPI_CLK,
        .mosi_io_num = BSP_LCD_SPI_MOSI,
        .miso_io_num = GPIO_NUM_NC,
        .quadwp_io_num = GPIO_NUM_NC,
        .quadhd_io_num = GPIO_NUM_NC,
        .max_transfer_sz = BSP_LCD_H_RES * CONFIG_BSP_LCD_DRAW_BUF_HEIGHT * sizeof(uint16_t),
    };
    ESP_RETURN_ON_ERROR(spi_bus_initialize(BSP_LCD_SPI_NUM, &buscfg, SPI_DMA_CH_AUTO),
                        TAG, "SPI init failed");

    // Initialize LCD panel IO
    const esp_lcd_panel_io_spi_config_t io_config = {
        .dc_gpio_num = BSP_LCD_DC,
        .cs_gpio_num = BSP_LCD_SPI_CS,
        .pclk_hz = BSP_LCD_PIXEL_CLOCK_HZ,
        .lcd_cmd_bits = LCD_CMD_BITS,
        .lcd_param_bits = LCD_PARAM_BITS,
        .spi_mode = 2,
        .trans_queue_depth = 10,
    };
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)BSP_LCD_SPI_NUM, 
                                                   &io_config, &io_handle),
                        TAG, "New panel IO failed");

    // Initialize LCD panel driver (ST7789)
    const esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = BSP_LCD_RST,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = BSP_LCD_BITS_PER_PIXEL,
    };
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_st7789(io_handle, &panel_config, &panel_handle),
                        TAG, "New panel failed");

    esp_lcd_panel_reset(panel_handle);
    bsp_lcd_cs(0);  // Pull CS low via PCA9557
    esp_lcd_panel_init(panel_handle);
    esp_lcd_panel_invert_color(panel_handle, true);
    esp_lcd_panel_swap_xy(panel_handle, true);
    esp_lcd_panel_mirror(panel_handle, true, false);
    esp_lcd_panel_disp_on_off(panel_handle, true);

    return ESP_OK;
}

static esp_err_t bsp_touch_init(esp_lcd_touch_handle_t *ret_touch)
{
    if (!i2c_initialized) {
        ESP_RETURN_ON_ERROR(bsp_i2c_init(), TAG, "I2C init failed");
    }

    esp_lcd_touch_config_t tp_cfg = {
        .x_max = BSP_LCD_V_RES,
        .y_max = BSP_LCD_H_RES,
        .rst_gpio_num = GPIO_NUM_NC,
        .int_gpio_num = GPIO_NUM_NC,
        .levels = {
            .reset = 0,
            .interrupt = 0,
        },
        .flags = {
            .swap_xy = 1,
            .mirror_x = 1,
            .mirror_y = 0,
        },
    };

    esp_lcd_panel_io_handle_t tp_io_handle = NULL;
    esp_lcd_panel_io_i2c_config_t tp_io_config = ESP_LCD_TOUCH_IO_I2C_FT5x06_CONFIG();
    tp_io_config.scl_speed_hz = CONFIG_BSP_I2C_CLK_SPEED_HZ;

    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_i2c_v2(i2c_bus_handle, &tp_io_config, &tp_io_handle),
                        TAG, "Touch IO init failed");
    ESP_RETURN_ON_ERROR(esp_lcd_touch_new_i2c_ft5x06(tp_io_handle, &tp_cfg, ret_touch),
                        TAG, "Touch init failed");

    return ESP_OK;
}

lv_disp_t *bsp_display_start(void)
{
    bsp_display_cfg_t cfg = {
        .lvgl_port_cfg = ESP_LVGL_PORT_INIT_CONFIG(),
        .buffer_size = BSP_LCD_H_RES * CONFIG_BSP_LCD_DRAW_BUF_HEIGHT,
        .double_buffer = CONFIG_BSP_LCD_DRAW_BUF_DOUBLE,
        .flags = {
            .buff_dma = true,
            .buff_spiram = false,
        }
    };
    return bsp_display_start_with_config(&cfg);
}

lv_disp_t *bsp_display_start_with_config(const bsp_display_cfg_t *cfg)
{
    // Initialize PCA9557 first (needed for LCD CS control)
    ESP_ERROR_CHECK(bsp_pca9557_init());

    // Initialize LVGL
    ESP_ERROR_CHECK(lvgl_port_init(&cfg->lvgl_port_cfg));

    // Initialize LCD panel
    ESP_ERROR_CHECK(bsp_display_panel_init());

    // Add LCD to LVGL
    const lvgl_port_display_cfg_t disp_cfg = {
        .io_handle = io_handle,
        .panel_handle = panel_handle,
        .buffer_size = cfg->buffer_size,
        .double_buffer = cfg->double_buffer,
        .hres = BSP_LCD_H_RES,
        .vres = BSP_LCD_V_RES,
        .monochrome = false,
        .rotation = {
            .swap_xy = true,
            .mirror_x = true,
            .mirror_y = false,
        },
        .flags = {
            .buff_dma = cfg->flags.buff_dma,
            .buff_spiram = cfg->flags.buff_spiram,
        }
    };
    disp = lvgl_port_add_disp(&disp_cfg);

    // Initialize touch
    ESP_ERROR_CHECK(bsp_touch_init(&tp));
    const lvgl_port_touch_cfg_t touch_cfg = {
        .disp = disp,
        .handle = tp,
    };
    disp_indev = lvgl_port_add_touch(&touch_cfg);

    // Turn on backlight
    bsp_display_backlight_on();

    return disp;
}

lv_disp_t *bsp_display_get(void)
{
    return disp;
}

bool bsp_display_lock(uint32_t timeout_ms)
{
    return lvgl_port_lock(timeout_ms);
}

void bsp_display_unlock(void)
{
    lvgl_port_unlock();
}

lv_indev_t *bsp_display_get_input_dev(void)
{
    return disp_indev;
}

/******************************************************************************/
/*****************************  SPIFFS Interface  *****************************/
/******************************************************************************/

esp_err_t bsp_spiffs_mount(void)
{
    esp_vfs_spiffs_conf_t conf = {
        .base_path = CONFIG_BSP_SPIFFS_MOUNT_POINT,
        .partition_label = CONFIG_BSP_SPIFFS_PARTITION_LABEL,
        .max_files = CONFIG_BSP_SPIFFS_MAX_FILES,
        .format_if_mount_failed = CONFIG_BSP_SPIFFS_FORMAT_ON_MOUNT_FAIL,
    };

    ESP_RETURN_ON_ERROR(esp_vfs_spiffs_register(&conf), TAG, "SPIFFS mount failed");

    size_t total = 0, used = 0;
    esp_err_t ret = esp_spiffs_info(conf.partition_label, &total, &used);
    if (ret == ESP_OK) {
        ESP_LOGI(TAG, "SPIFFS: total=%d, used=%d", total, used);
    }

    return ESP_OK;
}

esp_err_t bsp_spiffs_unmount(void)
{
    return esp_vfs_spiffs_unregister(CONFIG_BSP_SPIFFS_PARTITION_LABEL);
}

/******************************************************************************/
/****************************  SD Card Interface  *****************************/
/******************************************************************************/

esp_err_t bsp_sdcard_mount(void)
{
    esp_vfs_fat_sdmmc_mount_config_t mount_config = {
        .format_if_mount_failed = CONFIG_BSP_SD_FORMAT_ON_MOUNT_FAIL,
        .max_files = 5,
        .allocation_unit_size = 8 * 1024
    };

    sdmmc_host_t sdmmc_host = SDMMC_HOST_DEFAULT();
    sdmmc_slot_config_t slot_config = SDMMC_SLOT_CONFIG_DEFAULT();
    slot_config.width = 1;  // 1-line SD mode
    slot_config.clk = BSP_SD_CLK;
    slot_config.cmd = BSP_SD_CMD;
    slot_config.d0 = BSP_SD_D0;
    slot_config.flags |= SDMMC_SLOT_FLAG_INTERNAL_PULLUP;

    ESP_LOGI(TAG, "Mounting SD card");
    return esp_vfs_fat_sdmmc_mount(CONFIG_BSP_SD_MOUNT_POINT, &sdmmc_host, &slot_config, 
                                    &mount_config, &bsp_sdcard);
}

esp_err_t bsp_sdcard_unmount(void)
{
    return esp_vfs_fat_sdcard_unmount(CONFIG_BSP_SD_MOUNT_POINT, bsp_sdcard);
}

sdmmc_card_t *bsp_sdcard_get_handle(void)
{
    return bsp_sdcard;
}

/******************************************************************************/
/****************************  Audio Codec Interface  *************************/
/******************************************************************************/

static esp_err_t bsp_audio_i2s_init(void)
{
    if (i2s_tx_chan && i2s_rx_chan) {
        return ESP_OK;  // Already initialized
    }

    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(BSP_I2S_NUM, I2S_ROLE_MASTER);
    chan_cfg.auto_clear = true;
    ESP_RETURN_ON_ERROR(i2s_new_channel(&chan_cfg, &i2s_tx_chan, &i2s_rx_chan),
                        TAG, "I2S new channel failed");

    const i2s_std_config_t std_cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(BSP_AUDIO_SAMPLE_RATE),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
            .mclk = BSP_I2S_MCLK,
            .bclk = BSP_I2S_SCLK,
            .ws = BSP_I2S_LCLK,
            .dout = BSP_I2S_DOUT,
            .din = BSP_I2S_DSIN,
        },
    };

    if (i2s_tx_chan) {
        ESP_RETURN_ON_ERROR(i2s_channel_init_std_mode(i2s_tx_chan, &std_cfg),
                            TAG, "I2S TX init failed");
        ESP_RETURN_ON_ERROR(i2s_channel_enable(i2s_tx_chan), TAG, "I2S TX enable failed");
    }

    if (i2s_rx_chan) {
        ESP_RETURN_ON_ERROR(i2s_channel_init_std_mode(i2s_rx_chan, &std_cfg),
                            TAG, "I2S RX init failed");
        ESP_RETURN_ON_ERROR(i2s_channel_enable(i2s_rx_chan), TAG, "I2S RX enable failed");
    }

    audio_codec_i2s_cfg_t i2s_cfg = {
        .port = BSP_I2S_NUM,
        .rx_handle = i2s_rx_chan,
        .tx_handle = i2s_tx_chan,
    };
    i2s_data_if = audio_codec_new_i2s_data(&i2s_cfg);
    ESP_RETURN_ON_FALSE(i2s_data_if, ESP_FAIL, TAG, "I2S data interface failed");

    return ESP_OK;
}

esp_err_t bsp_codec_init(void)
{
    if (!i2c_initialized) {
        ESP_RETURN_ON_ERROR(bsp_i2c_init(), TAG, "I2C init failed");
    }

    ESP_RETURN_ON_ERROR(bsp_audio_i2s_init(), TAG, "I2S init failed");

    // Initialize ES8311 (DAC/Speaker)
    const audio_codec_gpio_if_t *gpio_if = audio_codec_new_gpio();
    audio_codec_i2c_cfg_t i2c_cfg = {
        .addr = BSP_ES8311_ADDR,
        .bus_handle = i2c_bus_handle,
    };
    const audio_codec_ctrl_if_t *i2c_ctrl_if = audio_codec_new_i2c_ctrl(&i2c_cfg);

    esp_codec_dev_hw_gain_t gain = {
        .pa_voltage = 5.0,
        .codec_dac_voltage = 3.3,
    };

    es8311_codec_cfg_t es8311_cfg = {
        .ctrl_if = i2c_ctrl_if,
        .gpio_if = gpio_if,
        .codec_mode = ESP_CODEC_DEV_WORK_MODE_DAC,
        .pa_pin = GPIO_NUM_NC,
        .pa_reverted = false,
        .master_mode = false,
        .use_mclk = true,
        .digital_mic = false,
        .invert_mclk = false,
        .invert_sclk = false,
        .hw_gain = gain,
    };
    const audio_codec_if_t *es8311_dev = es8311_codec_new(&es8311_cfg);

    esp_codec_dev_cfg_t codec_dev_cfg = {
        .dev_type = ESP_CODEC_DEV_TYPE_OUT,
        .codec_if = es8311_dev,
        .data_if = i2s_data_if,
    };
    play_dev_handle = esp_codec_dev_new(&codec_dev_cfg);

    // Set default volume
    esp_codec_dev_set_out_vol(play_dev_handle, CONFIG_BSP_AUDIO_DEFAULT_VOLUME);

    // Enable power amplifier via PCA9557
    bsp_pa_en(1);

    ESP_LOGI(TAG, "Audio codec initialized");
    return ESP_OK;
}

esp_err_t bsp_codec_set_volume(int volume)
{
    if (volume > 100) volume = 100;
    if (volume < 0) volume = 0;

    ESP_RETURN_ON_FALSE(play_dev_handle, ESP_ERR_INVALID_STATE, TAG, "Codec not initialized");
    return esp_codec_dev_set_out_vol(play_dev_handle, volume);
}

esp_err_t bsp_codec_mute_set(bool mute)
{
    ESP_RETURN_ON_FALSE(play_dev_handle, ESP_ERR_INVALID_STATE, TAG, "Codec not initialized");
    return esp_codec_dev_set_out_mute(play_dev_handle, mute);
}
