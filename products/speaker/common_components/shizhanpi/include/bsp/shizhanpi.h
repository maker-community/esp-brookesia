/*
 * SPDX-FileCopyrightText: 2024-2025 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "sdkconfig.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/sdmmc_host.h"
#include "esp_vfs_fat.h"
#include "lvgl.h"
#include "esp_lvgl_port.h"
#include "bsp/display.h"

/**************************************************************************************************
 *  BSP Capabilities
 **************************************************************************************************/

#define BSP_CAPS_DISPLAY        1
#define BSP_CAPS_TOUCH          1
#define BSP_CAPS_BUTTONS        0
#define BSP_CAPS_AUDIO          1
#define BSP_CAPS_AUDIO_SPEAKER  1
#define BSP_CAPS_AUDIO_MIC      1
#define BSP_CAPS_SDCARD         1
#define BSP_CAPS_IMU            1

/**************************************************************************************************
 *  立创实战派 ESP32-S3 引脚定义
 **************************************************************************************************/

/* I2C */
#define BSP_I2C_SCL           (GPIO_NUM_2)
#define BSP_I2C_SDA           (GPIO_NUM_1)

/* Audio I2S */
#define BSP_I2S_SCLK          (GPIO_NUM_14)  // BCLK
#define BSP_I2S_MCLK          (GPIO_NUM_38)
#define BSP_I2S_LCLK          (GPIO_NUM_13)  // WS/LRCK
#define BSP_I2S_DOUT          (GPIO_NUM_45)  // To Speaker (ES8311 DAC)
#define BSP_I2S_DSIN          (GPIO_NUM_12)  // From Mic (ES7210 ADC)
#define BSP_POWER_AMP_IO      (GPIO_NUM_NC)  // Controlled via PCA9557
#define BSP_POWER_CODEC_EN    (GPIO_NUM_NC)  // Not used

/* LCD Display */
#define BSP_LCD_SPI_MOSI      (GPIO_NUM_40)
#define BSP_LCD_SPI_CLK       (GPIO_NUM_41)
#define BSP_LCD_DC            (GPIO_NUM_39)  // Data/Command
#define BSP_LCD_BACKLIGHT     (GPIO_NUM_42)
#define BSP_LCD_SPI_CS        (GPIO_NUM_NC)  // Controlled by PCA9557
#define BSP_LCD_RST           (GPIO_NUM_NC)

/* SD Card */
#define BSP_SD_CMD            (GPIO_NUM_48)
#define BSP_SD_CLK            (GPIO_NUM_47)
#define BSP_SD_D0             (GPIO_NUM_21)

/* Camera (Optional DVP Interface) */
#define BSP_CAMERA_XCLK       (GPIO_NUM_5)
#define BSP_CAMERA_PCLK       (GPIO_NUM_7)
#define BSP_CAMERA_VSYNC      (GPIO_NUM_3)
#define BSP_CAMERA_HREF       (GPIO_NUM_46)
#define BSP_CAMERA_SIOD       (GPIO_NUM_1)   // Shared with I2C_SDA
#define BSP_CAMERA_SIOC       (GPIO_NUM_2)   // Shared with I2C_SCL
#define BSP_CAMERA_D0         (GPIO_NUM_16)
#define BSP_CAMERA_D1         (GPIO_NUM_18)
#define BSP_CAMERA_D2         (GPIO_NUM_8)
#define BSP_CAMERA_D3         (GPIO_NUM_17)
#define BSP_CAMERA_D4         (GPIO_NUM_15)
#define BSP_CAMERA_D5         (GPIO_NUM_6)
#define BSP_CAMERA_D6         (GPIO_NUM_4)
#define BSP_CAMERA_D7         (GPIO_NUM_9)

/**************************************************************************************************
 *  I2C Devices
 **************************************************************************************************/

/* PCA9557 IO Expander */
#define BSP_PCA9557_ADDR              0x19
#define BSP_PCA9557_INPUT_PORT        0x00
#define BSP_PCA9557_OUTPUT_PORT       0x01
#define BSP_PCA9557_POLARITY_INV      0x02
#define BSP_PCA9557_CONFIG_PORT       0x03

#define BSP_PCA9557_LCD_CS            BIT(0)
#define BSP_PCA9557_PA_EN             BIT(1)  // Power Amplifier Enable
#define BSP_PCA9557_DVP_PWDN          BIT(2)  // Camera Power Down

