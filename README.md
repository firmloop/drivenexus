# DriveNexus DCP · 分布式电控平台

> **DriveNexus DCP** — Distributed Electronic Control Platform for Mobile Robots & AGV/AMR ｜ 面向移动作业机器人（AGV / AMR）的成套分布式电控参考平台：现场采集执行、总线网络互联、人机监控、实时运动控制，并向边缘智能决策与电池电源管理扩展。

[![License](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
![C](https://img.shields.io/badge/C-STM32%20%2F%20RISC--V-orange.svg)
![C++](https://img.shields.io/badge/C%2B%2B-Qt%20Widgets-blueviolet.svg)
![RTOS](https://img.shields.io/badge/RTOS-FreeRTOS%20%2F%20RT--Thread-green.svg)
![Bus](https://img.shields.io/badge/Bus-Modbus%2FCANopen%2FEtherCAT-lightgrey.svg)
![Motion](https://img.shields.io/badge/Motion-FOC%20%2FCiA402%2FMotor--Control-red.svg)
![Edge AI](https://img.shields.io/badge/Edge-AI%20%2F%20On--Device--AI-yellow.svg)
![BMS](https://img.shields.io/badge/BMS-BQ76930%20%2FBattery--Management-lightgreen.svg)

DriveNexus DCP 面向一台带作业机构的移动作业机器人（AGV / AMR），提供成套分布式电控参考平台：现场终端与边缘网关负责采集、总线接入与上云升级；上位机与嵌入式 HMI 提供统一监控与人机交互；EtherCAT 主站与 FOC 伺服从站构成实时运动控制层；平台已落地松果 CAM 现场多模态巡检与运维链路（边缘智能域），并规划向 RK3588 本地算力节点与 BQ76930 电池管理方向扩展。各模块在不同硬件平台上独立构建，经 Modbus / CAN / MQTT / EtherCAT 协同，形成 **现场执行 → 采集联网 → 人机交互 → 实时控制 → 智能决策 → 供电管理** 的完整电控体系。

> 本仓为产品级**参考实现**（参考设计与工程示例），非量产商品固件；仓库仅纳入应用层源码、工程定义与自有配置。HAL / 标准库、RT-Thread 内核、lwIP、FreeModbus、LVGL、QtMqtt、HPM SDK、SSC 协议栈、IgH 协议栈本体等第三方依赖未复制进仓，各模块 README 的「依赖与获取」一节注明了名称、用途与官方获取方式。

> **分期口径**：一期为已落地的电控基础闭环（运动控制 + 采集联网 + 人机交互 + 跨端 OTA），源码已入仓；二期继续向边缘智能域、电源管理域扩展，其中松果 CAM 现场多模态巡检与运维链路（巡检/全检/定时/问答/语音/处置闭环与 Qt 工作台）已入仓并实机联调；RK3588 备选算力节点与 BQ76930 电源管理域为规划待入，源码尚未到位，**不计入已实现能力**，仅在架构与路线图中预留位置与对接接口。

## 项目背景与解决的问题

### 面向场景

**目标整机画像**：一台带作业机构的移动作业机器人（AGV / AMR），在厂区内完成移动与作业。它需要三类基础能力：驱动底盘与作业机构做实时伺服运动；采集传感器、机构与电源状态，在车载触摸屏或工位 PC 上查看并下发控制；经网络上报状态、接收远程指令并完成固件升级。电池供电侧需电芯采样、保护与电量估算；视觉 / 语音多模态交互由 CAM 终端承担，高算力本地推理由 RK3588 备选节点承担，均属非实时任务，不占用实时控制周期。

围绕这台整机，电控职责拆成五条主线：**实时运动伺服、现场采集执行、人机监控交互、供电管理、边缘智能决策**，外加跨端远程升级这一横向能力。本平台即按这五条主线分层落地为可独立构建的子系统（需求—痛点—做法对应见下表，子系统清单见后文「产品模块与导航」）。各子系统在不同硬件平台上分别实现，作为一套可复现的电控参考实现；整机级联调需在对应板卡、broker 与工具链环境下另行验证，口径见「跨子系统交互矩阵」说明。

### 整机构成与子系统对应

整机的电控职责按下列构成拆分到各子系统；一期为源码已入仓的参考实现，二期松果 CAM 现场巡检与运维链路已落地，其余（RK3588 备选节点、BMS）为规划方向；状态列如实标注，不把规划项计入已实现能力。

| 整机构成 | 承担子系统 | 硬件平台 | 分期状态 |
|---|---|---|---|
| 关节 / 机构实时伺服 | EtherCAT 主站（IgH / RK3506）⇄ 从站 CiA402 + FOC（HPM5E3Y） | RK3506 · HPM5E3Y（RISC-V） | 一期已落地 · 核心 |
| 现场状态采集与总线接入 | STM32 OTA 终端、RT-Thread 边缘网关 | STM32F103 · STM32F407 | 一期已落地 · 配套 |
| 本地 / 工位监控与人机交互 | Qt 三协议上位机、i.MX6 微桌面 HMI | PC Qt5 · i.MX6 嵌入式 Linux | 一期已落地 · 配套 |
| 电池采样、均衡、保护与电量估算 | BQ76930 BMS | 待定 MCU + BQ76930 AFE | 二期规划待入 |
| 视觉多模态巡检终端 | 松果 CAM 多模态巡检与运维终端 | 松果 CAM（AX630C + OpenBMB 模型 API + 触摸屏 + 扬声器） | 二期已落地 · 现场巡检与运维（PMOD / 平台通道后续） |
| 视觉 / 状态本地推理与辅助决策（备选算力节点） | RK3588 备选算力控制器 | RK3588（ARM Linux + NPU） | 二期规划待入 |
| 跨端固件远程升级（横向能力） | 双分区 OTA · HTTP 分块下载 + CRC 校验 | 终端 · 网关 · 微桌面 | 一期已落地 · 横向 |

### 目标场景

**单一主场景：一台带作业机构的移动作业机器人（AGV / AMR）成套电控系统。**

整机在厂区内完成移动与作业：底盘与作业机构按主站下发的位置 / 速度指令做伺服运动；现场传感器、机构与电源状态经终端 / 网关采集并上云；操作员经工位上位机或车载触摸屏 HMI 监控状态、下发命令；固件经跨端 OTA 远程升级。DCP 各子系统即对应这台机器人的伺服、采集、监控与升级环节：

- **伺服执行**：EtherCAT 主站周期调度 ⇄ CiA402 + FOC 从站，完成底盘 / 机构的位置 / 速度闭环；
- **采集上云**：STM32 终端 / RT-Thread 网关采集现场状态，经 Modbus / CAN / MQTT 上报；
- **人机监控**：Qt 上位机与 i.MX6 微桌面 HMI 统一监控与命令下发；
- **远程升级**：双分区 OTA / HTTP 分块下载 + CRC 校验跨终端、网关、HMI 三端落地；
- **供电管理与边缘智能（二期）**：BQ76930 BMS 负责电池采样、保护与电量估算（规划）；松果 CAM 已落地现场巡检与运维链路——按清单执行视觉 / OCR 巡检、本地规则分级与全检/定时调度，支持拍照问答、语音播报、异常处置闭环与清单动态下发，屏显并经 MQTT 与 Qt 运维工作台协同；PMOD 本地反馈为后续扩展；RK3588 作为备选本地算力节点承担端侧推理与辅助决策（规划）。

> **落地边界**：以上为平台设计面向的目标整机场景。除伺服从站经 TwinCAT 完成单机联机、松果 CAM 现场巡检与运维经 MQTT 与 Qt 上位机完成联调外，整机组网、云平台闭环与二期电源 / 边缘算力均未在一套硬件上联调；连通性、时延、抖动与识别 / 保护性能以实际上机测量为准，详见 [`docs/系统集成与联调路线图.md`](docs/系统集成与联调路线图.md)。

### 现场痛点与平台对应做法

| 现场痛点 | 平台对应做法 | 所属域 |
|---|---|---|
| 运动轴需要实时位置 / 速度闭环与多轴同步，周期确定性与抖动要求高 | EtherCAT 主站周期调度，从站 CiA402 状态机 + FOC 三环闭环，DC 分布式时钟同步 | ③ 运动控制域 |
| 现场 IO / 传感器状态分散，缺统一采集与上云通道 | STM32 终端 / RT-Thread 网关完成采集、Modbus/CAN 接入与 MQTT/HTTP 上云 | ② 现场采集域 |
| 设备状态缺统一监控界面，现场调试与远程运维依赖人工 | Qt 上位机与 i.MX6 微桌面 HMI 提供统一监控、命令下发与本地操作 | ④ 人机交互域 |
| 固件现场升级繁琐，缺可回滚的远程升级手段 | 同一 OTA 范式跨终端 / 网关 / HMI 落地：双分区跳转、分块下载、CRC 校验 | 横向能力 |
| 电池供电机型需电芯采样、保护与电量估算（二期） | BQ76930 BMS 采样、均衡、保护与 SOC 估算，预留与运动域的保护联动 | ① 电源管理域（规划） |
| 现场实物 / 状态缺统一视觉 + 语音入口，核对讲解依赖人工到场 | 松果 CAM 终端做清单驱动视觉理解、OCR 与本地规则分级、全检/定时调度、拍照问答、语音播报与异常处置闭环，屏显并经 MQTT 与 Qt 运维工作台协同；PMOD 本地反馈后续扩展 | ⑤ 边缘智能域（现场巡检与运维已落地） |
| 现场状态需本地识别与决策，减少上云依赖（二期备选） | RK3588 本地算力节点做视觉 / 状态推理，与主站算力分工 | ⑤ 边缘智能域（规划） |

### 个人贡献边界

- **本人整理与实现**：仓内应用层源码、工程定义文件与自有配置；随运动控制项目的 RK3506 底板、MIPI LCD 子板、HPM5E3Y 从站板及辅助调试板的原理图与 PCB Layout（EDA 工程未入仓，归属口径见各项目 README）。
- **沿用既有**：STM32F103 终端板、F407 网关板、i.MX6 微桌面板沿用既有原理图与外设，不主张独立画板。
- **第三方 / 采购成品**：协议栈与 SDK 本体（IgH、SSC、HPM SDK、RT-Thread、lwIP、FreeModbus、QtMqtt、paho 等）按官方渠道获取、未复制进仓；核心模组、电机、编码器为采购成品部件。
- 本仓为参考实现 / 工程样板，非量产商品固件；未上机实测的指标按参考值 / 待上机标注。

### GitHub Topics 关键词

> 发布到 GitHub 后，可将以下标签填入仓库 Topics 设置，提升按技术栈检索的曝光：

```text
embedded  stm32  freertos  rt-thread  rtos  lwip  modbus  canopen  can-fd
mqtt  iot  ethercat  industrial-ethernet  cia402  foc  motor-control
qt  lvgl  embedded-linux  ota  risc-v  hpm  i-mx6  rockchip
edge-computing  on-device-ai  buildroot  rk3588  bms  battery-management
minicpm  maixcam  pineacam  multimodal-agent  vision-language
```

## 产品总览

![DriveNexus DCP 产品分层架构总览](assets/architecture-overview.png)

```
┌─────────────────────────────────────────────────────────────────────┐
│ ⑤ 边缘智能域（松果 CAM 现场巡检与运维已落地 · RK3588 备选规划）     │
│   松果 CAM：清单巡检 · MiniCPM API · 全检/定时 · 语音/问答/处置 · MQTT │
│   RK3588（备选）：本地端侧推理 · 缺陷 / 姿态识别 · 预测性维护        │
├─────────────────────────────────────────────────────────────────────┤
│ ④ 人机交互域（一期 · L2）                                            │
│   Qt 三协议监控上位机(PC)        Qt 嵌入式微桌面(i.MX6 HMI)           │
├─────────────────────────────────────────────────────────────────────┤
│ ③ 管控与实时运动控制域（一期 · L3 · 核心）                         │
│   RK3506 主站(IgH / EtherCAT / DC)  ⇄  HPM5E3Y 从站(CiA402 + FOC) │
├─────────────────────────────────────────────────────────────────────┤
│ ② 现场采集执行域（一期 · L1）                                       │
│   STM32F103 OTA 终端            RT-Thread F407 边缘网关             │
├─────────────────────────────────────────────────────────────────────┤
│ ① 电源管理域（二期规划 · BQ76930 BMS）                              │
│   电芯电压 / 电流 / 温度采样 · 均衡 · 过充过放保护 · SOC 估算      │
├─────────────────────────────────────────────────────────────────────┤
│ 横向能力：Modbus / CAN / 以太网 / MQTT 通信族 · 跨端 OTA · 硬件设计  │
└─────────────────────────────────────────────────────────────────────┘
```

- **一期（已落地）**：②现场采集执行、④人机交互、③管控与实时运动控制三类子系统，经现场总线与网络协同；③为核心深耕部分，②④为配套佐证。
- **二期（松果 CAM 现场巡检与运维已落地；其余规划）**：⑤边缘智能域中，松果 CAM 已落地清单驱动巡检、MiniCPM 视觉 / OCR、本地规则分级、全检/定时调度、拍照问答、语音播报、异常处置闭环与动态清单下发，并与 Qt PineCAM 运维工作台完成联调；PMOD 本地外设与 ThingsBoard 为后续扩展；RK3588 作为备选本地算力节点承接端侧推理（规划）；①电源管理域为电池供电整机提供采样、保护与电量估算（规划）。各规划项接入现有通信族并入平台，不另起孤岛。
- 各域硬件平台相互独立、可独立构建；旧分层标签 L1 / L2 / L3 与上域名的对应关系见下表导航。

## 产品模块与导航

### 一期 · 已落地子系统（源码已入仓）

#### L3 · 管控与实时运动控制域（核心）

| 档位 | 子系统 | 一句话定位 | 主控 · 平台 | 核心技术 | 源码状态 |
|---|---|---|---|---|---|
| 核心候选 | [EtherCAT 主站（IgH / RK3506）](projects/ethercat-master-igh-rk3506/) | RK3506 Linux 上的 IgH 主站与实时周期控制应用 | RK3506（ARM Linux） | IgH EtherCAT Master · CoE/PDO/DC · PREEMPT_RT / Xenomai · 内核子系统驱动 | 上位应用 / 联机测试工程 / 部署配置已入仓；IgH 协议栈本体未入仓 |
| 核心候选 | [EtherCAT 伺服从站 FOC](projects/hpm-ethercat-cia402-foc/) | RISC-V 从站 CiA402 状态机 + FOC 电机闭环 | 先楫 HPM5E3Y（RISC-V） | CiA402 从站 · FOC 三环级联 · SMO/HFI 无感 · 参数辨识 · CoE/PDO/DC | 应用层例程与配置已入仓；SDK/SSC 协议栈未入仓 |

#### L1 · 现场采集执行域（配套）

| 档位 | 子系统 | 一句话定位 | 主控 · 平台 | 核心技术 | 源码状态 |
|---|---|---|---|---|---|
| 配套 | [STM32 物联网 OTA 终端](projects/stm32-modbus-mqtt-ota/) | 从 Modbus 到 MQTT/CANOpen，再到双分区 OTA 的工业终端 | STM32F103C8T6（Cortex-M3） | Modbus RTU · MQTT · CANOpen · FreeRTOS · BootLoader 双分区 OTA | 应用层源码已入仓 |
| 配套 | [RT-Thread 边缘网关](projects/stm32-rtthread-lwip-gateway/) | 本地采集 → 上云 → 远程升级的边缘网关 | STM32F407ZGT6 + RT-Thread | lwIP · FreeModbus · LVGL · ThingsBoard MQTT · HTTP OTA · FAL/EasyFlash | 应用层与板级驱动已入仓 |

#### L2 · 人机交互域（配套）

| 档位 | 子系统 | 一句话定位 | 主控 · 平台 | 核心技术 | 源码状态 |
|---|---|---|---|---|---|
| 配套 | [Qt 三协议设备监控上位机](projects/qt-modbus-can-mqtt-client/) | Modbus / CAN / MQTT 三协议统一监控上位机 | Qt 5.15（Widgets / C++） | 串口 Modbus 主站 · CAN（candle）· QtMqtt · 后台线程收发 | 上位机源码已入仓 |
| 配套 | [Qt 嵌入式微桌面](projects/qt-embedded-micro-desktop/) | 嵌入式 Linux 触摸屏桌面外壳 + 应用矩阵 + 软键盘 | i.MX6 嵌入式 Linux + Qt5 | 桌面外壳 · 应用开关管理 · 中英文软键盘输入法 · MQTT + HTTP OTA | 应用层与输入法源码已入仓 |

> **定位说明**：「核心候选」两块对应运动控制与工业以太网方向，含金量最高，建议择其一做出真机闭环与实测数据作为主攻；「配套」四块作为 MCU 固件、联网、上位机与 HMI 能力的佐证，陈述时简写。

### 二期 · 松果 CAM 现场巡检与运维已落地项与规划待入工程

> 松果 CAM 现场巡检与运维链路（板端 v3 固件、desk-v2 清单、systemd 单元与 Qt PineCAM 运维工作台）已入仓并完成实机联调；PMOD / ThingsBoard 与 RK3588、BMS 仍为规划待入，源码未到位前不计入已实现能力，待归集后按同一清洗口径补全。

| 工程 | 所属域 · 方向 | 技术栈 / 预期技术栈 | 与平台的对接 | 状态 |
|---|---|---|---|---|
| [松果 CAM 多模态巡检与运维终端](projects/pineacam-multimodal-agent/) | ⑤ 边缘智能域 · 现场巡检与运维终端（OpenBMB 套件） | 已落地：Python 3 + MaixPy、MiniCPM-V/OCR 与 VoxCPM TTS API、本地规则层、全检/定时/拍照问答/处置闭环/清单动态下发、640×480 触摸屏与语音播报、MQTT、systemd、Qt 运维工作台；后续：CPM Harness 独立工具、PMOD IO、ThingsBoard | 按 `desk-v2` 清单执行视觉 / OCR 巡检，板端规则给出 `match/review/unknown` 与 `normal/review/alert`，经 `PINECAM/UPLoad|DownLoad/<deviceId>` 与 Qt PineCAM 工作台双向联调（状态/心跳/历史同步、计划配置、异常处置、报告导出）；非实时，不占用 L3 控制周期 | **现场巡检与运维已落地并联调**（PMOD / 平台通道后续） |
| [端侧 AI 音视频边缘控制器（备选算力节点）](projects/rk3588-edge-ai-controller/) | ⑤ 边缘智能域 · RK3588 本地边缘计算 | Linux 驱动 / 设备树、Buildroot 与 Ubuntu 系统定制、端侧 AI 模型部署、音视频边缘计算 | 经以太网 / CAN 接收现场状态与视觉数据，本地推理结果下发管控层或经网络上云；与 RK3506 主站算力分工：主站管实时调度，RK3588 管非实时推理决策；板上系统与部署素材待归集 | 规划待入 |
| [BMS 电池管理系统](projects/bms-bq76930/) | ① 电源管理域 · BQ76930 电源管理 | 模拟前端采样、均衡 / 保护策略、SOC 估算、BMS 状态上报 | 经 CAN / UART / RS485 把电芯状态上报网关或主控，纳入统一监控；保护动作与运动控制域预留降功率 / 停机联动接口 | 规划待入 |

## 端到端链路

- **采集上云闭环**（② ↔ 云平台 / ④）：L1 终端 / 网关采集传感器与总线数据 → Modbus / CAN 现场总线或 MQTT 上报云平台 → L2 上位机 / 微桌面统一监控 → 下行命令经总线 / 网络解析执行。
- **运动控制闭环**（③ 主站 ⇄ 从站）：主站 IgH 周期下发位置 / 速度指令 → 从站 CiA402 状态机切换 → FOC 电流 / 速度 / 位置三环级联 → 编码器反馈回传，DC 分布式时钟同步多轴协同。
- **二期扩展链路（已落地项 + 规划）**：⑤ 边缘智能域中，松果 CAM 已落地现场巡检与运维链路——清单驱动图像 / OCR 识别、本地规则分级、全检/定时、拍照问答、语音播报、异常处置闭环与班次小结经 MQTT 与 Qt 运维工作台双向协同；PMOD 本地反馈、ThingsBoard 通道、RK3588 备选节点本地推理，以及 ① 电源管理域电池状态上报与保护联动仍为规划；各规划项经现有通信族并入一期闭环。

## 跨子系统交互矩阵

已入仓的一期子系统并非孤立 demo，按现场总线、网络上云、运动控制三类通道两两对接。下图给出对接关系与通道类型：

![跨子系统交互拓扑](assets/interaction-topology.png)

### 一、总线直连对接（协议两端源码均入仓）

| 对接双方 | 协议 · 介质 | 上行 / 下行数据 | 仓内状态 |
|---|---|---|---|
| ③ 主站 ⇄ ③ 从站 | EtherCAT CoE / PDO / SDO · 双网口 · DC 分布式时钟 | 主站 → 从站：控制字、目标位置 / 速度（CSP / CSV）；从站 → 主站：状态字、实际位置 / 速度 | 两端应用层源码入仓；IgH 协议栈、SSC 协议栈本体未入仓；本机未联机实测 |
| ④ 上位机 ⇄ ② OTA 终端 | Modbus RTU · RS485 串口 · 115200 无校验 · 从站地址 1 | 上位机轮询保持寄存器、按钮控制 LED / 蜂鸣器 / 继电器；终端回组装应答帧 | 两端源码入仓；未联机实测 |
| ④ 上位机 ⇄ ② OTA 终端 | CANOpen · CAN（candle 兼容适配器）· 对象字典 / SDO | 上位机下行 CAN 控制帧；终端 SDO 上传 / 下载应答 | 两端源码入仓；未联机实测 |

### 二、经 MQTT broker / 云平台中转（非直连，按主题互通）

| 对接双方 | 通道 | 主题 / 数据 | 仓内状态 |
|---|---|---|---|
| ② 终端 ⇄ ④ 上位机 / 微桌面 | MQTT over WiFi / 4G · 经 broker 中转 | 终端上行 `STM32V9/UPLoad/<CPUID>`；下行订阅 `STM32V9/DownLoad/<CPUID>` | 终端与上位机 / 微桌面 MQTT 客户端源码入仓；broker 未入仓；未联调 |
| ② 网关 ⇄ ④ 微桌面 / 上位机 | MQTT（paho）· ThingsBoard | telemetry 遥测、attributes 共享属性、RPC request / response | 网关与微桌面 ThingsBoard 客户端源码入仓；未联调 |
| ⑤ 松果 CAM ⇄ ④ Qt 上位机 PineCAM 页 | MQTT over Wi-Fi · 经 broker 中转 | 上行 `PINECAM/UPLoad/<deviceId>`（`check`/`patrol`/`qa`/`summary`/`state`/`heartbeat`/`checklist`/`schedule`/`config`/`ack`/`history`）；下行 `PINECAM/DownLoad/<deviceId>`（`captureNow`/`inspectAll`/`ask`/`summary`/`setTask`/`setChecklist`/`setSchedule`/`setVoice`/`ack`/`getState`/`syncHistory`） | 板端 v3 固件、desk-v2 清单与 Qt PineCAM 运维工作台已入仓；设备 `maixcam2-943c` 实机联调通过（连接状态同步 / 单项巡检 / 全检 / 问答 / 定时 / 语音 / 异常处置 / 清单下发 / 历史与报告导出） |
| ② 网关 → 现场从站 | RS485 · FreeModbus 主机轮询 | 主机周期轮询总线从站保持寄存器 | 网关主机源码入仓；被轮询从站可对应终端 Modbus 从站角色 |

### 三、OTA 固件分发（同一升级模式跨三端落地）

| 端 | 升级链路 | 仓内实现 |
|---|---|---|
| ② OTA 终端 | 服务器 / broker 下发 → BootLoader 双分区（APP1 / APP2）拷贝与跳转 | `08-boot-ota`：Boot + APP1 + APP2 三固件双区切换 |
| ② 边缘网关 | 云平台取 attributes → HTTP 分块下载 → CRC32 校验 → 写入 download 分区 | `08-rtthread-ota-http` |
| ④ 嵌入式微桌面 | MQTT attributes 取固件 URL → HTTP 下载 → CRC32 校验 → 进度 / 结果回调上报 | `Mqtt/http_ota` |

### 四、预留接口（仓内未互联联调）

- **③ 主站现场总线扩展**：RK3506 板载 CAN-FD / UART / RS485 为现场总线预留接口；仓内主站应用聚焦 EtherCAT 运动控制，未实现与 ② / ④ 总线的互联。
- **④ 两端关系**：上位机（PC Qt）与微桌面（i.MX6 Qt）同为 MQTT 客户端，经同一 broker 互通；仓内未提供点对点直连通道。
- **二期域对接（部分已实现，其余预留）**：⑤ 边缘智能域的松果 CAM 现场巡检与运维链路已按 `PINECAM/UPLoad/<deviceId>`、`PINECAM/DownLoad/<deviceId>` 与 Qt 上位机联调（见上表与项目 README）；CAM 的 PMOD / ThingsBoard、RK3588 备选算力节点以及 ① BMS 电源管理域与一期各域的桥接链路仍为规划预留，未实现。CAM 与 L3 主从站不直连 EtherCAT 总线，运动状态仅经 L1 / L2 桥接后只读展示。

> **对接口径说明**：以上配对均为工程按协议规范预留的接口。除 ③ 主从经 TwinCAT / IgH 做过联机验证、⑤ 松果 CAM 现场巡检与运维经 MQTT 与 Qt PineCAM 页实机联调外，其余跨项目组合未在本环境联机跑通；本仓不标注未实测的连通性、时延或吞吐数据，跨端联调需在对应板卡、broker 与工具链环境下另行验证。

> 各链路的接口参数、集成前置条件与分阶段联调步骤，见 [`docs/系统集成与联调路线图.md`](docs/系统集成与联调路线图.md)。

## 技术底座与知识体系

下表把基础能力模块映射到其支撑的子系统层级，形成由底层能力到上层应用的知识脉络：

| 基础模块 | 支撑层级 / 子系统 |
|---|---|
| C 语言、数据结构 | 全层编程基础 |
| C++ | ④ 人机交互域 Qt 上位机 / 嵌入式微桌面 |
| 电路设计 / PCB | ③ 主控板 / 子板与辅助调试板硬件设计；② 终端 / 网关板沿用既有原理图与外设，不含本人 PCB 工程 |
| STM32F103 HAL、STM32F407 HAL | ② 终端 / 网关固件开发 |
| Qt 图形界面开发 | ④ 交互层 |
| Linux 系统、Linux 应用开发、Linux 驱动开发 | ④ 嵌入式 Linux、③ 主站；⑤ 边缘智能域（松果 CAM 现场巡检与运维已落地） |

> 本仓收录已落地的端到端实战子系统（另列松果 CAM 现场巡检与运维已落地项与两个规划待入工程），单点练习例程不在本仓重复归集；上表用于说明各实战模块背后对应的底层能力脉络。

## 能力 — 岗位方向映射

| 岗位方向 | 对应子系统 | 可展示的核心能力 |
|---|---|---|
| 运动控制 / 电机驱动 | ③ 从站 FOC、③ EtherCAT 主站 | FOC 三环级联、有感/无感算法、参数辨识、CiA402、EtherCAT 主从站与 DC 同步 |
| 嵌入式 Linux / 驱动开发 | ③ EtherCAT 主站、④ Qt 微桌面 | 系统移植、内核子系统驱动、设备树、字符设备、实时内核 |
| MCU 固件开发 | ② OTA 终端、② RT-Thread 网关 | 外设驱动、中断/DMA、协议栈接入、FreeRTOS/RT-Thread 多任务、双分区 OTA |
| 嵌入式联网 / 物联网网关 | ② RT-Thread 网关、② OTA 终端 | lwIP、MQTT/HTTP 上云、ThingsBoard 遥测/RPC、Modbus/CAN 现场总线 |
| Qt 上位机 / 嵌入式 HMI | ④ Qt 上位机、④ Qt 微桌面 | Qt Widgets 多协议交互、后台线程与信号槽、嵌入式桌面外壳、输入法插件 |
| 边缘智能 / 端侧 AI（松果 CAM 现场巡检与运维已落地；RK3588 规划） | ⑤ 松果 CAM 多模态巡检与运维终端、RK3588 备选控制器（规划待入） | 清单驱动多模态巡检、MiniCPM 模型 API 调用、本地规则分级、全检/定时、语音播报、拍照问答、异常处置闭环与 MQTT / Qt 联调；CPM Harness 独立工具与 PMOD 外设后续扩展；RK3588 的 Linux 驱动与系统定制、本地端侧模型部署、音视频边缘计算（源码到位后展开） |
| 电池管理（规划方向） | ① BMS（规划待入） | AFE 采样、均衡与保护策略、SOC 估算（源码到位后展开） |

## 评审阅读路径

1. **1 分钟概览**：本页「产品总览」与「端到端链路」，先建立分域与全链路认知；
2. **分层导航**：按 ③ → ② → ④ 进入对应子系统 README，看硬件平台、模块划分与关键流程；
3. **关键链路**：重点读各项目「关键流程」与「难点与亮点」，理解主数据流与工程化取舍；
4. **复核源码**：按「目录结构」到 `src/` 核对模块实现。
5. **系统集成**：跨模块对接关系、接口参数与联调路径见 `docs/系统集成与联调路线图.md`。

## 能力全景

### 固件与系统
- **STM32 HAL**：外设初始化、中断、DMA、定时器、ADC、I2C、RTC、串口；裸机轮询与 FreeRTOS 多任务两种实现。
- **RT-Thread**：线程调度、设备框架、动态内存堆、ulog、板级 BSP 驱动接入。
- **嵌入式 Linux**：U-Boot / Rootfs 移植，GPIO / input / IIO / IIC / 串口 / CAN / 网卡等内核子系统驱动。
- **RISC-V MCU**：先楫 HPM5E3Y，DSP/SIMD 指令，片上 ESC 与 PHY。

### 硬件设计
- **主控板 / 子板（随 ③ 运动控制项目）**：RK3506 底板、MIPI LCD 子板、HPM5E3Y 从站主控板的原理图与 PCB Layout 由本人完成（EasyEDA 工程，未入仓）；板上核心模组、电机与编码器为采购成品部件。
- **辅助调试 / 电源板**：USBToTTL 串口板、CANable CAN 适配器（Altium，含原理图、PCB、封装库、BOM 与贴片坐标）；LogicV2 逻辑分析仪、PowerX 电源板（EasyEDA）。EDA 工程属硬件源文件，未纳入 Git 仓。

### 通信与总线
- 现场总线：Modbus RTU、CANOpen、CAN-FD、EtherCAT（主站 IgH / 从站 SSC）。
- 网络：lwIP、MQTT（paho / QtMqtt）、HTTP 客户端、ThingsBoard 遥测 / 属性 / RPC。
- 协议细节：PDO 过程数据映射、SDO 对象字典、CoE、CiA402 伺服状态机、DC 分布式时钟同步。

### 电机控制
- **FOC**：Clarke/Park、SVPWM、电流环 / 速度环 / 位置环 PI 三环级联。
- **无感方案**：滑模观测器（SMO）、方波高频注入（HFI）两种并列无感方案（归档为独立对照例程，未做在线互切）。
- **辅助算法**：离线参数辨识（磁链、Ld/Lq、相电阻）；ABZ/QEI/霍尔/多摩川/磁编反馈。

### 上位机与人机界面
- Qt Widgets：串口 / CAN / MQTT 三协议统一交互范式，信号槽 + 互斥锁 + 后台线程。
- 嵌入式 HMI：LVGL 界面、Qt 微桌面外壳、应用开关管理、中英文软键盘输入法插件。

### 升级与持久化
- BootLoader 双分区 OTA：Flash 分区拷贝、栈顶合法性校验、跳转启动。
- HTTP 分块下载固件、CRC32 整包校验；FAL 分区 + EasyFlash 参数持久化。

### 边缘智能与电源管理（松果 CAM 现场巡检与运维已落地；其余规划）
- **多模态巡检与运维终端（松果 CAM，单板视觉核验与现场巡检已落地）**：Python 3 + MaixPy 板端 agent、desk-v2 7 任务清单（含 `board_profile` 固定板卡身份识别，5 块板参考档案已部署）、1280×960 拍照与 10 帧曝光预热、MiniCPM-V / OCR 与 VoxCPM TTS API、本地规则分级、全检/定时调度、拍照问答、异常处置闭环与动态清单下发、640×480 触摸屏交互、MQTT 双向事件族与 Qt PineCAM 运维工作台联调；ROI 逐点实拍核验、实时语音对话、CPM Harness 独立工具封装、PMOD 外设与 ThingsBoard 通道为后续扩展。
- **本地边缘算力（RK3588，备选规划待入）**：端侧模型部署、视觉 / 音视频采集与推理、状态识别与预测性维护；板上系统与部署素材待归集，当前仓内无对应源码。
- **电池管理（BQ76930，规划待入）**：电芯采样、均衡、保护策略与 SOC 估算；当前仓内无对应源码。

## 依赖与版本汇总

| 类别 | 组件 | 版本 / 说明 | 获取 |
|---|---|---|---|
| MCU 固件 | STM32 HAL（F1 / F4） | 工程自带，ST 官方 HAL 库 | STM32CubeF1 / F4 |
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
| 多模态终端（现场巡检与运维已落地） | OpenBMB 模型 API、MaixPy / MaixCDK、paho-mqtt | 板端 Python 3.13 + MaixPy + paho-mqtt + MiniCPM-V / OCR / VoxCPM TTS API；PMOD / ThingsBoard 后续补齐 | ModelBest 平台 / Sipeed 官方 Wiki |
| 边缘算力（规划备选） | RK3588 SDK / 端侧推理框架 | 二期规划，源码到位后补版本与获取方式 | Rockchip 官方 / 对应框架官方 |
| 电源管理（规划） | BQ76930 AFE 驱动 | 二期规划，源码到位后补版本与获取方式 | TI 官方 |

## 快速开始

各子系统为独立工程，构建方式随目标平台而定，总体路径如下：

1. 进入对应子系统目录，阅读其 README 的「构建与烧录」小节，确认所需工具链与第三方依赖；
2. 按 README「依赖与获取」补齐 SDK / 协议栈 / 库后，在对应 IDE 或命令行工具链中打开工程构建；
3. 烧录到目标板卡后，按 README「运行样例」一节对照串口输出、界面现象或总线报文验证。

> 除 Qt 上位机已在本机 Windows + Qt 5.15 环境编译验证、松果 CAM 现场固件已在 MaixCAM2 实机部署并与 Qt 联调外，其余工程在云主机环境整理，未安装对应交叉编译工具链与目标板卡，仓内代码未经本机编译烧录；复现需在对应开发环境中补齐依赖后构建。

## 仓库结构

```
.
├── README.md                 # 本文件：产品总览、模块导航与能力矩阵
├── LICENSE                   # 代码许可声明
├── CONTRIBUTING.md            # 构建前置、代码与文档口径、提交规范
├── docs/
│   ├── 仓库规范.md            # 目录规范、源码保留/剔除规则、README 模板与写作口径
│   └── 系统集成与联调路线图.md # 跨子系统链路、接口参数、集成前置条件与分阶段联调步骤
├── assets/                   # 仓库级示意图、接线图、波形/界面截图
└── projects/
    ├── stm32-modbus-mqtt-ota/        # L1 · STM32 物联网 OTA 终端
    ├── stm32-rtthread-lwip-gateway/  # L1 · RT-Thread 边缘网关
    ├── qt-modbus-can-mqtt-client/    # L2 · Qt 三协议设备监控上位机
    ├── qt-embedded-micro-desktop/   # L2 · Qt 嵌入式微桌面
    ├── ethercat-master-igh-rk3506/   # L3 · EtherCAT 主站（IgH / RK3506）
    ├── hpm-ethercat-cia402-foc/      # L3 · EtherCAT 伺服从站 FOC
    ├── pineacam-multimodal-agent/     # ⑤ 边缘智能域 · 松果 CAM 多模态巡检与运维终端（现场已落地）
    ├── rk3588-edge-ai-controller/    # ⑤ 边缘智能域 · RK3588 本地算力备选节点（规划待入）
    └── bms-bq76930/                  # ① 电源管理域 · BQ76930 BMS（规划待入）
```

## 复现与依赖说明

- 本仓库仅纳入**应用层源码、工程定义与自有配置**；第三方依赖未复制进仓，各子系统 README 的「依赖与获取」一节注明名称、用途与官方获取方式。
- 固件类工程需在对应工具链（Keil MDK / STM32CubeIDE / RT-Thread Studio / Embedded Studio / Qt Creator）中补齐依赖后构建；除 Qt 上位机（Qt 5.15 / MinGW 编译通过）与松果 CAM 现场固件（MaixCAM2 实机部署联调）外，**STM32F103 OTA 终端 01–08 子工程已在真实 STM32F103C8T6 板完成烧录与串口启动实测**（08 BootLoader 强制升级双区拷贝已验证，期间定位并修复 `MoveCode()` 局部 1 KB 缓冲在 2 KB 启动栈上的栈溢出缺陷）；其余固件工程未经本机编译烧录。
- **源码口径**：EtherCAT 主站的 IgH 协议栈本体（master/lib/devices/examples）属第三方开源代码，未复制进仓，仓内为应用层、联机测试工程与部署配置；从站的 SSC 生成代码与 HPM MCL 电机库属 SDK/许可组件，需在官方 SDK 与 SSC Tool 环境中生成接入。
- **展示素材**：OTA 终端已附 MQTTX 订阅参考图与串口实测汇总日志（`projects/stm32-modbus-mqtt-ota/assets/`）；RT-Thread 网关、EtherCAT 主站与从站 FOC 子系统已附板卡实物 / 屏显 / 协议拓扑 / 联机调试截图（见各项目 `assets/`）；Qt 上位机 PineCAM 页与微桌面未在仓内附运行主界面截图，暂以架构、源码结构与命令样例为说明依据，未配图处不臆造运行画面。

## 写作与质量口径

- 客观陈述实现与参数，未实际验证的性能指标不予标注；文档与源码一一对应。
- 中文为主，代码标识符、协议名、芯片名保留原文；源码文件名沿用工程原名以保持可追溯。
- 大体积二进制固件、系统镜像、安装包与编译产物不入仓。
- 二期规划工程只记录场景职责、预期技术栈与对接接口，不写未实现的功能与未实测的指标。
