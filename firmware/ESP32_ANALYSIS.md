# ESP32 固件工程分析报告 — StackChan Firmware

## 概述

**项目**：M5Stack StackChan 桌面机器人固件  
**芯片**：ESP32-S3 (Xtensa LX7 双核 240MHz)  
**框架**：ESP-IDF v5.5.4  
**存储**：16MB Flash (QIO) + 8MB PSRAM (80MHz)  
**版本**：1.4.3

---

## 1. 系统架构分析

### 1.1 任务布局

| 任务名 | 栈大小 | 核心 | 优先级 | 职责 |
|--------|--------|------|--------|------|
| `main` | 8KB | 0/1 | 1 | 主循环：Mooncake App 调度、看门狗喂食 |
| `stackchan` | 4KB | 1 | 3 | StackChan 机器人更新（20ms周期） |
| `headtouch` | 6KB | 1 | 2 | Si12T 电容触摸手势识别（50ms周期） |
| `imu` | 4KB | 1 | 2 | BMI270 IMU 数据读取与运动检测（100ms周期） |
| `Tm_*` | - | - | - | 定时器服务任务（FreeRTOS 内部） |

**核心绑定策略**：
- 所有实时任务固定到**核心 1**（APP CPU）
- 核心 0（PRO CPU）主要用于 WiFi/BT 协议栈、LWIP 网络栈
- 这种分离确保了 UI 任务不会被网络中断过度抢占

**评价**：任务分配合理。但 `stackchan` 任务与 Mooncake 主循环之间没有明确的优先级分层设计，如果 `Mooncake::update()` 中某个 App 执行耗时操作，会影响机器人更新同步。

### 1.2 内存布局

```
分区表：
  0x9000    NVS        (16KB)
  0xD000    otadata    (8KB)    — OTA 启动信息
  0xF000    phy_init   (4KB)    — WiFi/BT 校准数据
  0x20000   ota_0      (~5MB)   — 主固件槽 A
  0x510000  ota_1      (~5MB)   — 主固件槽 B
  0xA00000  assets     (4MB)    — SPIFFS 资源分区
  0xE00000  coredump   (64KB)   — 崩溃转储
```

**PSRAM 使用**：
```
CONFIG_SPIRAM=y
CONFIG_SPIRAM_SPEED_80M=y
CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL=512   # <512字节从内部RAM分配
CONFIG_SPIRAM_MALLOC_RESERVE_INTERNAL=65536  # 保留64KB内部RAM
```

- PSRAM 用于 LVGL 显示缓冲、BSS 段、大堆分配
- 内部 SRAM 用于 IRAM（中断向量、关键代码）、DMA 缓冲
- 关键配置：`MALLOC_CAP_SPIRAM` 显式分配大块内存（如 JPEG 帧缓冲、IMU 任务栈）

**优化建议**：`CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL=512` 值是合理的——小于 512 字节的分配通常用于控制块和短生命期对象，放在快速内部 RAM 中减少延迟。

### 1.3 看门狗策略

```
CONFIG_ESP_TASK_WDT_TIMEOUT_S = 10
```

- 主循环中每轮 `feedTheDog()`（实质是 `vTaskDelay(1)` + WDT 喂食）
- OTA 更新时没有暂停 WDT——如果 OTA 下载因网络问题阻塞（例如 HTTP 读取阻塞超过 10 秒），会触发任务 WDT 重启
- `ESP_TASK_WDT_TIMEOUT_S = 10` 对正常操作足够，但对 OTA 下载偏短

**建议**：在 OTA 下载期间调用 `esp_task_wdt_delete(NULL)` 暂停 WDT，或增大 WDT 超时到 30 秒。

---

## 2. FreeRTOS 与并发分析

### 2.1 临界区与锁设计

**mutex 使用**：
- `std::mutex` 用于 BLE 数据接收队列、MQTT 消息队列、WebSocket 收发队列
- `LvglLockGuard`（RAII 封装）用于 LVGL API 调用保护
- `_send_mutex` + `_mutex` 在 WebSocketAvatar 中为两个独立互斥锁

**潜在风险**：
- `WebSocketAvatar` 中 `_mutex` 和 `_send_mutex` 没有规定锁定顺序。虽然当前代码路径不嵌套锁定两个 mutex，但未来若改动可能引入死锁
- IMU 任务（核心 1，优先级 2）和 `stackchan` 任务（核心 1，优先级 3）之间存在优先级反转风险。但二者访问的资源不同（IMU 访问 I2C，stackchan 访问 LVGL 和舵机 UART），实际风险低

### 2.2 信号量使用

