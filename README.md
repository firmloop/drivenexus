# 嵌入式全栈作品集 · Embedded Full-Stack Portfolio

![License](https://img.shields.io/badge/License-MIT-blue.svg)
![C](https://img.shields.io/badge/C-STM32%20%2F%20RISC--V-orange.svg)
![C++](https://img.shields.io/badge/C%2B%2B-Qt%20Widgets-blueviolet.svg)
![RTOS](https://img.shields.io/badge/RTOS-FreeRTOS%20%2F%20RT--Thread-green.svg)
![Bus](https://img.shields.io/badge/Bus-Modbus%20%2FCANopen%20%2FEtherCAT-lightgrey.svg)
![Motion](https://img.shields.io/badge/Motion-FOC%20%2FCiA402%20%2FMotor--Control-red.svg)

一套覆盖 **MCU 固件 → RTOS 联网网关 → Qt 上位机 / 嵌入式 HMI → EtherCAT 主站 / 从站 FOC 伺服** 的企业级项目合集。从裸机外设驱动、现场总线通信、云平台上报，到电机控制算法与工业以太网主从站，形成完整的嵌入式全栈能力链路。

> 仓库仅纳入应用层源码、工程定义与自有配置；HAL / 标准库、RT-Thread 内核、lwIP、FreeModbus、LVGL、QtMqtt、HPM SDK、SSC 协议栈、IgH 协议栈本体等第三方依赖未复制进仓，各项目 README 的「依赖与获取」一节注明了名称、用途与官方获取方式。

### GitHub Topics 关键词

> 发布到 GitHub 后，可将以下标签填入仓库 Topics 设置，提升按技术栈检索的曝光：

```text
embedded  stm32  freertos  rt-thread  rtos  lwip  modbus  canopen  can-fd
mqtt  iot  ethercat  industrial-ethernet  cia402  foc  motor-control
qt  lvgl  embedded-linux  ota  risc-v  hpm  i-mx6  rockchip
```

## 项目导航

| 项目 | 一句话定位 | 主控 · 平台 | 核心技术 | 源码状态 |
|---|---|---|---|---|
| [STM32 物联网 OTA 终端](projects/stm32-modbus-mqtt-ota/) | 从 Modbus 到 MQTT/CANOpen，再到双分区 OTA 的工业终端 | STM32F103C8T6（Cortex-M3） | Modbus RTU · MQTT · CANOpen · FreeRTOS · BootLoader 双分区 OTA | 应用层源码已入仓 |
| [RT-Thread 边缘网关](projects/stm32-rtthread-lwip-gateway/) | 本地采集 → 上云 → 远程升级的边缘网关 | STM32F407ZGT6 + RT-Thread | lwIP · FreeModbus · LVGL · ThingsBoard MQTT · HTTP OTA · FAL/EasyFlash | 应用层与板级驱动已入仓 |
| [Qt 三协议设备监控上位机](projects/qt-modbus-can-mqtt-client/) | Modbus / CAN / MQTT 三协议统一监控上位机 | Qt 5.15（Widgets / C++） | 串口 Modbus 主站 · CAN（candle）· QtMqtt · 后台线程收发 | 上位机源码已入仓 |
| [Qt 嵌入式微桌面](projects/qt-embedded-micro-desktop/) | 嵌入式 Linux 触摸屏桌面外壳 + 应用矩阵 + 软键盘 | i.MX6 嵌入式 Linux + Qt5 | 桌面外壳 · 应用开关管理 · 中英文软键盘输入法 · MQTT + HTTP OTA | 应用层与输入法源码已入仓 |
| [EtherCAT 主站（IgH / RK3506）](projects/ethercat-master-igh-rk3506/) | RK3506 Linux 上的 IgH 主站与实时周期控制应用 | RK3506（ARM Linux） | IgH EtherCAT Master · CoE/PDO/DC · PREEMPT_RT / Xenomai · 内核子系统驱动 | 上位应用 / 联机测试工程 / 部署配置已入仓；IgH 协议栈本体未入仓 |
| [EtherCAT 伺服从站 FOC](projects/hpm-ethercat-cia402-foc/) | RISC-V 从站 CiA402 状态机 + FOC 电机闭环 | 先楫 HPM5E3Y（RISC-V） | CiA402 从站 · FOC 双闭环 · SMO/HFI 无感 · 参数辨识 · CoE/PDO/DC | 应用层例程与配置已入仓；SDK/SSC 协议栈未入仓 |

## 快速开始

各项目为独立工程，构建方式随目标平台而定，总体路径如下：

1. 进入对应项目目录，阅读其 README 的「构建与烧录」小节，确认所需工具链与第三方依赖；
2. 按 README「依赖与获取」补齐 SDK / 协议栈 / 库后，在对应 IDE 或命令行工具链中打开工程构建；
3. 烧录到目标板卡后，按 README「运行样例」一节对照串口输出、界面现象或总线报文验证。

> 本仓库在云主机环境整理，未安装交叉编译工具链与目标板卡，仓内代码未经本机编译烧录；复现需在对应开发环境中补齐依赖后构建。

## 能力全景

### 固件与系统
- **STM32 HAL**：外设初始化、中断、DMA、定时器、ADC、I2C、RTC、串口；裸机轮询与 FreeRTOS 多任务两种实现。
- **RT-Thread**：线程调度、设备框架、动态内存堆、ulog、板级 BSP 驱动接入。
- **嵌入式 Linux**：U-Boot / Rootfs 移植，GPIO / input / IIO / IIC / 串口 / CAN / 网卡等内核子系统驱动。
- **RISC-V MCU**：先楫 HPM5E3Y，DSP/SIMD 指令，片上 ESC 与 PHY。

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

## 典型链路示例

- **物联网终端闭环**（OTA 终端 / 网关 / Qt 客户端）：传感器采集 → 总线（Modbus/CAN）或网络（MQTT）上报云平台 → 下行命令解析执行；上位机三协议统一监控。
- **网关上云与远程升级**（网关 / Qt 微桌面）：本地采集 → ThingsBoard 遥测/属性/RPC → HTTP 下载固件 → 校验 → 双分区切换升级。
- **EtherCAT 运动控制**（主站 ↔ 从站）：主站 IgH 周期下发位置/速度指令 → 从站 CiA402 状态机 → FOC 电流/速度/位置闭环 → 编码器反馈回传，DC 同步多轴协同。

## 依赖与版本汇总

| 类别 | 组件 | 版本 / 说明 | 获取 |
|---|---|---|---|
| MCU 固件 | STM32 HAL（F1 / F4） | 随课程工程自带，ST 官方 HAL 库 | STM32CubeF1 / F4 |
| RTOS | FreeRTOS | 工程配置见 `FreeRTOSConfig.h` | FreeRTOS 官方 |
| RTOS | RT-Thread | 线程 / 设备框架 / ulog | RT-Thread 官方 |
| 网络栈 | lwIP | 网关工程使用 lwIP 2.0.3 | lwIP 官方 |
| 总线 | FreeModbus | Modbus 主/从协议栈 | 开源 FreeModbus |
| MQTT | paho-mqtt / QtMqtt | 网关 paho；上位机与微桌面 QtMqtt | Eclipse Paho / QtMqtt |
| 持久化 | FAL / EasyFlash / SFUD | Flash 抽象、参数持久化、SPI Flash 驱动 | 开源组件包 |
| 图形 | LVGL 8 | 板端与模拟器界面 | LVGL 官方 |
| 上位机 | Qt 5.15 | Widgets / SerialPort / Network / MQTT | Qt 官方 |
| Linux 主站 | IgH EtherCAT Master | 主站协议栈本体（未入仓） | IgH 官方源码 |
| 从站 | HPM SDK + MCL 电机库 + SSC Tool | SDK、电机库与从站协议栈生成代码（未入仓） | 先楫官方 SDK / Beckhoff SSC |

## 仓库结构

```
.
├── README.md                 # 本文件：全景导航与能力矩阵
├── LICENSE                   # 代码许可声明
├── docs/
│   └── 仓库规范.md            # 目录规范、源码保留/剔除规则、README 模板与写作口径
├── assets/                   # 仓库级示意图、接线图、波形/界面截图
└── projects/
    ├── stm32-modbus-mqtt-ota/        # STM32 物联网 OTA 终端
    ├── stm32-rtthread-lwip-gateway/  # RT-Thread 边缘网关
    ├── qt-modbus-can-mqtt-client/    # Qt 三协议设备监控上位机
    ├── qt-embedded-micro-desktop/    # Qt 嵌入式微桌面
    ├── ethercat-master-igh-rk3506/   # EtherCAT 主站（IgH / RK3506）
    └── hpm-ethercat-cia402-foc/      # EtherCAT 伺服从站 FOC
```

## 复现与依赖说明

- 本仓库仅纳入**应用层源码、工程定义与自有配置**；第三方依赖未复制进仓，各项目 README 的「依赖与获取」一节注明名称、用途与官方获取方式。
- 固件类工程需在对应工具链（Keil MDK / STM32CubeIDE / RT-Thread Studio / Embedded Studio / Qt Creator）中补齐依赖后构建；云主机环境未安装交叉编译工具链，仓库内代码未经本机编译烧录。
- **源码口径**：EtherCAT 主站的 IgH 协议栈本体（master/lib/devices/examples）属第三方开源代码，未复制进仓，仓内为课程应用层、联机测试工程与部署配置；从站的 SSC 生成代码与 HPM MCL 电机库属 SDK/许可组件，需在官方 SDK 与 SSC Tool 环境中生成接入。
- **展示素材**：OTA 终端、RT-Thread 网关、EtherCAT 主站与从站 FOC 项目已附讲义抽取的板卡实物 / 屏显 / 协议拓扑 / 联机调试截图（见各项目 `assets/`）；Qt 上位机与微桌面两份讲义未提供运行主界面截图，暂以架构、源码结构与命令样例为说明依据，未配图处不臆造运行画面。

## 写作与质量口径

- 客观陈述实现与参数，未实际验证的性能指标不予标注；文档与源码一一对应。
- 中文为主，代码标识符、协议名、芯片名保留原文；源码文件名沿用工程原名以保持可追溯。
- 大体积二进制固件、系统镜像、安装包与编译产物不入仓。
