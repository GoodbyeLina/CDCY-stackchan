# StackChan 技术文档

## 一、项目概述

StackChan 是一个基于 ESP32-S3 的开源 AI 桌面机器人项目。本项目包含以下主要部分：

| 模块 | 路径 | 技术栈 | 说明 |
|------|------|--------|------|
| 固件 | `firmware/` | ESP-IDF v5.5.4, C++20, LVGL 9.x | ESP32-S3 固件，主控程序 |
| 移动端 | `app/` | Flutter (Dart) | iOS/Android 控制端应用 |
| 后端 | `server/` | Go (GoFrame) | 设备管理/用户/应用商店/舞蹈/AI 对话等 API 服务 |
| 遥控器 | `remote/` | ESP-IDF | ESP-NOW 遥控器固件 |
| 文档 | `doc/` | Markdown | 技术文档 |

## 二、固件架构 (firmware/)

### 2.1 硬件平台

- **主控**: ESP32-S3 (Xtensa LX7 双核 240MHz)
- **PSRAM**: 8MB (80MHz QUAD)
- **Flash**: 16MB (QIO)
- **显示屏**: ILI9342 320×240 TFT 触摸屏 (SPI, 40MHz)
- **音频**: AW88298 功放 + ES7210 麦克风 (I2S, 24kHz)
- **摄像头**: GC0308 (DVP, 320×240, 20fps)
- **IMU**: BMI270 (6 轴)
- **RTC**: PCF8563
- **触摸**: FT6336 电容触摸 (I2C)
- **舵机**: SG90/MG90 标准 PWM 舵机 ×2（当前配置）

### 2.2 软件架构

```
app_main()
├── Mooncake 应用框架
│   ├── AppLauncher      — 启动器/主界面
│   ├── AppAiAgent       — AI 语音助手
│   ├── AppAvatar        — 表情机器人展示
│   ├── AppDance         — 舞蹈模式
│   ├── AppSetup         — 设置界面
│   ├── AppEspnowControl — ESP-NOW 遥控
│   ├── AppAppCenter     — 应用中心
│   └── AppEzdata        — EzData 数据服务
├── Xiaozhi AI 助手
│   ├── 唤醒词检测 (WN9)
│   ├── WebSocket/MQTT 通信
│   └── 语音对话
└── HAL 硬件抽象层
    ├── 显示 (LVGL)
    ├── 音频 (I2S)
    ├── 舵机控制
    ├── IMU
    ├── 触摸
    └── 通信 (WiFi/BLE/ESP-NOW)
```

### 2.3 通信方式

| 方式 | 用途 |
|------|------|
| **WiFi + MQTT** | 与小智云服务器通信（语音对话、设备管理） |
| **WebSocket** | 远程控制表情、运动、视频流、通话 |
| **BLE (NimBLE)** | 手机 APP 控制表情/运动/配置 |
| **ESP-NOW** | 同类设备间低延迟通信 |
| **EzData (MQTT)** | 数据同步与 IoT 控制 |

### 2.4 舵机驱动（PWM Servo Driver）

当前使用标准 50Hz PWM 舵机（SG90/MG90），通过 ESP32-S3 的 LEDC 硬件 PWM 驱动。

**引脚分配**:

| 舵机 | 功能 | GPIO | LEDC 通道 | 角度范围 | 脉宽范围 |
|------|------|------|-----------|---------|---------|
| 舵机1 | 偏航（左右） | GPIO6 | CH0 | -90° ~ +90° | 500 ~ 2500μs |
| 舵机2 | 俯仰（上下） | GPIO7 | CH1 | 30° ~ 90° | 500 ~ 2500μs |

> 注：不同的舵机类型通过 `idf.py menuconfig` → `Servo Configuration` → `Servo type` 切换。
> - `SERVO_TYPE_PWM`: 标准 PWM 舵机（当前默认）
> - `SERVO_TYPE_SCSCL`: 飞特 SCS 串行总线舵机

### 2.5 舵机驱动架构

```
Servo (基类, servo.h)
├── 弹簧动画系统 (moveWithSpeed / moveWithSpringParams)
├── 力矩自动释放
├── 自动角度同步
└── 具体实现
    ├── ScsServo — UART 串行总线舵机 (飞特 SCS 系列)
    │   ├── 堵转保护 (电流/负载检测)
    │   ├── 位置反馈读取
    │   └── PWM 模式切换
    └── PwmServo — 标准 PWM 舵机 (SG90/MG90 等)
        ├── LEDC 硬件 PWM 输出
        ├── 零点校准 (NVS)
        └── 无条件限制（无反馈信号）
```

### 2.6 环境搭建与编译

**工具链**:
```bash
# ESP-IDF v5.5.4
git clone -b v5.5.4 --recursive https://github.com/espressif/esp-idf.git
cd esp-idf
./install.sh esp32s3
source ./export.sh
```

**编译烧录**:
```bash
cd firmware
python3 ./fetch_repos.py    # 拉取外部依赖
idf.py menuconfig            # 配置（板型、舵机类型、语言等）
idf.py build
idf.py -p COM17 flash
idf.py monitor               # 查看串口日志
```

### 2.7 分区表

| 分区 | 偏移 | 大小 | 用途 |
|------|------|------|------|
| nvs | 0x9000 | 16KB | 配置存储 |
| otadata | 0xD000 | 8KB | OTA 信息 |
| phy_init | 0xF000 | 4KB | RF 校准 |
| ota_0 | 0x20000 | ~5MB | 固件槽 A |
| ota_1 | 0x510000 | ~5MB | 固件槽 B |
| assets | 0xA00000 | 4MB | SPIFFS 资源 |
| coredump | 0xE00000 | 64KB | 崩溃转储 |

### 2.8 关键 SDK 配置

```
CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ=240
CONFIG_SPIRAM=y
CONFIG_SPIRAM_SPEED_80M=y
CONFIG_SPIRAM_USE_MALLOC=y
CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL=512
CONFIG_ESP_TASK_WDT_TIMEOUT_S=10
CONFIG_LV_COLOR_DEPTH_16=y
CONFIG_LV_DEF_REFR_PERIOD=33
CONFIG_BT_NIMBLE_ENABLED=y
```

## 三、版本记录

| 日期 | 版本 | 改动内容 |
|------|------|---------|
| 2026-07-14 | v1.0 | 初始代码基线 |
| 2026-07-14 | v1.1 | 新增 PWM 舵机驱动，Kconfig 编译选项切换，引脚配置为 GPIO6/GPIO7 |

## 四、版本控制

- 远程仓库: `https://github.com/GoodbyeLina/CDCY-stackchan.git`
- 默认分支: `main`
- 保存进度脚本: `scripts/save_progress.sh "改动说明"`

## 五、开发笔记索引

工程笔记位于 `firmware/notes/` 目录下:

| 文件 | 日期 | 内容 |
|------|------|------|
| `BUILD_TROUBLESHOOTING.md` | - | 编译问题汇总与解决 |
| `2026-07-14_servo_driver_pwm_support.md` | 2026-07-14 | PWM 舵机驱动实现记录 |
| `2026-07-14_git_setup_github.md` | 2026-07-14 | Git 版本控制配置记录 |
| `CODE_REVIEW.md` | 2026-07-14 | 代码审查报告 |
| `ESP32_ANALYSIS.md` | 2026-07-14 | ESP32 固件工程分析 |
