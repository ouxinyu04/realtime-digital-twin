# 服务端到 Qt 客户端协议 V1

## 链路与范围

协议用于 Linux `telemetry_server` 到 Windows Qt 客户端的单向 TCP 状态转发。Qt 与服务端的 TCP 连接状态和具体机器人的在线状态分别处理。本版本不包含命令、心跳、历史数据或 Qt 界面实现。

## 字节序与消息边界

所有整数均使用显式小端序，浮点数使用 IEEE-754 32 位编码。禁止发送 C++ 结构体内存。

消息格式：

| 字段 | 类型 | 大小 | 说明 |
|---|---|---:|---|
| magic | `uint16_t` | 2 | 固定为 `0xCAFE`，线上字节为 `FE CA` |
| version | `uint8_t` | 1 | 固定为 `1` |
| message_type | `uint8_t` | 1 | 消息类型 |
| body_length | `uint16_t` | 2 | 仅消息体长度，不含头和校验 |
| body | 字节序列 | 可变 | 按消息类型解释 |
| checksum | `uint8_t` | 1 | 头与消息体所有字节的 XOR |

## 消息类型

| 值 | 名称 | 消息体 | body_length |
|---:|---|---|---:|
| 1 | RobotOnline | `robot_id:uint8_t` | 1 |
| 2 | TelemetryUpdate | 遥测字段 | 46 |
| 3 | RobotOffline | `robot_id:uint8_t` | 1 |

`TelemetryUpdate` 字段顺序：

```text
robot_id          uint8_t
sequence          uint32_t
timestamp_ms      uint64_t
x                 float32
y                 float32
heading_degrees   float32
wheel_speeds[4]   float32 × 4
battery_percent   float32
robot_status      uint8_t
```

## 状态同步

查看器连接建立后，服务端对每台当前在线机器人依次发送 `RobotOnline` 和最新的 `TelemetryUpdate`。后续遥测产生 `TelemetryUpdate`，机器人连接断开产生 `RobotOffline`。

第一版只保留一个查看器连接。第二个查看器连接会被拒绝，不替换已有连接。

## TCP 流处理

接收端按 `body_length` 识别完整消息，必须支持半包和多消息粘包。无效 magic、版本、类型、长度或 checksum 不得产生状态更新；解析器继续搜索下一组 `FE CA` 以恢复同步。

服务端查看器套接字为非阻塞模式。未完成发送的数据保留在连接发送缓冲中，`EAGAIN` 时等待 `EPOLLOUT`，缓冲发送完毕后取消 `EPOLLOUT`。
