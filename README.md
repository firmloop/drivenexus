# DriveNexus · 智能装备嵌入式电控平台

> **DriveNexus** — Embedded Control Platform for Smart Equipment ｜ 面向智能装备与机器人的成套电控参考平台：设备接入、监控交互、伺服运动控制，经总线与网络协同。

[![License](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
![C](https://img.shields.io/badge/C-STM32%20%2F%20RISC--V-orange.svg)
![C++](https://img.shields.io/badge/C%2B%2B-Qt%20Widgets-blueviolet.svg)
![RTOS](https://img.shields.io/badge/RTOS-FreeRTOS%20%2F%20RT--Thread-green.svg)
![Bus](https://img.shields.io/badge/Bus-Modbus%20%2FCANopen%20%2FEtherCAT-lightgrey.svg)
![Motion](https://img.shields.io/badge/Motion-FOC%20%2FCiA402%20%2FMotor--Control-red.svg)

DriveNexus 是一套面向**智能装备与机器人**的成套嵌入式电控参考平台：设备终端与边缘网关负责现场采集、总线接入与上云升级；上位机与嵌入式 HMI 提供统一监控与人机交互；EtherCAT 主站与 FOC 伺服从站构成实时运动控制层。各模块在不同硬件平台上独立构建，经 Modbus / CAN / MQTT / EtherCAT 协同；平台后续向 RK3588 端侧 AI 音视频边缘控制器、BMS 电池管理系统扩展，覆盖 **MCU 固件 → RTOS 联网 → Qt 交互 → 工业以太网主从站 → Linux 边缘计算 → 电源管理** 的完整电控链路。

> 本仓为产品级**参考实现**（参考设计与工程样板），非量产商品固件；仓库仅纳入应用层源码、工程定义与自有配置，HAL / 标准库、RT-Thread 内核、lwIP、FreeModbus、LVGL、QtMqtt、HPM SDK、SSC 协议栈、IgH 协议栈本体等第三方依赖未复制进仓，各模块 README 的「依赖与获取」一节注明了名称、用途与官方获取方式。

### GitHub Topics 关键词

> 发布到 GitHub 后，可将以下标签填入仓库 Topics 设置，提升按技术栈检索的曝光：

```text
embedded  stm32  freertos  rt-thread  rtos  lwip  modbus  canopen  can-fd
mqtt  iot  ethercat  industrial-ethernet  cia402  foc  motor-control
qt  lvgl  embedded-linux  ota  risc-v  hpm  i-mx6  rockchip
edge-computing  on-device-ai  buildroot  rk3588  bms  battery-management
```

## 产品总览

![DriveNexus 产品分层架构总览](assets/architecture-overview.png)

```
┌──────────────────────────────────────────────────────────────────────────┐
│  L2 · 人机交互与监控                                                        │
│  Qt 三协议上位机（PC）          Qt 嵌入式微桌面（i.MX6 触摸屏 HMI）         │
├──────────────────────────────────────────────────────────────────────────┤
│  L1 · 现场终端与边缘节点                                                    │
│  STM32 OTA 终端（F103）         RT-Thread 边缘网关（F407）                │
├──────────────────────────────────────────────────────────────────────────┤
│  L3 · 工业以太网运动控制                                                    │
│  EtherCAT 主站（RK3506 Linux）  ⇄  从站 FOC 伺服（HPM5E3Y, RISC-V）       │
└──────────────────────────────────────────────────────────────────────────┘
```

- **L1** 负责现场数据采集、总线接入与上云升级；**L2** 面向人做统一监控与本地交互；**L3** 负责实时运动控制。三层为逻辑域划分，硬件平台相互独立，子系统之间通过 Modbus / CAN / MQTT / EtherCAT 对接。

## 产品模块与导航

### L1 · 现场终端与边缘节点

| 定位 | 子系统 | 一句话定位 | 主控 · 平台 | 核心技术 | 源码状态 |
|---|---|---|---|---|---|
| 配套 | [STM32 物联网 OTA 终端](projects/stm32-modbus-mqtt-ota/) | 从 Modbus 到 MQTT/CANOpen，再到双分区 OTA 的工业终端 | STM32F103C8T6（Cortex-M3） | Modbus RTU · MQTT · CANOpen · FreeRTOS · BootLoader 双分区 OTA | 应用层源码已入仓 |
| 配套 | [RT-Thread 边缘网关](projects/stm32-rtthread-lwip-gateway/) | 本地采集 → 上云 → 远程升级的边缘网关 | STM32F407ZGT6 + RT-Thread | lwIP · FreeModbus · LVGL · ThingsBoard MQTT · HTTP OTA · FAL/EasyFlash | 应用层与板级驱动已入仓 |

### L2 · 人机交互与监控

| 定位 | 子系统 | 一句话定位 | 主控 · 平台 | 核心技术 | 源码状态 |
|---|---|---|---|---|---|
| 配套 | [Qt 三协议设备监控上位机](projects/qt-modbus-can-mqtt-client/) | Modbus / CAN / MQTT 三协议统一监控上位机 | Qt 5.15（Widgets / C++） | 串口 Modbus 主站 · CAN（candle）· QtMqtt · 后台线程收发 | 上位机源码已入仓 |
| 配套 | [Qt 嵌入式微桌面](projects/qt-embedded-micro-desktop/) | 嵌入式 Linux 触摸屏桌面外壳 + 应用矩阵 + 软键盘 | i.MX6 嵌入式 Linux + Qt5 | 桌面外壳 · 应用开关管理 · 中英文软键盘输入法 · MQTT + HTTP OTA | 应用层与输入法源码已入仓 |

### L3 · 工业以太网运动控制

| 定位 | 子系统 | 一句话定位 | 主控 · 平台 | 核心技术 | 源码状态 |
|---|---|---|---|---|---|
| 核心候选 | [EtherCAT 主站（IgH / RK3506）](projects/ethercat-master-igh-rk3506/) | RK3506 Linux 上的 IgH 主站与实时周期控制应用 | RK3506（ARM Linux） | IgH EtherCAT Master · CoE/PDO/DC · PREEMPT_RT / Xenomai · 内核子系统驱动 | 上位应用 / 联机测试工程 / 部署配置已入仓；IgH 协议栈本体未入仓 |
| 核心候选 | [EtherCAT 伺服从站 FOC](projects/hpm-ethercat-cia402-foc/) | RISC-V 从站 CiA402 状态机 + FOC 电机闭环 | 先楫 HPM5E3Y（RISC-V） | CiA402 从站 · FOC 双闭环 · SMO/HFI 无感 · 参数辨识 · CoE/PDO/DC | 应用层例程与配置已入仓；SDK/SSC 协议栈未入仓 |

> **定位说明**：「核心候选」两块对应运动控制与工业以太网方向，含金量最高，建议择其一做出真机闭环与实测数据作为主攻；「配套」四块作为 MCU 固件、联网、上位机与 HMI 能力的佐证，陈述时简写；规划项不计入已实现能力。

### 规划中项目（讲义 / 源码未到位，暂未入仓）

> 以下两个工程随课程后续更新，目前**讲义 PDF 与源码均未归档**，仓内不含其实现，不计入已具备的能力；待源码到位后按同一清洗口径归集，并在本表补全技术栈与源码状态。

| 规划工程 | 平台 · 方向 | 预期技术栈 | 状态 |
|---|---|---|---|
| 端侧 AI 音视频边缘计算控制器 | RK3588 · 边缘计算 | Linux 驱动 / 设备树、Buildroot 与 Ubuntu 系统定制、端侧 AI 模型部署、音视频边缘计算 | 规划待入 |
| BMS 电池管理系统 | BQ76930 · 电源管理 | 模拟前端采样、均衡 / 保护策略、BMS 系统开发 | 规划待入 |

## 端到端链路

- **采集上云闭环**（L1 ↔ 云平台 / L2）：L1 终端 / 网关采集传感器与总线数据 → Modbus / CAN 现场总线或 MQTT 上报云平台 → L2 上位机三协议统一监控 → 下行命令经总线 / 网络解析执行。
- **运动控制闭环**（L3 主站 ⇄ 从站）：主站 IgH 周期下发位置 / 速度指令 → 从站 CiA402 状态机切换 → FOC 电流 / 速度 / 位置双闭环 → 编码器反馈回传，DC 分布式时钟同步多轴协同。

## 跨子系统交互矩阵

已入仓的六个子系统并非孤立 demo，按现场总线、网络上云、运动控制三类通道两两对接。下图给出对接关系与通道类型：

![跨子系统交互拓扑](assets/interaction-topology.png)

### 一、总线直连对接（协议两端源码均入仓）

| 对接双方 | 协议 · 介质 | 上行 / 下行数据 | 仓内状态 |
|---|---|---|---|
| L3 主站 ⇄ L3 从站 | EtherCAT CoE / PDO / SDO · 双网口 · DC 分布式时钟 | 主站 → 从站：控制字、目标位置 / 速度（CSP / CSV）；从站 → 主站：状态字、实际位置 / 速度 | 两端应用层源码入仓；IgH 协议栈、SSC 协议栈本体未入仓；本机未联机实测 |
| L2 上位机 ⇄ L1 OTA 终端 | Modbus RTU · RS485 串口 · 115200 无校验 · 从站地址 1 | 上位机轮询保持寄存器、按钮控制 LED / 蜂鸣器 / 继电器；终端回组装应答帧 | 两端源码入仓；未联机实测 |
| L2 上位机 ⇄ L1 OTA 终端 | CANOpen · CAN（candle 兼容适配器）· 对象字典 / SDO | 上位机下行 CAN 控制帧；终端 SDO 上传 / 下载应答 | 两端源码入仓；未联机实测 |

### 二、经 MQTT broker / 云平台中转（非直连，按主题互通）

| 对接双方 | 通道 | 主题 / 数据 | 仓内状态 |
|---|---|---|---|
| L1 终端 ⇄ L2 上位机 / 微桌面 | MQTT over WiFi / 4G · 经 broker 中转 | 终端上行 `STM32V9/UPLoad/<CPUID>`；下行订阅 `STM32V9/DownLoad/<CPUID>` | 终端与上位机 / 微桌面 MQTT 客户端源码入仓；broker 未入仓；未联调 |
| L1 网关 ⇄ L2 微桌面 / 上位机 | MQTT（paho）· ThingsBoard | telemetry 遥测、attributes 共享属性、RPC request / response | 网关与微桌面 ThingsBoard 客户端源码入仓；未联调 |
| L1 网关 → 现场从站 | RS485 · FreeModbus 主机轮询 | 主机周期轮询总线从站保持寄存器 | 网关主机源码入仓；被轮询从站可对应终端 Modbus 从站角色 |

### 三、OTA 固件分发（同一升级模式跨三端落地）

| 端 | 升级链路 | 仓内实现 |
|---|---|---|
| L1 OTA 终端 | 服务器 / broker 下发 → BootLoader 双分区（APP1 / APP2）拷贝与跳转 | `08-boot-ota`：Boot + APP1 + APP2 三固件双区切换 |
| L1 边缘网关 | 云平台取 attributes → HTTP 分块下载 → CRC32 校验 → 写入 download 分区 | `08-rtthread-ota-http` |
| L2 嵌入式微桌面 | MQTT attributes 取固件 URL → HTTP 下载 → CRC32 校验 → 进度 / 结果回调上报 | `Mqtt/http_ota` |

### 四、预留接口（仓内未互联联调）

- **L3 主站现场总线扩展**：RK3506 板载 CAN-FD / UART / RS485 为现场总线预留接口；仓内主站应用聚焦 EtherCAT 运动控制，未实现与 L1 / L2 总线的互联。
- **L2 两端关系**：上位机（PC Qt）与微桌面（i.MX6 Qt）同为 MQTT 客户端，经同一 broker 互通；仓内未提供点对点直连通道。

> **对接口径说明**：以上配对均为课程工程按协议规范预留的接口。除 L3 主从在课程环境经 TwinCAT / IgH 做过联机验证外，其余跨项目组合未在本环境联机跑通；本仓不标注未实测的连通性、时延或吞吐数据，跨端联调需在对应板卡、broker 与工具链环境下另行验证。

> 各链路的接口参数、集成前置条件与分阶段联调步骤，见 [`docs/系统集成与联调路线图.md`](docs/系统集成与联调路线图.md)。

## 技术底座与知识体系

下表把课程基础章节映射到其支撑的子系统层级，形成由底层能力到上层应用的知识脉络：

| 基础模块 | 支撑层级 / 子系统 |
|---|---|
| 01 C 语言、02 数据结构 | 全层编程基础 |
| 08 C++ | L2 Qt 上位机 / 嵌入式微桌面 |
| 03 电路设计 / PCB | L3 主控板 / 子板与辅助调试板硬件设计；L1 终端 / 网关板为课程参考板，未含本人 PCB 工程 |
| 04 STM32F103 HAL、06 STM32F407 HAL | L1 终端 / 网关固件开发 |
| 09 Qt 图形界面开发 | L2 交互层 |
| 11 Linux 系统、12 Linux 应用开发、13 Linux 驱动开发 | L2 嵌入式 Linux、L3 主站 |

> 本仓收录已落地的端到端实战子系统（另列两个规划待入工程），单点练习例程不在本仓重复归集；上表用于说明各实战模块背后对应的底层能力脉络。

## 能力 — 岗位方向映射

| 岗位方向 | 对应子系统 | 可展示的核心能力 |
|---|---|---|
| MCU 固件开发 | 05 OTA 终端、07 RT-Thread 网关 | 外设驱动、中断/DMA、协议栈接入、FreeRTOS/RT-Thread 多任务、双分区 OTA |
| 嵌入式联网 / 物联网网关 | 07 网关、05 终端 | lwIP、MQTT/HTTP 上云、ThingsBoard 遥测/RPC、Modbus/CAN 现场总线 |
| Qt 上位机 / 嵌入式 HMI | 10 上位机、14 微桌面 | Qt Widgets 多协议交互、后台线程与信号槽、嵌入式桌面外壳、输入法插件 |
| 嵌入式 Linux / 驱动开发 | 15 主站、14 微桌面 | 系统移植、内核子系统驱动、设备树、字符设备、实时内核 |
| 运动控制 / 电机驱动 | 16 从站 FOC、15 主站 | FOC 双闭环、有感/无感算法、参数辨识、CiA402、EtherCAT 主从站与 DC 同步 |

## 评审阅读路径

1. **1 分钟概览**：本页「产品总览」与「端到端链路」，先建立分层与全链路认知；
2. **分层导航**：按 L1 → L2 → L3 进入对应子系统 README，看硬件平台、模块划分与关键流程；
3. **关键链路**：重点读各项目「关键流程」与「难点与亮点」，理解主数据流与工程化取舍；
4. **复核源码**：按「目录结构」到 `src/` 核对模块实现；面试应答要点见 `docs/面试准备指南.md`。
5. **系统集成**：跨模块对接关系、接口参数与联调路径见 `docs/系统集成与联调路线图.md`。

## 能力全景

### 固件与系统
- **STM32 HAL**：外设初始化、中断、DMA、定时器、ADC、I2C、RTC、串口；裸机轮询与 FreeRTOS 多任务两种实现。
- **RT-Thread**：线程调度、设备框架、动态内存堆、ulog、板级 BSP 驱动接入。
- **嵌入式 Linux**：U-Boot / Rootfs 移植，GPIO / input / IIO / IIC / 串口 / CAN / 网卡等内核子系统驱动。
- **RISC-V MCU**：先楫 HPM5E3Y，DSP/SIMD 指令，片上 ESC 与 PHY。

### 硬件设计
- **主控板 / 子板（随 L3 运动控制项目）**：RK3506 底板、MIPI LCD 子板、HPM5E3Y 从站主控板的原理图与 PCB Layout 由本人完成（EasyEDA 工程，未入仓）；板上核心模组、电机与编码器为采购成品部件。
- **辅助调试 / 电源板**：USBToTTL 串口板、CANable CAN 适配器（Altium，含原理图、PCB、封装库、BOM 与贴片坐标）；LogicV2 逻辑分析仪、PowerX 电源板（EasyEDA）。EDA 工程属硬件源文件，未纳入 Git 仓。

### 通信与总线
- 现场总线：Modbus RTU、CANOpen、CAN-FD、EtherCAT（主站 IgH / 从站 SSC）。
- 网络：lwIP、MQTT（paho / QtMqtt）、HTTP 客户端、ThingsBoard 遥测 / 属性 / RPC。
- 协议细节：PDO 过程数据映射、SDO 对象字典、CoE、CiA402 伺服状态机、DC 分布式时钟同步。

### 电机控制
- **FOC**：Clarke/Park、SVPWM、电流环 / 速度环 / 位置环 PI 双闭环。
- **无感方案**：滑模观测器（SMO）、方波高频注入（HFI）、HFI/SMO 切换。
- **辅助算法**：离线参数辨识（磁链、Ld/Lq、相电阻）；ABZ/QEI/霍尔/多摩川/磁编反馈。

### 上位机与人机界面
- Qt Widgets：串口 / CAN / MQTT 三协议统一交互范式，信号槽 + 互斥锁 + 后台线程。
- 嵌入式 HMI：LVGL 界面、Qt 微桌面外壳、应用开关管理、中英文软键盘输入法插件。

### 升级与持久化
- BootLoader 双分区 OTA：Flash 分区拷贝、栈顶合法性校验、跳转启动。
- HTTP 分块下载固件、CRC32 整包校验；FAL 分区 + EasyFlash 参数持久化。

## 依赖与版本汇总

| 类别 | 组件 | 版本 / 说明 | 获取 |
|---|---|---|---|
| MCU 固件 | STM32 HAL（F1 / F4） | 随课程工程自带，ST 官方 HAL 库 | STM32CubeF1 / F4 |
| RTOS | FreeRTOS | 工程配置见 `FreeRTOSConfig.h` | FreeRTOS 官方 |
| RTOS | RT-Thread | 线程 / 设备框架 / ulog | RT-Thread 官方 |
| 网络栈 | lwIP | 网关工程以太网协议栈 | lwIP 官方 |
| 总线 | FreeModbus | Modbus 主/从协议栈 | 开源 FreeModbus |
| MQTT | paho-mqtt / QtMqtt | 网关 paho；上位机与微桌面 QtMqtt | Eclipse Paho / QtMqtt |
| 持久化 | FAL / EasyFlash / SFUD | Flash 抽象、参数持久化、SPI Flash 驱动 | 开源组件包 |
| 图形 | LVGL 8 | 板端与模拟器界面 | LVGL 官方 |
| 上位机 | Qt 5.15 | Widgets / SerialPort / Network / MQTT | Qt 官方 |
| Linux 主站 | IgH EtherCAT Master | 主站协议栈本体（未入仓） | IgH 官方源码 |
| 从站 | HPM SDK + MCL 电机库 + SSC Tool | SDK、电机库与从站协议栈生成代码（未入仓） | 先楫官方 SDK / Beckhoff SSC |

## 快速开始

各子系统为独立工程，构建方式随目标平台而定，总体路径如下：

1. 进入对应子系统目录，阅读其 README 的「构建与烧录」小节，确认所需工具链与第三方依赖；
2. 按 README「依赖与获取」补齐 SDK / 协议栈 / 库后，在对应 IDE 或命令行工具链中打开工程构建；
3. 烧录到目标板卡后，按 README「运行样例」一节对照串口输出、界面现象或总线报文验证。

> 本仓库在云主机环境整理，未安装交叉编译工具链与目标板卡，仓内代码未经本机编译烧录；复现需在对应开发环境中补齐依赖后构建。

## 仓库结构

```
.
├── README.md                 # 本文件：产品总览、模块导航与能力矩阵
├── LICENSE                   # 代码许可声明
├── CONTRIBUTING.md            # 构建前置、代码与文档口径、提交规范
├── docs/
│   ├── 仓库规范.md            # 目录规范、源码保留/剔除规则、README 模板与写作口径
│   ├── 面试准备指南.md        # 评审模型、通用追问弹药、分项目陈述与应答要点
│   └── 系统集成与联调路线图.md # 跨子系统链路、接口参数、集成前置条件与分阶段联调步骤
├── assets/                   # 仓库级示意图、接线图、波形/界面截图
└── projects/
    ├── stm32-modbus-mqtt-ota/        # L1 · STM32 物联网 OTA 终端
    ├── stm32-rtthread-lwip-gateway/  # L1 · RT-Thread 边缘网关
    ├── qt-modbus-can-mqtt-client/    # L2 · Qt 三协议设备监控上位机
    ├── qt-embedded-micro-desktop/   # L2 · Qt 嵌入式微桌面
    ├── ethercat-master-igh-rk3506/   # L3 · EtherCAT 主站（IgH / RK3506）
    └── hpm-ethercat-cia402-foc/     # L3 · EtherCAT 伺服从站 FOC
    # 规划待入：rk3588-edge-ai-controller（端侧 AI 音视频边缘控制器）、
    #           bms-bq76930（电池管理系统），源码到位后按同一口径归集
```

## 复现与依赖说明

- 本仓库仅纳入**应用层源码、工程定义与自有配置**；第三方依赖未复制进仓，各子系统 README 的「依赖与获取」一节注明名称、用途与官方获取方式。
- 固件类工程需在对应工具链（Keil MDK / STM32CubeIDE / RT-Thread Studio / Embedded Studio / Qt Creator）中补齐依赖后构建；云主机环境未安装交叉编译工具链，仓库内代码未经本机编译烧录。
- **源码口径**：EtherCAT 主站的 IgH 协议栈本体（master/lib/devices/examples）属第三方开源代码，未复制进仓，仓内为课程应用层、联机测试工程与部署配置；从站的 SSC 生成代码与 HPM MCL 电机库属 SDK/许可组件，需在官方 SDK 与 SSC Tool 环境中生成接入。
- **展示素材**：OTA 终端、RT-Thread 网关、EtherCAT 主站与从站 FOC 子系统已附讲义抽取的板卡实物 / 屏显 / 协议拓扑 / 联机调试截图（见各项目 `assets/`）；Qt 上位机与微桌面两份讲义未提供运行主界面截图，暂以架构、源码结构与命令样例为说明依据，未配图处不臆造运行画面。

## 写作与质量口径

- 客观陈述实现与参数，未实际验证的性能指标不予标注；文档与源码一一对应。
- 中文为主，代码标识符、协议名、芯片名保留原文；源码文件名沿用工程原名以保持可追溯。
- 大体积二进制固件、系统镜像、安装包与编译产物不入仓。
