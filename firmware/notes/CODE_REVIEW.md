## 📋 代码审查报告 — firmware 项目

**审查范围**：`main/` 目录下的所有核心源文件（HAL 层、应用层、StackChan 核心逻辑、运动控制）

---

### 📊 总体评分：7.5/10

架构设计良好，模块化清晰，但在内存安全、错误处理一致性和部分设计细节上有改进空间。

---

### 🔴 严重问题（必须修复）

#### 1. [hal_ws_avatar.cpp:327] JPEG 数据可能内存泄漏
```cpp
uint8_t* jpeg_data = (uint8_t*)heap_caps_malloc(jpeg_len, MALLOC_CAP_8BIT);
```
如果 `jpeg_dec::decode_to_lvgl` 返回 `nullptr`，`jpeg_data` 已经被释放，但如果转换成功，`heap_caps_free(jpeg_data)` 后 `image` 是共享指针，生命周期管理没问题。但**关键问题**：`heap_caps_malloc` 失败时直接 `break`，没有 fallback 处理。在内存紧张的嵌入式环境中，应考虑 fallback 到普通堆分配 (`malloc`)。

💡 **修复建议**：使用 `heap_caps_malloc` 失败后尝试 `malloc`，或者使用 `calloc` 确保初始化为零。

#### 2. [hal_ble.cpp:38-94] BLE 分片发送缺少重试机制
`_sendFragmentedNotify` 函数中，如果任意一个分片发送失败，整个发送立即中止且不重试。在 BLE 通信质量不佳时，JSON 数据包（如 avatar 控制命令）可能部分丢失，导致对端收到不完整的数据。

💡 **修复建议**：在分片发送循环中加入 1-2 次重试机制，或至少记录失败的序号以便上层处理。

#### 3. [hal_servo.cpp:287-313] 堵转保护可能导致死循环
当 servo 检测到堵转时，`handle_stall` 会调用 `stop_motion_at_angle(angle)` 并在同一位置重新 `WritePos`。如果舵机因机械卡死完全无法移动，这个循环逻辑可能不断触发堵转检测—重写—再检测，造成 CPU 空转和总线压力。

💡 **修复建议**：堵转触发后应引入冷却时间（如 500ms），期间不发送新位置指令，仅保持当前力矩。

#### 4. [hal_ws_avatar.cpp:98-143] WebSocket 重连时 token 没有重新生成
`connect()` 方法销毁旧 `_websocket` 实例后重新连接，但**没有重新生成 auth token**。如果 token 有过期机制（如 JWT），重连时使用旧 token 将导致鉴权失败。

💡 **修复建议**：每次重连前调用 `secret_logic::generate_auth_token()` 刷新 token。

---

### 🟡 建议改进（推荐修复）

#### 5. [hal_ota.cpp:18-76] OTA 失败后直接重启，缺少日志持久化
```cpp
onLog("Firmware upgrade failed, rebooting...");
vTaskDelay(pdMS_TO_TICKS(5000));
reboot();
```
OTA 失败后 5 秒重启，但错误信息仅通过回调函数输出，重启后丢失。在需要排查批量部署问题的场景下，应保留错误码到 NVS。

💡 **改进建议**：将 OTA 错误码写入 NVS，重启后可以读取并上报给服务器或显示在屏幕上。

#### 6. [hal_network.cpp:47-120] 网络连接采用忙等待轮询
```cpp
while (!network_connected) {
    GetHAL().delay(500);
}
```
这种忙等待阻塞了 UI 任务和其他初始化流程。虽然 ESP-IDF 环境中有多任务调度，但这种阻塞式等待在网络异常（如长时间搜不到 WiFi）时会拖慢整体启动流程。

💡 **改进建议**：改为超时机制（如 30 秒超时后进入 WiFi 配网模式），或使用信号量/事件组异步通知。

#### 7. [hal_imu.cpp:17-39] IMU 任务中 `MotionDetector` 使用裸指针
```cpp
auto motion_detector = std::make_unique<MotionDetector>();
```
这是一个局部 `unique_ptr`，在任务函数栈上有效，但如果任务因为异常退出，资源释放没有问题。更好的做法是**允许调整阈值**而不需要重新编译。

💡 **改进建议**：`setShakeThreshold` 值改为可从 Kconfig 配置，或从 NVS 读取。

#### 8. [hal_head_touch.cpp:131-143] 触摸采样频率固定为 50ms
手势识别的性能高度依赖采样频率。50ms 采样意味着 20Hz 的刷新率，对于快速滑动（<100ms）可能漏检。

💡 **改进建议**：将采样间隔设为可配置参数，或根据 Si12T 的数据就绪引脚使用中断驱动。

#### 9. [hal_espnow.cpp:57-90] ESP-NOW WiFi 初始化使用了过时模式
```
ESP_ERROR_CHECK(esp_wifi_set_promiscuous(true));
ESP_ERROR_CHECK(esp_wifi_set_channel(channel, WIFI_SECOND_CHAN_NONE));
ESP_ERROR_CHECK(esp_wifi_set_promiscuous(false));
```
进入混杂模式强制锁定信道后再退出，这是解决某些 WiFi 驱动问题的 "hack"。但会短暂影响同设备上其他 WiFi 连接的稳定性。

💡 **改进建议**：如果使用的是 ESP-IDF v5.5.4，测试 `esp_wifi_set_channel` 在 STA 模式下是否已可直接调用，无需先进入混杂模式。