**事件组（ESP-NOW）**：
```
s_wifi_event_group = xEventGroupCreate();
WIFI_CONNECTED_BIT    = BIT0
WIFI_DISCONNECTED_BIT = BIT1
WIFI_FAIL_BIT         = BIT2
WIFI_STARTED_BIT      = BIT3
```

**评价**：事件组设计合理，但 `WIFI_DISCONNECTED_BIT` 和 `WIFI_FAIL_BIT` 同时置位，导致调用者无法区分"已连接后断开"和"连接过程中根本连不上"两种场景。

---

## 3. 外设驱动分析

### 3.1 舵机控制 (SCS 串行总线)

| 参数 | 值 | 说明 |
|------|-----|------|
| UART | UART_NUM_1 | TX=GPIO6, RX=GPIO7 |
| 波特率 | 1,000,000 bps | SCS 总线标准速率 |
| 舵机 ID 1 | 偏航 (Yaw) | 默认零点=460，角度限制±1280 |
| 舵机 ID 2 | 俯仰 (Pitch) | 默认零点=620，角度限制 30~870 |

**角度映射**：
```
原始值 → 角度：angle = (raw_pos - zero_pos) × 5 × 10 / 16
角度 → 原始值：mapped = zero_pos + angle × 16 / 5 / 10
```
分辨率：约 0.3125° / 步（5/16 步每度）

**堵转保护**：多因素检测——位置停滞（≤1 步变化）+ 电流尖峰（≥80mA 增量或 ≥350mA 绝对值）+ 负载尖峰（≥150 增量或 ≥650 绝对值），连续确认 2 次后触发。这是业界比较成熟的做法，类似于 Dynamixel 的 Stall Detection。

**评价**：堵转检测算法设计得当，但确认采样时间为 50ms × 2 = 100ms，对于高速运动的场景可能来不及响应。建议根据舵机速度动态调整确认采样数。

### 3.2 音频子系统

**编解码芯片**：
- AW88298（扬声器功放）— I2C 地址：默认
- ES7210（麦克风 ADC）— I2C 地址：默认

**I2S 配置**：
| 引脚 | GPIO | 功能 |
|------|------|------|
| MCLK | 0 | 主时钟 |
| WS | 33 | 字选择 |
| BCLK | 34 | 位时钟 |
| DIN | 14 | 数据输入（麦克风） |
| DOUT | 13 | 数据输出（扬声器） |

**采样率**：24kHz 输入/输出，支持音频参考信号回采（`AUDIO_INPUT_REFERENCE = true`）用于 AEC

**语音流水线**：
```
麦克风 → I2S → AFE (噪声抑制) → 唤醒词检测 (WN9) → WebSocket/Opus → 云端
云端 → WebSocket/Opus → I2S → 扬声器
```

**评价**：24kHz 采样率适用于语音通信。需要注意 I2S MCLK 使用 GPIO0（Strapping pin），在启动阶段需确保该引脚电平正确（否则芯片进入下载模式）。

### 3.3 摄像头子系统

**传感器**：GC0308（30 万像素，DVP 接口）

| 引脚 | GPIO | 功能 |
|------|------|------|
| PWDN | NC | 电源关闭（常开） |
| XCLK | NC | 外部晶振输入（20MHz） |
| VSYNC | 46 | 场同步 |
| HREF | 38 | 行参考 |
| PCLK | 45 | 像素时钟 |
| D0-D7 | 39-42,15-16,48,47 | 8 位数据总线 |

**配置**：YUV422, 320×240, 20fps

**评价**：DVP 接口占用大量 GPIO（12 个引脚），这是 ESP32-S3 的限制。如果使用更少的引脚，可以考虑 MIPI CSI 摄像头（如 OV5640 通过 USB 或专用 CSI 接口）。

### 3.4 显示子系统

**显示器**：320×240 TFT（SPI 接口）
**GUI 框架**：LVGL v8.x（内置）

**LVGL 配置**：
```
CONFIG_LV_USE_ASSERT_STYLE=y    // 风格断言
CONFIG_LV_FONT_MONTSERRAT_16/20/24  // 三字号字体
CONFIG_LV_USE_LODEPNG=y         // PNG 解码
CONFIG_LV_USE_QRCODE=y          // 二维码生成
```

**性能优化**：PSRAM 用作 LVGL 显示缓冲（双缓冲或帧缓冲），配合 DMA 传输降低 CPU 占用。

**评价**：LVGL 配置合理，禁用（`=n`）了大量不使用的 widget（keyboard、list、menu 等）以减小固件体积。这是嵌入式 GUI 优化的重要实践。

### 3.5 IMU (BMI270)

- I2C 地址：0x69
- 通过 I2C 总线读取加速度计数据（100ms 周期）
- 振动检测阈值：16.0
- 任务栈：4KB（实际使用约 2KB，含水印）

