# 版本与阶段标签

项目始终只维护一份本地 Git 仓库。GitHub 是公开主仓库，Gitee 是私有备份镜像；两个平台收到相同的提交、分支和标签。

## 已完成标签

| 标签 | 阶段目标 | 验证结果 |
|---|---|---|
| `v0.1.0-local-core` | 本地监测与报警代码框架 | 可编译烧录；OLED、键盘、报警、确认/静音和 NVS 逻辑完成 |
| `v0.2.0-wifi` | WiFi 联网基础 | 热点接入、IP 显示、断线重连不阻塞本地功能 |
| `v0.3.0-mqtt-telemetry` | MQTT 遥测与在线状态 | 5 秒遥测、retained 状态、LWT 和重连经过验证 |
| `v0.4.0-hardware-loop` | 接齐并验证本地硬件 | OLED、SHT30、16 键、光敏、回差、实际蜂鸣器、确认、静音和 NVS 全部实测 |
| `v0.4.1-hardware-ui` | 硬件闭环显示细化 | OLED 控制提示、符号字形、底部 `*` 位置和标题栏像素由用户复核通过 |

## 后续计划标签

| 计划标签 | 工作内容 | 进入条件 |
|---|---|---|
| `v0.5.0-mqtt-commands` | MQTT `cmd`、`set_threshold`、`set_mute`、`ack_alarm`、统一命令核心、`cmd_id` 回执 | MQTTX 命令可执行，OLED/串口/NVS 改变并收到 `ok:true` 回执 |
| `v0.6.0-time-service` | NTP、uptime 回退、`timeSource`、`lastTimeSync` 和 OLED 时间状态 | 联网与断网时间来源均正确，校时失败可恢复 |
| `v0.7.0-local-web` | ESP32 HTTP 手机页面、WebSocket、实时数据和命令，接入统一命令核心 | 手机同热点访问，约 1 秒更新，三端状态一致 |
| `v0.8.0-trend-recovery` | 60～120 点环形趋势和 WiFi/MQTT/复位异常恢复 | 趋势不持久化；热点、Broker、复位和重新上电测试通过 |
| `v0.9.0-remote-pwa` | MQTT.js over WebSocket/WSS 远程页面，稳定后加入 PWA | 手机离开热点后仍能查看与操作 |
| `v0.10.0-secure-network` | 私有 Broker、账号、TLS、ACL、MQTTS 和 WSS | 凭据和证书不进入公开仓库，安全连接验证通过 |
| `v1.0.0-breadboard-demo` | 完整回归、错误处理、文档和现场演示 | MVP 稳定，面包板版本可独立演示 |
| `v1.1.0-pcb` | 冻结引脚尺寸、原理图和扩展底板 PCB | 面包板稳定后推进，ERC/DRC、纸样和试装通过 |

计划标签只表示目标；只有代码完成并经过对应验证后才创建标签。

## 远端约定

```text
github  https://github.com/eelr1c/desktop-env-sentinel  public 主仓库
gitee   https://gitee.com/eelric/desktop-env-sentinel   private 镜像
```

常规发布顺序：

1. 在同一个本地文件夹中开发和验证。
2. 提交到 `main`。
3. 创建阶段注释标签。
4. 将 `main` 和标签推送到 `github` 与 `gitee`。

`include/app_config.local.h`、`.pio/` 和任何真实凭据不进入 Git 历史。
