# 如何使用立创实战派 (ShiZhanPi) 开发板

本指南说明如何在 ESP-Brookesia Speaker 项目中使用立创实战派 ESP32-S3 开发板。

## 硬件准备

### 立创实战派 ESP32-S3 规格

- **MCU**: ESP32-S3 (双核 240MHz)
- **Flash**: 16MB
- **PSRAM**: 8MB (Octal SPI, 80MHz)
- **显示屏**: 320x240 TFT LCD (ST7789 驱动)
- **触摸**: FT5x06 电容触摸屏
- **音频输出**: ES8311 DAC
- **音频输入**: ES7210 4通道 ADC (麦克风阵列)
- **IMU**: QMI8658 六轴传感器
- **IO扩展**: PCA9557 (控制LCD_CS, PA_EN, Camera_PWDN)
- **存储**: SD卡槽 (SDMMC 1-line模式)
- **摄像头**: DVP接口 (可选)

## 快速开始

### 1. 配置项目使用立创实战派

#### 方法一:使用预配置文件 (推荐)

```bash
cd products/speaker
cp sdkconfig.defaults.shizhanpi sdkconfig
```

#### 方法二:使用 menuconfig

```bash
cd products/speaker
idf.py menuconfig
```

在 `Board Selection` 菜单中选择 `ShiZhanPi (立创实战派) Board`

### 2. 编译和烧录

```bash
idf.py build
idf.py -p COM_PORT flash monitor
```

将 `COM_PORT` 替换为你的实际串口号 (如 COM3, /dev/ttyUSB0 等)。

## 硬件引脚定义

### I2C 总线 (100kHz)
| 功能 | GPIO |
|------|------|
| SDA  | 1    |
| SCL  | 2    |

### LCD 显示屏 (SPI3, 80MHz)
| 功能       | GPIO | 备注                |
|-----------|------|---------------------|
| MOSI      | 40   |                     |
| CLK       | 41   |                     |
| DC        | 39   | 数据/命令控制         |
| Backlight | 42   | PWM 控制            |
| CS        | -    | 由 PCA9557 BIT0 控制 |
| RST       | -    | 未使用               |

### 音频 I2S
| 功能 | GPIO | 备注          |
|-----|------|--------------|
| MCLK | 38   | 主时钟       |
| SCLK | 14   | 位时钟       |
| LRCK | 13   | 字选择       |
| DOUT | 45   | 到扬声器     |
| SDIN | 12   | 从麦克风阵列 |

### SD 卡 (SDMMC 1-line)
| 功能 | GPIO |
|-----|------|
| CMD | 48   |
| CLK | 47   |
| D0  | 21   |

### I2C 设备地址
| 设备     | 地址   | 功能                    |
|---------|--------|------------------------|
| PCA9557 | 0x19   | IO 扩展芯片             |
| QMI8658 | 0x6A   | 6轴 IMU                |
| ES8311  | 0x18   | 音频 DAC               |
| ES7210  | 0x82   | 音频 ADC (4通道)       |
| FT5x06  | 0x38   | 触摸屏控制器            |

### PCA9557 IO 扩展端口定义
| 位 | 功能       | 说明                |
|----|-----------|---------------------|
| 0  | LCD_CS    | LCD 片选            |
| 1  | PA_EN     | 功放使能            |
| 2  | DVP_PWDN  | 摄像头电源控制       |

## BSP 配置选项

在 `menuconfig` 中配置:

```
Component config → Board Support Package (ShiZhanPi)
```

### 可配置项

- **I2C 速度**: 100kHz (标准) 或 400kHz (快速)
- **SPIFFS**:
  - 挂载点: `/spiffs` (默认)
  - 分区标签: `storage` (默认)
  - 最大文件数: 5 (默认)
  - 挂载失败时格式化: 否 (默认)
  
- **SD 卡**:
  - 挂载点: `/sdcard` (默认)
  - 挂载失败时格式化: 否 (默认)
  
- **显示屏**:
  - LEDC 通道: 0 (默认)
  - 帧缓冲高度: 20 行 (默认)
  - 双缓冲: 是 (默认)
  
- **音频**:
  - 默认音量: 60 (0-100)

- **错误检查**: 是 (默认)

## 功能验证

### 显示屏测试

确保显示屏和触摸功能正常:
- 开机后应该能看到 Brookesia UI
- 触摸屏应该有响应

### 音频测试

- 扬声器输出应该正常
- 麦克风阵列可以录音

### IMU 测试

QMI8658 六轴传感器可以检测:
- 加速度 (X, Y, Z)
- 陀螺仪 (X, Y, Z)
- 倾角计算

### 存储测试

- SPIFFS 应该能访问 `/spiffs` 目录
- SD 卡应该能访问 `/sdcard` 目录

## 已知问题和注意事项

1. **LCD CS 控制**: LCD 的 CS 引脚通过 PCA9557 IO 扩展芯片控制,必须先初始化 PCA9557 才能使用 LCD

2. **功放控制**: 功放使能 (PA_EN) 通过 PCA9557 控制,播放音频前需要调用 `bsp_pa_en(1)` 启用

3. **摄像头电源**: 摄像头电源通过 PCA9557 的 DVP_PWDN 控制,使用前需要调用 `bsp_camera_pwdn(0)` 来启用摄像头

4. **LVGL 缓冲区**: 使用 DMA,不能同时启用 PSRAM。如果需要大缓冲区,请调整 `CONFIG_BSP_LCD_DRAW_BUF_HEIGHT`

5. **I2C 总线共享**: 触摸屏、IMU、PCA9557、ES8311、ES7210 都在同一个 I2C 总线上,注意避免总线冲突

6. **触摸屏 ID 读取**: FT5x06 触摸屏可能需要禁用 ID 读取才能正常工作 (`CONFIG_ESP_LCD_TOUCH_CST816S_DISABLE_READ_ID=y`)

## 切换回 EchoEar 开发板

### 方法一:使用默认配置
```bash
cp sdkconfig.defaults sdkconfig
```

### 方法二:使用 menuconfig
```bash
idf.py menuconfig
```
在 `Board Selection` 中选择 `EchoEar Board`

## BSP API 参考

详细的 API 文档请参考:
```
common_components/shizhanpi/README.md
```

## 技术支持

- 硬件文档: [立创商城 ESP32-S3 实战派](https://item.szlcsc.com/)
- BSP 源码: `common_components/shizhanpi/`
- 示例代码: `main/modules/`

## 更新日志

### v0.12.5-dev
- 初始支持立创实战派 ESP32-S3 开发板
- 实现完整的 BSP 驱动:
  - LCD 显示屏 (ST7789)
  - 触摸屏 (FT5x06)
  - 音频编解码 (ES8311 + ES7210)
  - IMU 传感器 (QMI8658)
  - IO 扩展芯片 (PCA9557)
  - SD 卡支持
  - SPIFFS 支持
- 支持通过 Kconfig 选择开发板