/* QMI8658 IMU Sensor */
#define BSP_QMI8658_ADDR              0x6A

/* ES8311 Audio DAC */
#define BSP_ES8311_ADDR               0x18

/* ES7210 Audio ADC */
#define BSP_ES7210_ADDR               0x82

/* FT5x06 Touch Controller */
#define BSP_FT5X06_ADDR               0x38

/**************************************************************************************************
 *  LCD Configuration
 **************************************************************************************************/

#define BSP_LCD_PIXEL_CLOCK_HZ     (80 * 1000 * 1000)
#define BSP_LCD_SPI_NUM            (SPI3_HOST)
#define BSP_LCD_H_RES              (320)
#define BSP_LCD_V_RES              (240)
#define BSP_LCD_BITS_PER_PIXEL     (16)

/**************************************************************************************************
 *  Audio Configuration
 **************************************************************************************************/

#define BSP_I2S_NUM                   (I2S_NUM_1)
#define BSP_AUDIO_SAMPLE_RATE         (16000)
#define BSP_AUDIO_MCLK_MULTIPLE       (384)
#define BSP_AUDIO_BIT_WIDTH           (16)
#define BSP_AUDIO_CHANNEL             (2)

#ifdef __cplusplus
extern "C" {
#endif

/**************************************************************************************************
 *  BSP Type Definitions
 **************************************************************************************************/

/**
 * @brief BSP display configuration structure
 */
typedef struct {
    lvgl_port_cfg_t lvgl_port_cfg;  /*!< LVGL port configuration */
    uint32_t        buffer_size;    /*!< Size of the buffer for the screen in pixels */
    bool            double_buffer;  /*!< True, if should be allocated two buffers */
    struct {
        unsigned int buff_dma: 1;    /*!< Allocated LVGL buffer will be DMA capable */
        unsigned int buff_spiram: 1; /*!< Allocated LVGL buffer will be in PSRAM */
    } flags;
} bsp_display_cfg_t;

/**
 * @brief QMI8658 IMU data structure
 */
typedef struct {
    int16_t acc_x;
    int16_t acc_y;
    int16_t acc_z;
    int16_t gyr_x;
    int16_t gyr_y;
    int16_t gyr_z;
    float   angle_x;
    float   angle_y;
    float   angle_z;
} bsp_qmi8658_data_t;

/**************************************************************************************************
 *  I2C Interface
 **************************************************************************************************/

#define BSP_I2C_NUM     CONFIG_BSP_I2C_NUM

/**
 * @brief Init power peripherals (power amplifier, codec enable, etc.)
 *
 * @param enable true to enable power, false to disable
 * @return ESP_OK on success
 */
esp_err_t bsp_power_init(bool enable);

/**
 * @brief Init I2C driver
 *
 * @return
 *      - ESP_OK                On success
 *      - ESP_ERR_INVALID_ARG   I2C parameter error
 *      - ESP_FAIL              I2C driver installation error
 */
esp_err_t bsp_i2c_init(void);

/**
 * @brief Deinit I2C driver and free its resources
 *
 * @return
 *      - ESP_OK                On success
 *      - ESP_ERR_INVALID_ARG   I2C parameter error
 */
esp_err_t bsp_i2c_deinit(void);

/**
 * @brief Get I2C driver handle
 *
 * @return I2C handle
 */
i2c_master_bus_handle_t bsp_i2c_get_handle(void);

/**************************************************************************************************
 *  PCA9557 IO Expander Interface
 **************************************************************************************************/

/**
 * @brief Initialize PCA9557 IO expander
 *
 * @return ESP_OK on success
 */
esp_err_t bsp_pca9557_init(void);

/**
 * @brief Control LCD CS pin via PCA9557
 *
 * @param level 0 for low, 1 for high
 */
void bsp_lcd_cs(uint8_t level);

/**
 * @brief Control Power Amplifier Enable pin via PCA9557
 *
 * @param level 0 for disable, 1 for enable
 */
void bsp_pa_en(uint8_t level);

/**
 * @brief Control Camera Power Down pin via PCA9557
 *
 * @param level 0 for power on, 1 for power down
 */
void bsp_camera_pwdn(uint8_t level);

/**************************************************************************************************
 *  QMI8658 IMU Sensor Interface
 **************************************************************************************************/

/**
 * @brief Initialize QMI8658 IMU sensor
 *
 * @return ESP_OK on success
 */
esp_err_t bsp_qmi8658_init(void);

/**
 * @brief Read accelerometer and gyroscope data
 *
 * @param data Pointer to data structure
 */
void bsp_qmi8658_read_data(bsp_qmi8658_data_t *data);

/**
 * @brief Get angles from accelerometer
 *
 * @param data Pointer to data structure
 */
void bsp_qmi8658_get_angles(bsp_qmi8658_data_t *data);

/**
 * @brief Get motion status
 *
 * @return Motion status byte
 */
uint8_t bsp_qmi8658_get_motion(void);

/**************************************************************************************************
 *  LCD Display Interface
 **************************************************************************************************/

/**
 * @brief Initialize display brightness control
 *
 * @return ESP_OK on success
 */
esp_err_t bsp_display_brightness_init(void);

/**
 * @brief Set display brightness
 *
 * @param brightness_percent Brightness in percent (0-100)
 * @return ESP_OK on success
 */
esp_err_t bsp_display_brightness_set(int brightness_percent);

/**
 * @brief Turn off display backlight
 *
 * @return ESP_OK on success
 */
esp_err_t bsp_display_backlight_off(void);

/**
 * @brief Turn on display backlight
 *
 * @return ESP_OK on success
 */
esp_err_t bsp_display_backlight_on(void);

/**
 * @brief Initialize display
 *
 * This function initializes SPI, display controller and starts LVGL handling task.
 *
 * @return Pointer to LVGL display or NULL when error occurred
 */
lv_disp_t *bsp_display_start(void);

/**
 * @brief Initialize display with custom configuration
 *
 * @param cfg display configuration
 * @return Pointer to LVGL display or NULL when error occurred
 */
lv_disp_t *bsp_display_start_with_config(const bsp_display_cfg_t *cfg);

/**
 * @brief Get pointer to LVGL display
 *
 * @return Pointer to LVGL display
 */
lv_disp_t *bsp_display_get(void);

/**
 * @brief Take LVGL mutex
 *
 * @param timeout_ms Timeout in milliseconds
 * @return true when mutex was taken, false on timeout
 */
bool bsp_display_lock(uint32_t timeout_ms);

/**
 * @brief Release LVGL mutex
 */
void bsp_display_unlock(void);

/**************************************************************************************************
 *  Touch Interface
 **************************************************************************************************/

/**
 * @brief Get pointer to input device (touch)
 *
 * @return Pointer to LVGL input device
 */
lv_indev_t *bsp_display_get_input_dev(void);

/**************************************************************************************************
 *  SPIFFS Interface
 **************************************************************************************************/

/**
 * @brief Mount SPIFFS filesystem
 *
 * @return ESP_OK on success
 */
esp_err_t bsp_spiffs_mount(void);

/**
 * @brief Unmount SPIFFS filesystem
 *
 * @return ESP_OK on success
 */
esp_err_t bsp_spiffs_unmount(void);

/**************************************************************************************************
 *  SD Card Interface
 **************************************************************************************************/

/**
 * @brief Mount SD card
 *
 * @return ESP_OK on success
 */
esp_err_t bsp_sdcard_mount(void);

/**
 * @brief Unmount SD card
 *
 * @return ESP_OK on success
 */
esp_err_t bsp_sdcard_unmount(void);

/**
 * @brief Get SD card handle
 *
 * @return SD card handle or NULL
 */
sdmmc_card_t *bsp_sdcard_get_handle(void);

/**************************************************************************************************
 *  Audio Codec Interface
 **************************************************************************************************/

/**
 * @brief Initialize audio codec (ES8311 + ES7210)
 *
 * @return ESP_OK on success
 */
esp_err_t bsp_codec_init(void);

/**
 * @brief Set audio volume
 *
 * @param volume Volume level (0-100)
 * @return ESP_OK on success
 */
esp_err_t bsp_codec_set_volume(int volume);

/**
 * @brief Mute/unmute audio output
 *
 * @param mute true to mute, false to unmute
 * @return ESP_OK on success
 */
esp_err_t bsp_codec_mute_set(bool mute);

#ifdef __cplusplus
}
#endif
