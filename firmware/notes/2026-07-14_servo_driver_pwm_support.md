# 舵机驱动：新增 PWM 支持 + Kconfig 编译选项切换

**日期**：2026-07-14

**作者**：项目笔录

---

## 背景

原固件仅支持飞特（Feetech）SCS 系列串行总线舵机（通过 UART 半双工通信）。实际硬件更换为 SG90/MG90 标准 50Hz PWM 舵机后，原有的 `ScsServo` 驱动无法使用——PWM 舵机与串行舵机的物理接口和协议完全不同。

## 改动内容

### 新增文件

| 文件 | 说明 |
|------|------|
| `main/hal/drivers/PwmServo/PwmServo.h` | PWM 舵机驱动类声明 |
| `main/hal/drivers/PwmServo/PwmServo.cpp` | PWM 舵机驱动实现 |

### 修改文件

| 文件 | 改动 |
|------|------|
| `main/hal/hal_servo.cpp` | 重写为条件编译，根据 `CONFIG_SERVO_TYPE` 编译对应驱动 |
| `main/Kconfig.projbuild` | 末尾追加 `Servo Configuration` 菜单 + `SERVO_TYPE` 选择 |
| `sdkconfig.defaults` | 添加 `CONFIG_SERVO_TYPE_PWM=y` 作为默认值 |

### 未修改文件

- `main/CMakeLists.txt` — `GLOB_RECURSE hal/*.cpp` 会自动包含新增的 `PwmServo.cpp`，无需调整

## PwmServo 驱动设计要点

- 使用 ESP32-S3 **LEDC 硬件 PWM**，14 位分辨率（16383 级），50Hz 标准伺服频率
- 继承现有的 `Servo` 基类，`moveWithSpeed()`、`moveWithSpringParams()` 等动画 API 完全兼容
- 零点校准保存到 NVS（namespace `servo`，key `pwm_zero_offset_0`/`pwm_zero_offset_1`）
- 力矩控制通过置零/恢复 PWM 信号实现
- 由于 PWM 舵机无电流/负载反馈，**堵转保护只能依赖软件侧的弹簧动画超时释放**，无法像 SCS 舵机那样检测电流尖峰

## 引脚分配

| 舵机 | GPIO | LEDC 通道 | 角度范围 | 脉宽范围 |
|------|------|-----------|---------|---------|
| Yaw（偏航/左右） | GPIO21 | CH1 | -90° ~ +90° | 500~2500μs |
| Pitch（俯仰/上下） | GPIO22 | CH2 | 30° ~ 90° | 500~2500μs |

两个 GPIO 在 M5Stack CoreS3 上原均空闲。

## 切换方式

两种方法二选一：

- **图形菜单**：`idf.py menuconfig` → `Servo Configuration` → `Servo type`
- **直接改配置文件**：在 `sdkconfig.defaults`（或 `sdkconfig`）中设置：
  - `CONFIG_SERVO_TYPE_PWM=y` → PWM 舵机（SG90/MG90）
  - `CONFIG_SERVO_TYPE_SCSCL=y` → 串行总线舵机（飞特 SCS）

## Kconfig 菜单定义

新增的菜单结构位于 `main/Kconfig.projbuild` 末尾：

```
menu "Servo Configuration"
choice SERVO_TYPE
    config SERVO_TYPE_SCSCL  — "SCS serial bus servo"
    config SERVO_TYPE_PWM    — "Standard PWM servo (SG90, MG90, etc.)"
endchoice
endmenu
```

## 使用建议

- **PWM 模式**：SG90/MG90 堵转电流可达 700mA-1A，注意板载 AXP2101 LDO 输出限流；
  建议在设置 App 中适当降低 idle motion 的幅度和频率，减少舵机频繁运动。
- **SCSCL 模式**：需确保飞特舵机通过单总线正确连接至 UART1（GPIO6/GPIO7，1Mbps）。

## 验证状态

- [ ] 代码编译通过（`idf.py build`）
- [ ] PWM 模式下舵机运动测试
- [ ] SCSCL 模式下回归测试
