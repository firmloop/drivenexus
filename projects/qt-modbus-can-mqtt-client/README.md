# Qt 三协议设备监控上位机（Modbus / CANOpen / MQTT）

## 项目简介

> 所属层级：**L2 · 人机交互域**（PC 侧三协议统一监控与下行控制）
>
> 跨系统对接关系与配对接口见根目录 README「跨子系统交互矩阵」。

基于 **Qt 5.15（C++ / Widgets）** 的上位机设备管理客户端，面向同一批 STM32 终端设备，提供 **Modbus 串口主站、CANOpen 现场总线、MQTT 云平台** 三种接入方式的图形化监控与控制界面。每个通信方式对应一个可独立运行的窗口页面，含设备扫描、数据收发、状态展示与远程按钮控制；另附一个精简版 MQTT 示例客户端。

## 应用场景与痛点

面向设备调试工位与集中监控工位：工程师需要在一套 PC 软件里同时接入串口 Modbus、CANopen 总线与云平台，查看设备状态并下发控制指令；痛点在于多套工具来回切换、裸帧数据不便阅读，且总线轮询容易阻塞界面。本上位机按三种接入方式分窗口呈现，后台线程读取总线帧，经信号槽刷新界面，避免 UI 卡顿。

## 硬件 / 平台

| 项 | 内容 |
|---|---|
| 框架 | Qt 5.15.2（Widgets），C++ |
| Qt 模块 | core、gui、widgets、serialport、network、mqtt、concurrent |
| 编译器 | MSVC2019 64bit / MinGW（Release） |
| 通信接口 | RS485 串口、CAN（candle 兼容适配器）、MQTT 网络 |
| 配套下位机 | STM32 物联网 OTA 终端 / RT-Thread 边缘网关 |

## 技术栈

- 串口：`QSerialPort`、`QSerialPortInfo` 枚举串口与收发
- CAN：CandleApiDriver 适配层，CAN 帧 ID/DLC/数据收发，信号槽跨线程
- MQTT：`QMqttClient` 连接 broker、订阅/发布、消息回调
- 并发：`QtConcurrent::run` 后台读取总线帧，避免阻塞 UI 线程
- 界面：`.ui` 表单 + 信号/槽，Fusion 主题，互斥锁保护共享数据

## 系统架构

```
┌──────────────────────────────────────────────────────────────┐
│ UI 层（Qt Widgets · 信号槽）                                   │
│  Modbus 主站页      CANOpen 页      MQTT 客户端页              │
├──────────────────────────────────────────────────────────────┤
│ 协议适配层                                                     │
│  命令帧组包 / 应答解析 · CAN 帧收发 · 主题订阅发布与报文解析     │
├──────────────────────────────────────────────────────────────┤
│ 接入层                                                         │
│  QSerialPort(RS485) · CandleApiDriver(CAN) · QMqttClient(网络)│
└──────────────────────────────────────────────────────────────┘
   后台线程 QtConcurrent::run 读帧 → 自定义信号回主线程槽刷新 UI
   QMutex / QMutexLocker 保护串口与总线共享缓冲区
```

- **UI 层**：三个页面各自独立成窗，统一「连接 — 轮询/订阅 — 收发 — 控制」交互范式，界面只负责展示与指令下发；
- **协议适配层**：分别完成 Modbus 命令帧组包与应答解析、CANOpen 帧收发、MQTT 主题收发与报文解析，向上经信号槽暴露统一的数据/状态；
- **接入层**：封装串口、CAN 适配器驱动与 MQTT 客户端，协议适配层不直接依赖厂商 API；
- **并发模型**：总线/串口读帧放入后台线程，收到数据经自定义信号转发到 UI 槽更新界面，共享缓冲区由互斥锁保护，避免阻塞界面。

## 模块划分

### 主工程 `IOTClient`

| 页面模块 | 文件 | 功能 |
|---|---|---|
| Modbus 主站 | `modbus.cpp/.h/.ui` | 串口枚举与连接、定时轮询、命令帧组包、应答解析、外设按钮控制（LED/蜂鸣器/继电器） |
| CANOpen | `canopen.cpp/.h/.ui` | CAN 适配器打开/刷新、CAN 帧收发、接收信号转槽、下行控制 |
| MQTT 客户端 | `mqtt.cpp/.h/.ui` | 连接 MQTT broker、状态订阅、报文接收解析、上下行主题选择、远程控制按钮 |
| CAN 驱动适配 | `CandleApiDriver/` | candle 兼容 CAN 适配器 API 头文件与实现（`.c/.h/.pri`） |

### 精简示例 `simpleclient`

独立的 QtMqtt 入门客户端：`MainWindow` 提供连接/断开、发布、订阅与连接状态日志，对应官方 MQTT 示例结构。

## 关键设计

### 通信与线程
- CAN/串口读帧放入后台线程（`QtConcurrent::run`），收到数据后通过自定义信号 `SigReceiveCanData` 转发到 UI 槽 `SlotReceiveCanData` 更新界面；
- 串口与总线缓冲区使用 `QMutex` / `QMutexLocker` 保护并发读写。

### 总线参数
- CAN 波特率 `500 kbit/s`，位时序 `brp=6`、`phase_seg1=12`、`phase_seg2=2`、`sjw=1`、`prop_seg=1`，与下位机 CANOpen 总线一致；
- Modbus / CAN 页面按 `2000 ms` 定时器周期轮询；串口应答等待超时 `1000 ms`，帧间隔续读 `10 ms`。

### 控制链路
- 界面按钮（LED1/LED2/蜂鸣器/继电器）→ 组包对应协议帧（Modbus 命令位 / CAN 帧 / MQTT JSON 报文）→ 总线下发；
- 下位机上行数据 → 解析 → 表格/控件刷新，形成监控闭环。