**评价**：`MotionDetector` 的 `setShakeThreshold(16.0f)` 单位不明确（是 m/s² 还是原始值？），建议在 API 中明确注释或使用带单位的类型（如 `GForce`）。

### 3.6 触摸 (Si12T)

- I2C 地址：SI12T_GND_ADDRESS
- 灵敏度等级：3
- 三通道电容触摸
- **位置计算**：使用加权平均
```
position = (ch0 × (-100) + ch1 × 0 + ch2 × 100) / (ch0 + ch1 + ch2)
```
返回范围 -100 ~ 100

**评价**：三通道触摸位置计算使用固定权重（-100, 0, 100），假设通道是线性排列的。校准依赖性低，但跨设备间位置一致性可能因传感器灵敏度公差而差异。

---

## 4. 通信协议分析

### 4.1 BLE (NimBLE)

**配置**：
```
CONFIG_BT_NIMBLE_ENABLED=y
CONFIG_BT_NIMBLE_MEM_ALLOC_MODE_EXTERNAL=y    // 使用 PSRAM
CONFIG_BT_NIMBLE_HS_FLOW_CTRL=y               // 流控
CONFIG_BT_NIMBLE_ATT_PREFERRED_MTU=512        // MTU
```

**分片协议**：
```
[Magic: AA 55 C3][Version: 1][PacketIdx:2][TotalPkts:2][TotalLen:2][Payload...]
```
- 魔数字段防止普通数据误判为分片
- 支持动态 MTU 自适应（`_recordIncomingWritePayload`）

**GATT 服务**：4 个 write characteristic（motion、avatar、config、rgb）+ 1 个 read characteristic（battery）

**评价**：BLE 实现具有相当工程水准，分片协议设计全面（序列检查、溢出保护、总量校验）。但缺少加密配对（仅 Just Works），在需要安全通信的场景可能需要启用 MITM。

### 4.2 WebSocket

**协议格式**：
```
Binary 帧：[Type(1)][Length(4, Big Endian)][Payload]
Text 帧：JSON 文本协议
```

**数据类型**（部分关键）：
- 0x03 ControlAvatar — JSON 表情控制
- 0x04 ControlMotion — JSON 运动控制
- 0x07 TextMessage — 文本消息
- 0x09-0x0C 通话控制
- 0x12-0x13 视频模式
- 0x14 DanceSequence — 舞蹈序列

**心跳**：每 10 秒检查，超过超时则重连

**安全**：使用 Authorization header 携带 token

**评价**：协议设计简洁高效，4 字节大端长度前缀 + 1 字节类型字段，解析成本低。但缺少消息确认（ACK）机制，丢包不可知。

### 4.3 ESP-NOW

**配置**：
- 信道：1-13（可设置）
- 重试次数：5
- 广播/单播模式
- 发送超时：`portMAX_DELAY`

**使用场景**：同类设备间低延迟通信 + 激光灯控制（GPIO2）

**评价**：ESP-NOW 不适合大块数据传输（单包限制 250 字节），但用于控制指令足够了。注意 `_wifi_init` 中创建了 `esp_netif_create_default_wifi_sta()`，这会与正常的 WiFi STA 模式冲突——ESP-NOW 初始化后不应再启用标准 WiFi 连接。

---

## 5. 启动流程分析

```
app_main()
  ├── mclog 初始化
  ├── HAL::init()
  │   ├── nvs_flash_init() + 错误恢复（擦除重试）
  │   ├── xiaozhi_board_init() — 板级外设初始化（通过 hal_bridge）
  │   ├── xiaozhi_mcp_init() — MCP 服务初始化
  │   ├── head_touch_init() — 触摸手势 → 创建任务
  │   ├── io_expander_init() — IO 扩展器
  │   ├── rtc_init() — 实时时钟
  │   ├── imu_init() — IMU → 创建任务
  │   ├── servo_init() — 舵机 UART + 配置
  │   └── lvgl_init() — 触摸屏 + LVGL
  ├── BootLogo 显示
  ├── 判断是否跳过 Mooncake（直启 AI Agent）
  │   └── 安装所有 App → 主循环
  └── Hal::startXiaozhi()
      ├── StackChan 运动配置
      ├── 通知回调设置
      ├── xTaskCreatePinnedToCore(stackchan_task)
      └── hal_bridge::start_xiaozhi_app()  → 永不返回
```

