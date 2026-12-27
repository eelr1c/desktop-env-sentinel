# Changelog

本项目只给完成编译并达到阶段验证目标的提交创建标签。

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