### MQTT 接入
- `QMqttClient` 管理连接状态，`mqtt_stateChanged_slot` 响应状态变化，`mqtt_messageReceived_slot` 按主题接收下行报文；
- 主题可在界面下拉框选择（上行/下行/服务器）。

## 目录结构

```
src/
├── IOTClient/                  # 主工程
│   ├── IOTClient.pro
│   ├── main.cpp                # 入口（Modbus 主站窗口）
│   ├── modbus.{cpp,h,ui}       # Modbus 串口主站页面
│   ├── canopen.{cpp,h,ui}      # CANOpen 页面
│   ├── mqtt.{cpp,h,ui}         # MQTT 云客户端页面
│   ├── CandleApiDriver/        # CAN 适配器驱动适配层
│   └── images/                 # 界面图标资源
└── simpleclient/               # 精简 MQTT 示例客户端
    ├── simpleclient.pro
    └── mainwindow.{cpp,h,ui}
```

## 构建与运行

| 项 | 内容 |
|---|---|
| 工具链 / IDE | Qt Creator + Qt 5.15.2（Widgets），编译器 MSVC2019 64bit 或 MinGW（Release） |
| 目标环境 | PC Windows / Linux 桌面 |
| 前置依赖 | 先编译 QtMqtt 源码，将生成的库文件拷贝到 Qt 安装目录；接入 CAN 需 candle 兼容适配器驱动 |

**构建步骤**
1. 准备 Qt 5.15.2 开发环境，编译 QtMqtt 源码并安装到 Qt 库目录；
2. Qt Creator 打开 `IOTClient.pro`（或 `simpleclient.pro`），执行 qmake 后编译 Release 版本；
3. 运行生成的可执行程序，进入对应通信页面。

**运行样例**
- **Modbus 主站**：枚举并打开 RS485 串口，定时轮询下位机保持寄存器，应答解析后刷新界面；点击 LED / 蜂鸣器 / 继电器按钮下发命令位。
- **CANOpen**：打开并刷新 CAN 适配器，后台线程读 CAN 帧，经信号槽回主线程刷新接收区，下行控制帧组包发送。
- **MQTT**：填写 broker 地址与端口建连，订阅主题接收下行报文，发布上行数据；连接状态与消息在界面与日志区可见。
- `simpleclient` 为独立的 QtMqtt 入门示例，可单独编译运行连接 / 发布 / 订阅。

> **运行界面截图待补**：未提供上位机三页面的运行主界面截图，仓内暂以系统架构、源码结构与上述运行流程为说明依据；PC 端界面截图待上机补充，未配图处不臆造运行画面。

## 依赖与获取

| 依赖 | 说明 | 获取 |
|---|---|---|
| Qt 5.15.2 | Widgets / SerialPort / Network / MQTT / Concurrent | Qt 官方 |
| QtMqtt 模块 | MQTT 客户端库（需随 Qt 编译或部署） | QtMqtt 源码 |
| Candle 驱动 | CAN 适配器用户态库 | 对应适配器官方 |

> 编译产物（`build/`、`Debug/`、`Release/`、`*.dll/*.exe/*.qm`）与 IDE 缓存未纳入本仓库；在 Qt Creator 中打开 `.pro`，补齐 QtMqtt 与 CAN 驱动库即可构建。

## 设计取舍

- **三协议统一交互范式**：Modbus / CAN / MQTT 三个页面采用一致的「连接 — 轮询/订阅 — 收发 — 控制」结构，便于横向对比不同接入方式，也便于复用界面与收发骨架。
- **读帧移出 UI 线程**：CAN / 串口读帧放入 `QtConcurrent::run` 后台线程，收到数据经自定义信号转发到 UI 槽更新界面，避免总线收发阻塞界面响应。
- **线程间数据隔离**：缓冲区由 `QMutex` / `QMutexLocker` 保护并发读写，跨线程只经信号槽传递数据。
- **硬件适配层抽离**：CAN 适配器驱动单独置于 `CandleApiDriver/` 适配层，上层业务不直接依赖厂商 API。

## 异常与容错

**源码已实现的校验与错误处理：**
- **Modbus 帧 CRC16 校验**：`make_crc()` 按 CRC-16（初值 `0xFFFF`、多项式 `0xA001`）计算应答帧校验，与帧尾两字节比对，不一致即记为校验失败并计数。
- **连接步骤失败记录**：CAN 设备打开、通道能力获取、波特率配置、通道启动各步骤失败均打印日志；可经 `candle_dev_last_error` 取适配器错误码。
- **共享数据保护**：串口 / 总线缓冲区加互斥锁，避免并发读写导致数据竞争。
- **连接状态回调**：MQTT 经 `stateChanged` 槽响应连接状态变化，消息接收经 `messageReceived` 槽按主题处理。

**本工程未实现、属后续可扩展项：**
- 通信断线自动重连与超时重试策略；设备扫描/轮询失败的降级提示。工程源码未体现，不作为已实现能力陈述。

## 难点与亮点

- **三协议统一交互范式**：Modbus / CAN / MQTT 三种接入采用一致的「连接 — 轮询/订阅 — 收发 — 控制」界面与代码结构，便于对比不同现场总线与云接入；
- **线程安全的总线收发**：后台线程读帧 + 信号槽回主线程刷新 UI，互斥锁保护共享缓冲区；
- **上下行闭环**：上位机既能采集展示设备状态，也能下发控制命令，与下位机工程一一对应。

## 个人贡献边界

- **本人整理与实现**：Qt 上位机应用源码、界面与总线收发逻辑。
- **第三方**：Qt 5.15 框架、QtMqtt、CAN（candle）适配库等未随仓提供，按官方渠道获取；本工程为纯软件上位机，不涉及板卡画板归属。
