# StackChan 固件

> 基于 ESP32-S3 的开源 AI 桌面机器人固件——集成语音交互、表情显示、舵机运动与 IoT 控制的桌面伴侣机器人

[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)
![ESP-IDF v5.5.4](https://img.shields.io/badge/ESP--IDF-v5.5.4-blue)
![Target: ESP32-S3](https://img.shields.io/badge/Target-ESP32--S3-orange)
![Version: 1.4.3](https://img.shields.io/badge/Version-1.4.3-brightgreen)

---

## 项目亮点

- **AI 语音对话**：集成唤醒词检测与云端 AI 对话（小智后端），支持实时语音交互
- **表情机器人**：基于 LVGL 的 320×240 触控屏，支持眨眼、情绪、说话口型等多种动态表情
- **舵机运动控制**：双轴串行总线舵机（偏航+俯仰），支持堵转保护、PWM 模式、动态姿态同步
- **多种连接方式**：WiFi + BLE（NimBLE）双模连接，支持手机 BLE 遥控、WebSocket 远程控制
- **ESP-NOW 控制**：支持同类设备间低延迟无线通信，可扩展激光灯等外设
- **OTA 远程升级**：支持通过云端 OTA 更新固件
- **模块化应用架构**：基于 Mooncake 应用框架，支持 AI Agent、表情展示、设置、跳舞等多个应用切换
- **丰富的硬件外设**：摄像头（GC0308）、音频编解码（AW88298 + ES7210）、触摸屏、RGB 氛围灯、IMU 惯性传感器、RTC 实时时钟

## 硬件要求

| 项目 | 规格 |
|------|------|
| 主控芯片 | **ESP32-S3**（Xtensa LX7 双核 240MHz） |
| PSRAM | 必需（≥8MB，用于音频处理和 LVGL 显示缓冲） |
| Flash | 16MB（QIO 模式） |
| 显示屏 | 320×240 TFT 触摸屏（SPI 接口） |
| 音频 | AW88298 功放 + ES7210 麦克风（I2S，24kHz） |
| 摄像头 | GC0308（DVP 接口，30万像素） |
| 舵机 | SCS 系列串行总线舵机 ×2（偏航+俯仰） |
| 传感器 | BMI270 6 轴 IMU、PCF8563 RTC |
| 通信 | WiFi 2.4GHz + BLE 5.0（NimBLE） |
| 可选 | 激光灯（GPIO2）、RGB LED 氛围灯 |

> 该固件专为 **M5Stack StackChan** 开发板设计，但基于 xiaozhi-esp32 框架也支持数十种其他 ESP32-S3/ESP32-P4/ESP32-C3 开发板。

## 快速开始

### 1. 安装工具链

确保已安装 ESP-IDF v5.5.4：

```bash
git clone -b v5.5.4 --recursive https://github.com/espressif/esp-idf.git
cd esp-idf
./install.sh esp32s3
source ./export.sh
```

### 2. 获取源码与依赖

```bash
git clone <your-repo-url> stack-chan-firmware
cd stack-chan-firmware/firmware

# 拉取外部依赖组件
python3 ./fetch_repos.py
```

### 3. 编译

```bash
idf.py build
```

### 4. 烧录

```bash
idf.py flash
# 或指定端口：idf.py -p /dev/ttyACM0 flash
```

### 5. 查看日志

```bash
idf.py monitor
```

## 项目结构

```
firmware/
├── main/                      # 项目主代码
│   ├── main.cpp               # 入口点
│   ├── CMakeLists.txt          # 主组件构建配置
│   ├── Kconfig.projbuild       # 项目 Kconfig 配置菜单
│   ├── hal/                    # 硬件抽象层
│   │   ├── hal.h / hal.cpp     # 核心 HAL 接口
│   │   ├── board/              # 板级配置（引脚定义）
│   │   ├── drivers/            # 外设驱动（舵机、IMU、RTC、IO 扩展等）
│   │   └── utils/              # 工具（BLE、WiFi、OTA、JPEG 解码等）
│   ├── apps/                   # 应用层（Mooncake 框架）
│   │   ├── app_launcher/       # 启动器/主界面
│   │   ├── app_ai_agent/       # AI 语音助手
│   │   ├── app_avatar/         # 表情机器人展示
│   │   ├── app_dance/          # 舞蹈模式
│   │   ├── app_setup/          # 设置界面
│   │   ├── app_espnow_ctrl/    # ESP-NOW 遥控
│   │   ├── app_app_center/     # 应用中心
│   │   └── common/             # 公共 UI 组件（状态栏、提示、加载页等）
│   ├── stackchan/              # StackChan 核心逻辑
│   │   ├── stackchan.h/.cpp    # 机器人主控制器
│   │   ├── avatar/             # 表情系统（皮肤、装饰器、情绪）
│   │   ├── modifiers/          # 行为修饰器（眨眼、呼吸、说话、跳舞等）
│   │   ├── motion/             # 运动控制（舵机、运动学）
│   │   ├── animation/          # 动画系统
│   │   ├── json/               # JSON 工具
│   │   └── addons/             # 附加组件（Neon 灯带）
│   └── assets/                 # 资源文件（字体、音效、图片）
├── xiaozhi-esp32/              # 小智语音框架（子仓库）
├── components/                 # 外部组件
│   ├── mooncake/               # 应用框架
│   ├── mooncake_log/           # 日志库
│   ├── smooth_ui_toolkit/      # UI 工具包
│   ├── ArduinoJson/            # JSON 解析库
│   └── esp-now/                # ESP-NOW 通信组件
├── managed_components/         # IDF 组件管理器管理的依赖
├── tests/                      # 主机端测试
├── patches/                    # 补丁文件
├── notes/                      # 开发笔记
├── sdkconfig.defaults          # 默认 SDK 配置
├── partitions.csv              # 分区表（双 OTA + SPIFFS）
├── repos.json                  # 依赖仓库清单
├── fetch_repos.py              # 依赖拉取脚本
└── CMakeLists.txt              # 顶层构建配置
```

## 核心功能

### 语音 AI 对话

通过唤醒词（默认内置 WN9 模型）激活语音助手，与云端 AI 服务器进行语音对话。支持自定义唤醒词。

### 表情系统

机器人面部表情系统基于 LVGL 渲染，支持：
- **基础元素**：眼睛（上下眼睑）、嘴巴、面部装饰器
- **情绪表达**：开心、生气、害羞、晕眩、爱心等
- **动态修饰**：眨眼、呼吸动作、说话口型同步
- **皮肤系统**：可更换的皮肤主题

### 舵机运动控制

- 支持 SCS 串行总线舵机（偏航/俯仰双轴）
- 角度映射与零点校准（保存至 NVS）
- 堵转保护（电流/负载检测）
- PWM 模式（旋转模式）
- 自动角度同步与力矩释放

### 连接与控制

- **BLE**：手机 APP 可通过 BLE 控制表情、运动、RGB 灯和配置 WiFi
- **WebSocket**：远程控制表情、运动、查看视频流、发起通话
- **ESP-NOW**：同系列设备间低延迟数据通信

## 配置

通过 `idf.py menuconfig` 可以配置：

- **Board Type**：支持 80+ 种开发板
- **语言**：32 种语言支持
- **唤醒词**：内置/自定义/AFE 模式可选
- **音频处理**：噪声抑制、AEC（声学回声消除）
- **显示风格**：默认/微信风格/表情动画风格
- **WiFi 配网方式**：热点/声波/BluFi
- **自定义服务器地址**：通过 `sdkconfig.defaults.local` 覆盖

```bash
# 创建本地配置覆盖文件
cp sdkconfig.defaults sdkconfig.defaults.local
# 编辑 sdkconfig.defaults.local 修改 CONFIG_STACKCHAN_SERVER_URL 等
```

## 开发指南

### 主机端测试

运动坐标辅助函数可在无硬件的主机端测试：

```bash
cmake -S tests -B build-host-tests
cmake --build build-host-tests
ctest --test-dir build-host-tests --output-on-failure
```

### 调试日志

```bash
idf.py monitor
# 按 Ctrl+] 退出
```

### OTA 确认

固件启动后运行 20 秒无异常会自动确认 OTA 映像有效，回滚机制确保升级安全。

## 适用场景

- **AI 桌面伴侣**：放在桌面上进行语音交互的智能机器人
- **STEM 教育套件**：学习 ESP32-S3 嵌入式开发、机器人控制
- **IoT 原型**：集成多种传感器和通信协议的开发平台
- **二次开发**：基于 Mooncake 框架开发自定义应用

## 依赖组件

| 组件 | 版本 | 用途 |
|------|------|------|
| ESP-IDF | v5.5.4 | 核心框架 |
| Mooncake | v2.3.3 | 应用框架 |
| Mooncake Log | v1.5.0 | 日志系统 |
| Smooth UI Toolkit | v2.12.0 | UI 工具包 |
| ArduinoJson | v7.4.2 | JSON 解析 |
| xiaozhi-esp32 | v2.2.4 | 语音 AI 框架 |
| LVGL | (内置) | 图形显示 |

## License

MIT License - 详见 [LICENSE](LICENSE)
