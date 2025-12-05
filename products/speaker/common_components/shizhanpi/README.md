# 立创实战派 ESP32-S3 Board Support Package

立创实战派 (ShiZhanPi) ESP32-S3 开发板的板级支持包 (BSP)。

## 硬件特性

- **MCU**: ESP32-S3
- **显示屏**: 320x240 LCD (ST7789 驱动)
- **触摸**: FT5x06 电容触摸
- **音频**: 
  - ES8311 DAC (扬声器输出)
  - ES7210 ADC (4通道麦克风阵列)
  - I2S接口
- **传感器**: QMI8658 六轴IMU (加速度计+陀螺仪)
- **IO扩展**: PCA9557 (用于LCD_CS, PA_EN, Camera_PWDN控制)
- **存储**: 
  - SPIFFS (内部Flash)
  - SD Card (SDMMC 1-line模式)
- **摄像头**: DVP接口 (可选)

## GPIO 配置

### I2C (100kHz)
- SDA: GPIO1
- SCL: GPIO2

### LCD (SPI3, 80MHz)
- MOSI: GPIO40
- CLK: GPIO41
- DC: GPIO39
- Backlight: GPIO42 (PWM控制)
- CS: 通过PCA9557控制

### 音频 I2S
- MCLK: GPIO38
- SCLK: GPIO14
- LRCK: GPIO13
- DOUT: GPIO45 (到扬声器)
- SDIN: GPIO12 (从麦克风)

### SD卡
- CMD: GPIO48
- CLK: GPIO47
- D0: GPIO21

### I2C设备地址
- PCA9557: 0x19
- QMI8658: 0x6A
- ES8311: 0x18
- ES7210: 0x82
- FT5x06: 0x38

## 使用方法

### 基本初始化

```c
#include "bsp/esp-bsp.h"

// 初始化I2C总线
bsp_i2c_init();

// 初始化IO扩展芯片
bsp_pca9557_init();

// 初始化显示屏和触摸屏
lv_disp_t *display = bsp_display_start();

// 打开背光
bsp_display_backlight_on();
```

### IMU传感器

```c
// 初始化IMU
bsp_qmi8658_init();

// 读取数据
bsp_qmi8658_data_t imu_data;
bsp_qmi8658_get_angles(&imu_data);
printf("Angle X: %.2f, Y: %.2f, Z: %.2f\n", 
       imu_data.angle_x, imu_data.angle_y, imu_data.angle_z);
```

### 音频播放

```c
// 初始化音频编解码器
bsp_codec_init();

// 设置音量 (0-100)
bsp_codec_set_volume(60);

// 静音控制
bsp_codec_mute_set(true);  // 静音
bsp_codec_mute_set(false); // 取消静音
```

### SD卡

```c
// 挂载SD卡
esp_err_t ret = bsp_sdcard_mount();
if (ret == ESP_OK) {
    // SD卡挂载在 /sdcard
    FILE *f = fopen("/sdcard/test.txt", "r");
    // ...
    fclose(f);
}

// 卸载SD卡
bsp_sdcard_unmount();
```

### SPIFFS

```c
// 挂载SPIFFS
bsp_spiffs_mount();

// 访问文件
FILE *f = fopen("/spiffs/data.bin", "r");
// ...
fclose(f);
```

## 配置选项

在 `menuconfig` 中配置:

```
Component config → Board Support Package (ShiZhanPi)
```

- I2C速度 (100kHz / 400kHz)
- SPIFFS 挂载点和分区
- SD卡挂载点
- LCD 缓冲区高度和双缓冲
- 音频默认音量
- 错误检查

## 注意事项

1. LCD的CS引脚通过PCA9557 IO扩展芯片控制，必须先初始化PCA9557
2. 功放使能(PA_EN)通过PCA9557控制，播放音频前需调用 `bsp_pa_en(1)`
3. 摄像头电源通过PCA9557控制，使用前需调用 `bsp_camera_pwdn(0)`
4. LVGL缓冲区使用DMA,不能同时使用PSRAM
5. 触摸屏和IMU共用I2C总线，注意总线冲突

## License

Apache-2.0