#### 10. [app_avatar.cpp:93-109] BLE 数据回调中使用了裸指针缓存
```cpp
_ble_avatar_data.data_ptr = (char*)data;   // 直接保存指针
```
BLE 回调中传入的 `data` 指针在回调返回后可能失效（具体取决于 NimBLE 栈的实现）。虽然当前 `_cachePayload` 做了 `std::string` 拷贝，但在 `_handle_ble_motion_write` → `emit` → AppAvatar 回调的路径中，存在指针悬垂的风险。

💡 **改进建议**：在回调中立即拷贝数据到 `std::string`，不要仅保存指针等待 `onRunning` 中处理。

#### 11. [hal_ezdata.cpp:156-210] 设备注册使用 HTTP + MAC 地址作为身份标识
MAC 地址作为设备标识通过明文 HTTP 传输，存在隐私泄露风险。`ezdata2.m5stack.com` 使用 HTTPS 可以缓解传输安全问题，但 MAC 作为持久标识应谨慎处理。

💡 **改进建议**：确认生产环境中已强制使用 HTTPS；考虑使用设备证书替代 MAC 作为身份凭证。

#### 12. [hal_app_center.cpp:16-19] 服务器 URL 硬编码
```cpp
return secret_logic::get_server_url() + "/stackChan/apps";
```
服务器 URL 通过 `get_server_url()` 获取，这个函数最终来自 Kconfig 的 `CONFIG_STACKCHAN_SERVER_URL`，默认是硬编码 IP。虽然支持 `sdkconfig.defaults.local` 覆盖，但默认值的 IP 地址 `47.113.125.164` 不应出现在开源仓库中。

💡 **改进建议**：将默认 URL 改为占位符（如 `http://localhost:12800`），并强调用户需要自行配置。

#### 13. [main.cpp:44-53] 主循环缺少看门狗喂食超时保护
```cpp
while (1) {
    GetHAL().feedTheDog();
    GetHAL().updateHeapStatusLog();
    GetMooncake().update();
    ...
}
```
主循环中 `feedTheDog()` 在每个迭代调用，但如果某个 App 的 `update()` 阻塞超过 10 秒（WDT 超时），看门狗会触发重启。这在 OTA 下载或网络操作中可能出现。

💡 **改进建议**：长时间操作前应暂停看门狗（`esp_task_wdt_delete`），操作完成后再恢复。

#### 14. [hal_ws_avatar.cpp:433-436] `send_mutex` 和 `_mutex` 作为成员变量但未初始化顺序保证
两个 `std::mutex` 成员在 `WebSocketAvatar` 类中的定义顺序是 `_mutex` 先于 `_send_mutex`，但代码中没有死锁预防机制。如果某个场景同时锁住了两个 mutex（例如处理 incoming 数据的线程和发送数据的线程），可能因锁定顺序不一致导致死锁。

💡 **改进建议**：明确约定锁定顺序（如总是先 `_mutex` 后 `_send_mutex`），或使用 `std::scoped_lock` 同时锁定两者。

---

### 🟢 亮点

#### 1. 架构设计优秀
- **Mooncake 应用框架** 提供了清晰的 App 生命周期（onCreate/onOpen/onRunning/onClose），使得各功能模块高度解耦。
- **HAL 层分离**：硬件抽象层设计良好，`hal_bridge` 模式允许轻松切换不同开发板。
- **Modifier + Decorator 模式**：使用对象池管理 Behavior Modifier 和 Decorator，设计灵活。

#### 2. 堵转保护机制实现精巧
`ScsServo::update_stall_protection` 使用了多因素判断（位置停滞 + 电流尖峰 + 负载尖峰）来确认堵转，并有 `kStallConfirmSamples` 确认次数防止误触发。同时能动态调整运动范围限制，防止重复撞墙。

#### 3. BLE 分片协议设计完整
`BleFragmentAssembler` 实现了完整的分片/重组协议：魔数字段校验、分片序号管理、总量校验、超长保护、首包可重传。对于 MTU 受限的 BLE 环境是必要且健壮的设计。

#### 4. 良好的错误恢复机制
- ESP-NOW 模块中 WiFi 断开自动重连
- WebSocket 5 秒重连
- OTA 失败后自动重启回滚
- NVS 初始化失败自动擦除重试

#### 5. 代码风格统一且现代
- 使用 C++17/20 特性（`std::string_view`、`std::unique_ptr`、`std::optional` 模式）
- 统一使用 `mclog` 日志框架，格式化输出
- Doxygen 风格的注释覆盖率良好
- 使用 RAII（`LvglLockGuard`）保证锁安全

#### 6. 分区表与 OTA 设计合理
双 OTA 分区 + SPIFFS 资源分区 + coredump 分区设计，支持安全 OTA 回滚。`_confirm_ota_image_if_stable` 20 秒延迟确认机制防止更新后立即崩溃导致设备变砖。

---

### 📝 总结

这是一个架构优秀、代码规范的 ESP32-S3 嵌入式项目。整体设计体现了丰富的嵌入式开发经验：

**做得好的**：模块化应用架构、HAL 抽象层、多因素堵转保护、BLE 分片协议、OTA 回滚安全机制。

**需要关注的**：内存安全方面（裸指针缓存、malloc 失败处理）、错误处理一致性（OTA 日志持久化、网络超时）、以及少量配置项应该从 NVS 而非编译时硬编码。

**建议优先级**：
1. 🔴 修复 BLE 回调中的裸指针悬垂问题（第 10 条）
2. 🔴 WebSocket 重连时刷新 token（第 4 条）
3. 🟡 网络连接增加超时机制（第 6 条）
4. 🟡 移除默认配置中的公网 IP 地址（第 12 条）

总体来说，代码质量处于中上水平，适合作为 ESP-IDF 项目参考。
