# 遥测协议汇总

所有数值协议使用 XOR 校验。`telemetry_core` 的新编解码实现使用显式小端序与 IEEE-754 32 位浮点。

## 机器人上行 V1

方向：机器人 → 服务端。完整长度 37 字节。

```text
AA BB                 2 bytes magic
robot_id              uint8
payload_length=32     uint8
x, y, heading         3 × float32 LE
battery_percent       float32 LE
wheel_speeds[4]       4 × float32 LE
checksum              uint8
```

`include/protocol.h` 是遗留打包结构体实现；跨平台链路应使用 `telemetry_core::encode_v1/decode_frame`。

## 机器人上行 V2

方向：机器人 → Linux 服务端。完整长度 50 字节，payload length 为 45。

V2 在 V1 遥测字段后增加：

```text
sequence              uint32 LE
timestamp_ms          uint64 LE
robot_status          uint8
```

状态值：`0 Idle`、`1 Running`、`2 Fault`。当前模拟器以约 20 Hz 发送 V2。

## viewer V1

方向：Linux 服务端 → Windows Qt。通用消息：

```text
magic=0xCAFE          uint16 LE（FE CA）
version=1             uint8
message_type          uint8
body_length           uint16 LE
body                  body_length bytes
checksum              uint8
```

| 类型 | 值 | body |
|---|---:|---|
| RobotOnline | 1 | `robot_id:uint8` |
| TelemetryUpdate | 2 | 46 字节遥测 |
| RobotOffline | 3 | `robot_id:uint8` |

TelemetryUpdate 字段：

```text
robot_id              uint8
sequence              uint32 LE
timestamp_ms          uint64 LE
x, y, heading         3 × float32 LE
wheel_speeds[4]       4 × float32 LE
battery_percent       float32 LE
robot_status          uint8
```

详细快照、错误恢复和单 viewer 语义见 [`server_protocol.md`](server_protocol.md)。