**关键判断**：
```cpp
const bool skip_mooncake =
    GetHAL().getXiaozhiConfig().startAiAgentOnBoot &&
    GetHAL().getWarmRebootTarget() < 0;
```
如果配置了"启动时直启 AI Agent"且不是 warm reboot，则跳过 Mooncake UI 启动流程，直接进入语音助手模式。这减少了约 30-50KB 的 PSRAM 占用和约 2-3 秒的启动时间。

---

## 6. 资源使用估算

### 6.1 RAM 使用

| 模块 | 估计使用量 | 位置 |
|------|-----------|------|
| LVGL 显示缓冲（双缓冲） | ~150KB | PSRAM |
| LVGL 运行时数据 | ~50KB | PSRAM |
| BLE NimBLE 栈 | ~30KB | PSRAM |
| WiFi 栈 | ~40KB | Internal |
| LWIP + TCP/IP | ~50KB | Internal |
| 音频 DMA 缓冲 | ~16KB | Internal |
| JPEG 帧缓冲（640×480） | ~307KB | PSRAM |
| FreeRTOS 内核 | ~15KB | Internal |
| 任务栈（总计 5 任务） | ~26KB | PSRAM/Internal |
| 其他 + 堆管理开销 | ~50KB | - |
| **合计** | ~734KB | 8MB PSRAM + 512KB SRAM |

**评价**：PSRAM 使用约 600KB（占总 8MB 的 7.5%），内部 SRAM 使用约 150KB（占总 512KB 的 29%）。余量充足。

### 6.2 Flash 使用

- 固件大小（ota_0/ota_1 分区，各约 5MB）：实际编译后估计 ~3-4MB
- SPIFFS 分区（assets）：4MB，主要存放 LVGL 字体、图片、音效

**优化建议**：如果固件大小低于 4MB，可以将 ota 分区缩小，留出更多空间给 SPIFFS 或 coredump。

---

## 7. 功耗分析

当前固件没有显式的低功耗管理：
- 所有任务持续运行（100% CPU 核心 1 被 IMU/触摸/stackchan 轮询）
- WiFi 保持连接
- BLE 持续广播

**改进建议**：

1. **空闲时降低 IMU 采样率**：从 100ms 降低到 500ms，检测到运动后再加速
2. **空闲时减小触摸扫描频率**：从 50ms 降低到 200ms
3. **使用 light sleep**：在无操作 60 秒后（`idleShutdownTimeSeconds` 配置）进入 light sleep，通过触摸或 IMU 唤醒
4. **禁用不必要的 BLE 广播**：连接建立后可停止广播以节省功耗

---

## 8. 潜在编译/构建问题

1. **组件依赖循环**：`main/CMakeLists.txt` 中的 `PRIV_REQUIRES` 声明了大量依赖。需要注意 `ArduinoJson` 和 `esp-now` 是外部组件，构建系统需确保它们已正确拉取（通过 `fetch_repos.py`）

2. **头文件查找路径**：`list(TRANSFORM INCLUDE_DIRS PREPEND ...)` 将相对路径转为绝对路径，但如果在本地有同名子目录，可能导致意外的头文件搜索优先级

3. **OBJ 文件膨胀**：`WHOLE_ARCHIVE` 链接标志可能导致所有 .o 文件都被强制链接，增加固件大小。如果不需要，移除该标志可减小 5-15% 固件体积

---

## 9. 建议改进优先级

| 优先级 | 问题 | 影响 |
|--------|------|------|
| P0 | BLE 裸指针悬垂风险 | 可能导致随机崩溃 |
| P0 | WebSocket 重连 token 不刷新 | 连接失败 |
| P1 | OTA 任务 WDT 超时 | 意外重启 |
| P1 | 网络连接无超时 | 启动卡死 |
| P1 | ESP-NOW 与 WiFi 冲突 | 通信异常 |
| P2 | 默认配置含公网 IP | 开源合规 |
| P2 | 缺少低功耗策略 | 续航短 |
| P3 | mutex 锁定顺序未约定 | 未来死锁风险 |
| P3 | IMU 阈值不可配置 | 灵活性不足 |

---

## 10. 总结

StackChan 固件是一个高质量的 ESP32-S3 嵌入式项目，展现了成熟的嵌入式开发实践：

- **架构**：Mooncake 应用框架 + HAL 层设计，模块化程度高，易于扩展
- **通信**：支持 BLE/WebSocket/ESP-NOW 多种协议，适合 IoT 场景
- **硬件利用**：合理使用 PSRAM，充分利用 ESP32-S3 的双核架构和外设
- **健壮性**：OTA 回滚、NVS 错误恢复、舵机堵转保护等机制完善

主要待改进领域是内存安全（特别是 BLE 回调中的指针生命周期管理）和低功耗策略的缺失。对于产品化部署，建议优先解决 P0 级问题并引入系统级的电源管理。
