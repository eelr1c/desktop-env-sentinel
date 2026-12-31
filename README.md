# Desktop Environment Sentinel

桌面环境哨兵：ESP32 联网环境监测与告警终端。固件当前先实现断网也能独立运行的本地闭环，随后在同一工程内加入本地网页/WebSocket 和 MQTT。

## 开发与烧录软件

本项目使用 **VS Code + PlatformIO IDE Extension**，固件框架为 Arduino-ESP32。

- 工程文件：`platformio.ini`
- 板型：`esp32dev`；实物为 ESP32-WROOM-32、背面丝印 `ESP32 DEVKIT_C` 的 30 针开发板
- 入口：`src/main.cpp`
- 原因：Arduino-ESP32 框架要求 C++ 的 `setup()` / `loop()` 入口；各业务功能已拆成独立 C++ 模块
- 串口波特率：115200

PlatformIO 已安装在本机，即使命令行未配置 `pio` 别名，也可以直接使用：

```powershell
C:\Users\Elric\.platformio\penv\Scripts\platformio.exe run
C:\Users\Elric\.platformio\penv\Scripts\platformio.exe run --target upload
C:\Users\Elric\.platformio\penv\Scripts\platformio.exe device monitor --baud 115200
```

只进行传感器、OLED 和键盘诊断时，使用强制关闭蜂鸣器输出的环境：

```powershell
C:\Users\Elric\.platformio\penv\Scripts\platformio.exe run -e esp32dev-bringup --target upload
```

也可以将本目录作为文件夹在 VS Code 中打开，再使用底部 PlatformIO 的 Build、Upload、Monitor 按钮。

## 当前已实现

- SHT3x 周期读取温度与湿度，读取失败时保留明确的无效状态
- GPIO34 光照 AO 相对百分比采样；根据模块 AO 随照度增大而降低的特性反相换算为 0～100%
- OLED 实时数据、阈值设置、告警状态和网络状态四个页面
- 4×4 矩阵键盘非阻塞逐列扫描、25 ms 去抖和单次按下事件
- 温度、湿度和光照上限报警，各自使用回差退出
- GPIO17 经 S8050 驱动蜂鸣器；报警确认或全局静音后停止鸣响
- 新告警进入时自动取消旧确认，必须重新确认
- 阈值和静音状态存入 ESP32 NVS
- 采样、显示和键盘循环不依赖长阻塞延时
- WiFi 非阻塞连接、15 秒单次超时、5～30 秒指数退避和断线自动重连
- OLED 网络页显示 WiFi 状态、局域网 IP、RSSI，并为 MQTT 和本地 WebSocket 保留状态位置
- MQTT 后台任务约每 5 秒发布温湿度、光照、告警、RSSI 和 uptime
- retained 在线状态、LWT 离线状态，以及告警状态变化事件
- MQTT over TLS 证书校验、`cmd` 订阅和断线后的自动重新订阅
- `set_threshold`、`set_mute`、`ack_alarm` 命令及带 `cmd_id` 的统一执行回执
- 串口打印每个去抖按键、阈值和静音配置；蜂鸣器诊断环境可强制保持关闭

## 键盘操作

默认按键排列：

```text
1  2  3  A
4  5  6  B
7  8  9  C
*  0  #  D
```

- `A` / `D`：上一页 / 下一页
- 实时数据和告警页：`*` 切换静音，`#` 确认当前告警
- 阈值页：`B` 选择下一项，数字键输入，`*` 删除一位，`#` 保存，`C` 取消输入
- 阈值页当前按整数输入；网页接入后可在同一配置结构中保存小数阈值

## 默认阈值

以下只是首次启动的工程默认值，应在烧录后通过键盘或网页按实际环境设置：

- 温度上限：35°C，回差 1°C
- 湿度上限：80%，回差 5%
- 光照上限：85%，回差 10%

## 目录结构

```text
desktop-env-sentinel/
├── platformio.ini
├── include/
│   ├── app_config.h
│   ├── app_config.example.h
│   ├── app_types.h
│   ├── board_pins.h
│   ├── control_types.h
│   └── net_certs.h
├── src/
│   ├── main.cpp
│   ├── config_store.*
│   ├── mqtt_service.*
│   ├── network_service.*
│   ├── sensor_service.*
│   ├── display_service.*
│   ├── keypad_service.*
│   └── alarm_controller.*
└── docs/
    ├── NETWORK_GUIDE.md
    ├── MQTT_COMMANDS.md
    └── WIRING.md
```

## 下一步

1. 实现 NTP/uptime 时间服务和校时状态。
2. 实现 ESP32 本地 HTTP 页面和 WebSocket 实时控制。
3. 依次完成趋势、恢复、远程 PWA、安全网络和最终演示交付。

WiFi 和后续 MQTT 配置放在 `include/app_config.local.h`，该文件已被 `.gitignore` 忽略。新电脑可从 `include/app_config.example.h` 复制后填写。


