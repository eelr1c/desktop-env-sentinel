# 网络部分学习与验证路线

## 当前阶段：确认 WiFi 与设备 IP

ESP32 和手机连接到同一个 2.4 GHz 网络后，手机才能访问 ESP32。使用 iPhone 个人热点时，需要打开“最大兼容性”。电脑只需通过 USB 烧录和查看日志，不必连接同一热点。

1. 打开 2.4 GHz 热点并启用“最大兼容性”。
2. 用支持数据传输的 Type-C 线连接 ESP32 与电脑。
3. 在 PlatformIO 中执行 Upload，打开 115200 波特率串口监视器。
4. 按键盘 `D` 翻页进入 `NETWORK` 页。

连接成功的串口标志：

```text
[WiFi] Connected: IP=... RSSI=... dBm
```

OLED 应显示 `WiFi: CONNECTED`、局域网 IP 和 RSSI。此时 MQTT 与本地 WebSocket 尚未启动，OLED 显示 `not started` 属于正常状态。

## 下一步关系

- 本地网页：手机与 ESP32 必须处于同一个热点，通过 ESP32 IP 访问。
- MQTT：ESP32 和电脑可以连接不同网络，但双方要连接同一个 Broker。
- WebSocket：本地网页使用 ESP32 自己提供的 WebSocket；远程浏览器使用 MQTT over WebSocket 连接 Broker，两者不是同一条链路。
