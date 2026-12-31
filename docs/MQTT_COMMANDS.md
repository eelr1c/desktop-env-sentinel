# MQTT 命令与 JSON 协议

## 开发 Broker

当前开发网络阻断 TCP 1883，项目使用 MQTT/TLS：

```text
broker.emqx.io:8883
```

ESP32 使用 DigiCert Global Root G2 校验服务器证书。公共 Broker 没有账号隔离，只用于开发验证，不能发送敏感数据。

本期设备主题：

```text
learn/desktop-env-sentinel-01a2b1f1/
```

## Topic 分工

| Topic | 方向 | 说明 |
|---|---|---|
| `.../telemetry` | ESP32 → MQTT 客户端 | 约每 5 秒发布传感器、告警、阈值和 uptime |
| `.../event` | ESP32 → MQTT 客户端 | 告警事件、命令回执和本地控制事件 |
| `.../status` | ESP32 → Broker | retained 在线状态；LWT 发布离线状态 |
| `.../cmd` | MQTT 客户端 → ESP32 | 阈值、静音和告警确认命令 |

## 命令格式

每条命令必须包含非空字符串 `cmd_id`，最大 39 字节。ESP32 在回执中原样返回该值。

### 修改阈值

```json
{
  "cmd_id": "threshold-001",
  "cmd": "set_threshold",
  "field": "light",
  "value": 66
}
```

`field` 只能是：

| 字段 | 含义 | 范围 |
|---|---|---|
| `temperature` | 温度上限，°C | 0～80 |
| `humidity` | 湿度上限，% | 1～100 |
| `light` | 相对光照上限，% | 1～100 |

### 开启或关闭静音

```json
{"cmd_id":"mute-001","cmd":"set_mute","value":true}
```

`value` 必须是 JSON 布尔值。静音状态保存到 NVS。

### 确认当前告警

```json
{"cmd_id":"ack-001","cmd":"ack_alarm"}
```

只有当前存在活动告警时返回 `ok:true`；没有活动告警时返回 `no_active_alarm`。

## 命令回执

ESP32 处理后向 `.../event` 发布与命令匹配的结果：

```json
{
  "device": "env-sentinel-01a2b1f1",
  "time": 32,
  "type": "command_result",
  "cmd_id": "threshold-001",
  "cmd": "set_threshold",
  "source": "mqtt",
  "ok": true,
  "field": "light",
  "value": 66,
  "alarm": false,
  "alarmAck": false,
  "muted": false,
  "temperatureHigh": 35,
  "humidityHigh": 80,
  "lightHigh": 66,
  "uptime": 32
}
```

失败示例：

```json
{
  "type": "command_result",
  "cmd_id": "bad-001",
  "cmd": "set_threshold",
  "ok": false,
  "error": "threshold_out_of_range"
}
```

当前错误代码：

- `empty_payload`
- `payload_too_large`
- `invalid_json`
- `missing_cmd_id`
- `cmd_id_too_long`
- `missing_command`
- `command_too_long`
- `invalid_field`
- `invalid_value`
- `unsupported_command`
- `threshold_out_of_range`
- `no_active_alarm`
- `nvs_save_failed`

## 本地控制事件

键盘修改阈值、静音或确认告警时走同一套命令处理函数，并向 `.../event` 发布 `type:"control_event"`、`source:"keypad"`。本地事件没有远程命令 ID，但会带成功状态、错误和最新设备状态。

## 遥测新增字段

`telemetry` 除原字段外，现在包含：

```json
{
  "temperatureHigh": 35,
  "humidityHigh": 80,
  "lightHigh": 66
}
```

