# Changelog

本项目只给完成编译并达到阶段验证目标的提交创建标签。

## v0.5.0-mqtt-commands - 2026-12-27

### Added

- MQTT over TLS development connection to `broker.emqx.io:8883` with DigiCert root verification
- ESP32 subscription to `.../cmd` and automatic resubscription after reconnect
- Commands: `set_threshold`, `set_mute`, and `ack_alarm`
- Unique `cmd_id` correlation and `event` command results with `ok` and `error`
- Shared command execution path for keypad and MQTT with NVS persistence
- Telemetry fields for all three current thresholds
- Keyboard control changes publish `control_event` messages

### Verified

- MQTT TLS connection and command subscription succeeded
- Successful mute, threshold, alarm, acknowledge, restore, and unmute flow
- Rejected out-of-range threshold, no-active-alarm acknowledgement, and invalid JSON
- Restart restored `lightHigh=66` and `muted=false` from NVS
- Alarm test was executed while muted, so no unintended buzzer output occurred

## v0.4.1-hardware-ui - 2026-12-27

### Fixed

- OLED 实时页控制提示改用更清晰的 3×5 TomThumb 字体并水平居中
- 提示文案固定为 `A<  D>  *Mute  +Ack`，其中 `+` 代表物理 `#` 键
- `*` 字形单独下移 1 像素，其余字符位置保持不变
- 顶部白色标题栏由 10 像素改为 9 像素，第 10 行不再点亮

### Verified

- 用户完成全部本地硬件功能验证，确认无错误
- 用户确认最终 OLED 显示和按键提示无误

## v0.4.0-hardware-loop - 2026-12-27

### Added

- `esp32dev-bringup` 禁蜂鸣器诊断环境，用于安全验证传感器、显示和键盘
- 每个去抖按键的串口日志，以及启动时阈值和静音配置摘要
- 报警请求变化的串口日志，便于区分软件请求与实际蜂鸣器输出

### Fixed

- 根据实际光敏模块 AO 随照度增大而降低的特性，反转 0～100% 相对光照换算

### Verified

- OLED、SHT3x 和 NVS 初始化正常
- SHT30 连续输出约 19～20°C、57%～65% 的相对湿度
- 16 个键盘按键的识别结果全部正确
- 光敏模块随遮挡和照射明显变化，D0 数字指示灯能随强光翻转
- 键盘成功修改并保存阈值，重启后仍保持所保存的值
- 光照告警进入、回差解除、重新进入、确认和静音逻辑通过
- 正式固件驱动下实际听到蜂鸣器鸣响，A、# 确认后停止
- 首次上电后断开 Type-C 再重启，NVS 配置和传感器读取保持正常

### Note

- 本轮现场测试时公共 MQTT Broker 出现连接超时，属于网络链路问题，不影响本轮硬件闭环结论；网络恢复将在后续阶段继续验证

## v0.3.0-mqtt-telemetry - 2026-12-26

### Added

- 独立的 MQTT 后台任务、指数退避和自动重连
- MQTT 遥测、告警事件、retained 在线状态和 LWT 离线状态
- OLED 网络页显示 MQTT 连接状态

### Verified

- ESP32 成功连接 `test.mosquitto.org:1883`
- 电脑端独立订阅收到约每 5 秒一条的遥测
- 连续运行超过 56 秒保持连接
- 复位时观察到在线、LWT 离线、重新上线和遥测恢复

## v0.2.0-wifi - 2026-12-26

### Added

- 非阻塞 WiFi 连接、15 秒单次超时和 5～30 秒指数退避
- 断线自动重连且不阻塞采样、显示、键盘和本地报警
- OLED 网络页显示 WiFi 状态、IP 和 RSSI

### Verified

- ESP32 连接 2.4 GHz 手机热点，获得局域网 IPv4 地址
- 串口和 OLED 均能观察连接状态

## v0.1.0-local-core - 2026-12-26

### Added

- SSD1306 OLED 与 SHT3x 驱动
- 光敏模块 ADC1 相对光照采样
- 4×4 矩阵键盘扫描、去抖和阈值输入
- 温度、湿度和光照上限报警及回差退出
- 告警确认、全局静音和 S8050 蜂鸣器驱动
- NVS 配置持久化

### Verified

- PlatformIO 编译通过
- USB 烧录成功
- OLED 启动页显示 OLED 与 NVS 正常；未接 SHT30 时明确显示传感器无效
