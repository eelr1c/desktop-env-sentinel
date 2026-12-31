# 网络部分学习与验证路线

网络部分分成两个独立链路，不要把“网页连接 ESP32”和“网页连接云端 Broker”混在一起。

## 先认识四件事

### 1. WiFi

ESP32 和手机连接到同一个 2.4 GHz 网络后，手机才能访问 ESP32 的本地网页。若使用 iPhone 个人热点，需要在个人热点设置里打开“最大兼容性”。电脑通过 USB 给 ESP32 烧录和看日志，不必连接这个热点。

### 2. 局域网 IP

连接 WiFi 后，路由器会分给 ESP32 一个类似 `172.20.10.8` 的地址。手机在同一个热点下访问这个地址，就能打开 ESP32 自己提供的网页。

### 3. WebSocket：本地实时通道

后续由 ESP32 自己提供网页和 WebSocket。手机浏览器打开 ESP32 的 IP 后，网页与 ESP32 保持一条实时连接：ESP32 推送新数据，手机发送阈值、静音和确认操作。这个链路不经过云端 MQTT Broker。

### 4. MQTT：经过 Broker 的消息系统

可以先把 Broker 理解成消息中转站，把 Topic 理解成不同用途的信箱：

- `telemetry`：ESP32 定期发布温湿度等数据。
- `cmd`：MQTTX 或远程网页发布控制命令。
- `state` 或 `status`：ESP32 发布在线状态、离线状态和命令回执。

ESP32 通常通过普通 MQTT/TCP 连接 Broker。浏览器不能直接使用普通 MQTT/TCP，因此浏览器会使用 MQTT over WebSocket 连接 Broker。两条路在 Broker 内汇合，所以 ESP32 和电脑不需要连接同一个 WiFi：

```text
ESP32 ──手机热点上网── MQTT/TCP ── Broker
                                  │
电脑 MQTTX ──现有网络── MQTT/TCP ──┘
```

之后手机离开热点时，会通过 MQTT over WebSocket 连接同一个 Broker：

```text
手机浏览器 PWA ── MQTT over WebSocket ── Broker
```

之前已经验证过的 `PIO_mqtt_ws_demo` 是这条整体思路。本项目当前先用 MQTTX 验证设备到 Broker 的链路，再实现本地 WebSocket 网页。

## 已完成阶段：确认 WiFi 与设备 IP

1. 打开 2.4 GHz iPhone 个人热点，启用“最大兼容性”。
2. 用支持数据传输的 Type-C 线把 ESP32 接到电脑。设备管理器应出现新的 COM 口，而不是只有蓝牙串口。
3. 在 PlatformIO 中执行 Upload，打开 115200 波特率串口监视器。
4. 按键盘 `D` 翻页三次，从实时页依次经过阈值页和告警页，进入 `NETWORK` 页。

连接成功的串口标志：

```text
[WiFi] Connected: IP=... RSSI=... dBm
```

OLED 应显示 `WiFi: CONNECTED`、IP 和 RSSI。

## 当前阶段的判断边界

- 看到 ESP32 获得 IP，说明 WiFi 成功。
- 看到 IP 但手机打不开网页，属于尚未实现 HTTP 服务，不是 WiFi 失败。

## 当前阶段：在 MQTTX 中接收 ESP32 遥测

ESP32 当前通过带证书校验的 MQTT/TLS 连接公共开发 Broker `broker.emqx.io:8883`，不要求电脑与 ESP32 在同一个 WiFi。当前开发网络阻断了未加密的 1883 端口，因此使用 8883。

### `test_1` 能不能用

`test_1` 是 MQTTX 中保存的客户端配置，不是 ESP32 要连接的服务器。它是你之前为 `broker.emqx.io` 创建的配置；ESP32 不会直接连接 MQTTX。

建议保留 `test_1`，在 MQTTX 新建一个连接：

| 字段 | 填写内容 |
|---|---|
| Name | `desktop-env-sentinel-dev` |
| Host | `broker.emqx.io` |
| Port | `8883` |
| Protocol | `mqtts://` |
| Username / Password | 留空 |
| SSL/TLS | 开启，使用系统 CA 校验证书 |

连接成功后，新建订阅：

```text
learn/desktop-env-sentinel-01a2b1f1/#
```

`#` 表示订阅这个设备主题下的全部消息，包括：

- `.../telemetry`：约每 5 秒一条传感器数据与告警状态。
- `.../status`：保留的在线状态；ESP32 异常掉线后由 Broker 发布离线状态。
- `.../event`：告警进入、解除、确认或静音变化时发布的事件。

当前 SHT30 已接入，遥测中的 `temperature`、`humidity` 为真实读数；`light` 是反相修正后的相对光照百分比。

订阅命令和查看回执的完整格式见 `docs/MQTT_COMMANDS.md`。

公共 Broker 没有隐私保护，只用于开发验证，不发送密码、个人位置等敏感数据。
