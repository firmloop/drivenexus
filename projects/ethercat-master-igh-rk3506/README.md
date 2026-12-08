# EtherCAT 主站（IgH / RK3506 Linux 实时周期控制）

## 项目简介

> 所属层级：**L3 · 管控与实时运动控制域**（总线主控、IgH 周期交换、运动指令下发，与从站 FOC 配对）
>
> 跨系统对接关系与配对接口见根目录 README「跨子系统交互矩阵」。

基于 **瑞芯微 RK3506（ARM Linux）** 的 EtherCAT 主站控制器实战，覆盖从硬件电路设计、Linux 系统移植、各类内核子系统驱动开发，到 **IgH EtherCAT 主站协议栈移植** 与主站侧电机控制应用的完整链路。主站经以太网以周期过程数据（PDO）与从站伺服/驱动器通信，配合实时内核、CPU 亲和绑定与网卡 offload 关闭降低周期抖动；控制周期与抖动以联机实测为准，参考值见下文「实时性」一节。

本仓库已纳入的主站应用层与移植工程代码：主站上位应用（LVGL 界面 + 后端适配 + 实时守护）、IgH 联机测试工程与主站部署配置；IgH 协议栈本体、RK3506 SDK 内核/BSP 等第三方与平台代码按仓库规范不纳入 Git。

## 应用场景与痛点

面向多轴伺服的自动化专机、分拣 / 装配工位与运动平台：主控需要按确定周期向各轴下发位置 / 速度指令并回收轴状态，多轴同步对周期抖动敏感，通用 Linux 的实时性往往不足。本主站运行 PREEMPT_RT（可选 Xenomai + Cobalt），经 IgH 按周期交换 PDO，通过 CPU 亲和绑定、关闭网卡 offload 压低周期抖动，与从站 CiA402 伺服配对构成实时运动控制层。

## 硬件 / 平台

| 项 | 内容 |
|---|---|
| 主控 | RK3506，3×Cortex-A7 + Cortex-M0 多核异构（AMP），22 nm，工业级 |
| 网络 | 2 路百兆以太网（支持 IEEE 1588 精确时间同步），供 EtherCAT 主站 |
| 现场总线 | 2 路 CAN-FD（5 Mbps）、6 路 UART、RS232 / RS485 |
| 软件 | Linux Kernel 6.1 / Buildroot / Yocto / Ubuntu，RT-Thread 可选 |
| 实时方案 | PREEMPT_RT 全可抢占内核；Xenomai + Cobalt 双核硬实时 |

> **硬件归属**：RK3506 底板与 MIPI LCD 子板的原理图与 PCB Layout 由本人完成（EasyEDA 工程 `RK3506V13.epru`、`MIPILCDV1.epru`）；EDA 工程属硬件源文件且体积较大，未纳入本 Git 仓，仓内仅保留应用层固件、联机测试工程与部署配置。板上 SOM3506 为采购成品核心模组，非本人设计。

![RK3506 V1 底板实物与接口标注（双 PHY、WiFi/BT、4G、RS232/RS485/CAN、MIPI LCD、SD 卡、USB）](assets/board-rk3506-v1.png)

## 板载接口（原理图 RK3506V13 印证）

> 板级引脚在设备树 / BSP 层配置；下表为底板原理图上的接口类别与网络名，芯片 / 模组型号取自工程内联器件库。

| 类别 | 接口 / 网络（原理图标注） | 说明 |
|---|---|---|
| 主控模组 | SOM3506 核心板（M1，RK3506 模组） | AMP 多核异构 |
| 以太网 | RMII0 / RMII1 双路：MDC / MDIO / CLK / RSTN / RXD0–1 / RXDVCRS / TXD0–1 / TXEN，RJ45 变压器差分对 LAN0 | EtherCAT 主站链路 + 备用网口 |
| 现场总线 | CAN0 / CAN1（TX / RX）；RS485 ×2（SP3485 收发）；RS232 ×2（贝岭 BL13232 收发，TSSOP-16） | 工业现场总线扩展 |
| 串口 | UART0 调试口；UART1 / UART2 / UART3 / UART4（UART3 / UART4 带 RTSN） | 调试与串口模组 |
| USB | USB OTG0（DP / DN / ID / VBUSDET）+ USB HUB 扩展 HUB_DM / DP1–4 | 外设接入 |
| 显示 | MIPI DSI TX（CLK / D0 / D1 差分）+ LCD_PWM / PWREN / RST_L；外接 MIPI LCD 子板（MIPILCDV1，含 I²C 触摸 TP_SCL / SDA / INT / RST、背光与屏偏压） | 触摸屏 HMI |
| 存储 | SDMMC 卡槽（CMD / CLK / D0–3 / DET_L）；eMMC / NAND 位于 SOM3506 核心板 | 根文件系统与数据 |
| 音频 | MICP / MICN 麦克风输入、SPK_CTRL 喇叭功放控制 | 音频输入输出 |
| 无线 | 预留 WIFI / BT、星闪（SLE）模组位与 4G 模组接口、RTC | 无线联网扩展 |
| 防护 | 接口 ESD 防护阵列（5V / 15V 截止） | 板级保护 |

## 板载器件（原理图 RK3506V13 印证）

> 型号取自 `.epru` 工程内联器件库；阻容、连接器、电感、晶振等无源件按类别归并，不逐件列出。

| 类别 | 型号 | 厂商 / 封装 | 用途 |
|---|---|---|---|
| SoC / 核心板 | RK3506-260707；SOM3506 / SOM3506-128P | 瑞芯微 / 核心板模组 | 主控与核心板 |
| 以太网 PHY | YT8512C | 裕太微 Motorcomm | 百兆 RMII 以太网 PHY ×2 |
| 网口变压器 | G2406S | — | RJ45 网络变压器 |
| 4G 模组 | ML307R-DL | 中移物联 Chinamobile | Cat.1 蜂窝模组 |
| CAN 收发器 | SIT1051AT/3 | 芯力特 SIT | CAN 总线收发 |
| RS232 收发器 | BL13232ETS | 上海贝岭 BL，TSSOP-16 | RS232 电平转换 |
| RS485 收发器 | SP3485EN-L/TR；HD588E | —，SOP-8 | RS485 / 422 收发 ×2 |
| USB 转串口 | CH340E | 沁恒 WCH | 调试串口 |
| USB 集线器 | CH334H | 沁恒 WCH | USB HUB 扩展 |
| 音频功放 | NS4150B | — | 喇叭功放 |
| 麦克风 | MIC-4013-G | — | 板载麦克风输入 |
| RTC | HYM8563S | — | 实时时钟（配 32.768 kHz 晶振） |
| DC-DC / 电源 | ETA2808E8A、ETA28331E8A、ETA3417S2F；ETA6280S2F；UPZ1608 功率电感 | 钰泰 ETA | 电源轨与负载开关 |
| 保护器件 | BST23C152V、SMBJ33A、SMD1812 自恢复保险 | — | TVS / ESD / 过流保护 |
| 连接器 | USB-A、Type-C 16P / 6P、DC-044A 电源座、FPC 30P、2×20 排针、按键、LED、测试点 | — | 板级连接与人机 |

## 技术栈

- 嵌入式 Linux：U-Boot / Bootloader、Rootfs（BusyBox / Buildroot）、设备树
- 内核驱动：GPIO、input、IIO(ADC)、IIC、串口、CAN、SD、USB、网卡、LCD 子系统
- 实时通信：IgH EtherCAT Master，CoE（CANopen over EtherCAT）、PDO 过程数据、SDO 配置、分布式时钟（DC）
- 用户态应用：LVGL8 上位界面、Unix Socket 前后端分离架构、CSP 位置模式、CiA402 状态机解析
- 实时调优：CPU 亲和性绑定、中断亲和、SCHED_FIFO 优先级、PM QoS 延迟抑制、网卡 offload 关闭
- 核间通信：RPMsg（AMP 架构下 Linux 核与 RTOS/裸机核协作）

## 系统架构

```
┌────────────────────────────────────────────────────────┐
│ 主站应用层   LVGL 界面 · 后端协议适配 · 状态监控/指令下发  │
├────────────────────────────────────────────────────────┤
│ EtherCAT 层  IgH Master · CoE/PDO/SDO · 分布式时钟 DC    │
├────────────────────────────────────────────────────────┤
│ 实时内核     PREEMPT_RT / Xenomai · SCHED_FIFO/RR 调度    │
├────────────────────────────────────────────────────────┤
│ Linux 系统   Kernel 6.1 · 设备树 · 各类子系统驱动          │
├────────────────────────────────────────────────────────┤
│ 硬件 RK3506  双以太网 · CAN-FD · UART · ADC · LCD ...     │
└────────────────────────────────────────────────────────┘
```

![EtherCAT 主站—多从站网络拓扑与分布式时钟（DC）同步时序](assets/ethercat-topology-dc.png)

## 源码模块

### `motor_demo/` — 主站上位应用

前后端分离的单轴伺服主站应用：LVGL 前端经 Unix Socket 向后端请求状态、下发运动指令，后端对接底层伺服驱动完成 IgH 周期交换。

| 文件 / 目录 | 职责 |
|---|---|
| `servo_ui.c` | LVGL 前端：仪表盘、状态面板，定时轮询后端状态并刷新界面 |
| `servo_backend.c` | 后端协议适配层：把 UI Socket 协议接到底层伺服驱动，管理启动接管、状态快照与周期交换 |
| `Rockchip_MADHT1505BA1.c/.h` | 伺服底层驱动：IgH Master 句柄、PDO 映射、实时周期线程、DC 同步、目标位置交换与状态读取 |
| `servo_protocol.h` | UI ↔ 后端 Socket 协议：命令字、运动模式、状态字、编码器/电子齿轮比、周期频率、抖动统计 |
| `ethercat_master_ioctl.h` | IgH 主站 ioctl 命令与域状态定义头文件 |
| `CMakeLists.txt` | `motor_demo` 前端 / 后端 / 状态转储 / 实时守护的 CMake 构建入口 |
| `servo_state_dump.c` | CiA402 状态字解析与状态转储工具，输出各轴就绪/使能/到位/故障等状态 |
| `cpu_dma_latency_keeper.c` | PM QoS 守护：持续占用 `/dev/cpu_dma_latency` 写 0，抑制 CPU 进入 C-State 带来的唤醒延迟 |
| `ui_scaler.c/.h` | 界面缩放适配工具；`timestamp.c/.h` 周期/状态时间戳工具 |
| `ml_label.c/.h`、`main.h` | 界面标签控件与公共宏定义 |
| `S09servo_backend` | SysV init 脚本：PM QoS、workqueue/网卡/中断亲和预置、加载主站模块、拉起后端、链路守护 |
| `S10lv_demo` | SysV init 脚本：等待 DRM 节点就绪后绑定指定 CPU 启动 LVGL 界面 |
| `deprecated/` | 早期单文件位置/速度控制实验归档，仅作历史参考，不参与当前构建 |

### `igh_demo/` — IgH 主站联机测试工程

脱离上位界面的命令行联机测试程序，用于验证主站扫描、PDO 交换与单/双轴周期控制。

| 文件 | 职责 |
|---|---|
| `rk_test.c` | 单轴主站周期收发测试，绑定 CPU、注册信号退出与主站去初始化 |
| `rk_test_two.c` | 双轴联调测试，结构同单轴工程 |
| `ec_master_test_RK3568_MADHT1505BA1.c` | 主站联机对照测试工程（含命令行参数解析、实时统计） |
| `ec_master_test_RK3568_MADHT1505BA1_ras.c` | 上述工程的 ras 对照变体 |
| `Rockchip_MADHT1505BA1.c/.h` | 基础版伺服适配（配合测试工程，与 `motor_demo` 内增强版分属不同工程） |
| `build.sh` | 交叉编译脚本，链接 IgH `ethercat` 库与线程库（编译器前缀已对齐 armhf，SDK prebuilts 路径见「构建与部署」注记） |

### `deploy/` — 主站部署配置

IgH 主站在目标板上的服务与网络配置参考。

| 文件 | 职责 |
|---|---|
| `ethercat.conf` | 主站配置：主站网卡（MAC/接口名）、设备模块、模块选项 |
| `init.d/ethercat.in` | SysV init 启动脚本模板 |
| `ethercat.service.in` | systemd 服务单元模板（oneshot，随 multi-user.target 启动） |
| `ethercatctl.in` | 主站启停控制脚本 |
| `ifup-eoe.sh` | EoE（EtherCAT over Ethernet）网络接口 up 脚本 |
| `ethercat.bash_completion` | `ethercat` 命令行补全 |
| `Makefile.am` | 部署配置 automake 构建描述 |

## 关键流程

1. **实时环境预置**：开机由 PM QoS 守护抑制 CPU 唤醒延迟；脚本预置 workqueue 亲和、关闭网卡 GRO/GSO/TSO/LRO 与 EEE，配置网卡收发队列与中断亲和。
2. **加载主站模块**：加载 `ec_master.ko` 与 `ec_stmmac`（原生以太网驱动）或 `ec_generic`（通用驱动）设备模块，绑定主站网卡；链路状态稳定后再进入应用。
3. **后端周期交换**：`servo_backend` 进入实时周期线程，完成 PDO 过程数据交换、DC 同步与 CSP 位置指令下发，刷新状态快照（位置/目标/状态字/工作计数器/抖动等）。
4. **界面交互**：`servo_ui` 经 `/run/servo_backend.sock` 请求状态、下发点动/回零/正反转等指令，LVGL 定时刷新仪表盘与状态面板。
5. **链路守护与回落**：后台链路守护持续检测网卡载波；掉线超阈值时停止后端并卸载主站模块，恢复后重新拉起。

## 能力阶段划分

| 阶段 | 能力域 | 内容 |
|---|---|---|
| 硬件设计 | 原理图与 PCB | RK3506 底板原理图（电源 / 以太网 / RS232 / RS485 / CAN）与 PCB Layout |
| 处理器与平台 | 架构与启动 | RK3506 处理器架构、开发平台介绍、核心板与启动方式 |
| SDK 与系统移植 | 系统软件 | SDK 软件架构、Bootloader 开发、Rootfs 开发 |
| 内核驱动 | 子系统驱动 | GPIO / input / IIO(ADC) / IIC / 串口 / CAN / SD / USB / 网卡 / LCD 子系统驱动 |
| 总线协议 | EtherCAT 基础 | EtherCAT 概述、以太网 vs EtherCAT、帧结构与通讯速度 |
| 主站协议栈 | IgH 移植 | IgH 主站源码结构、IgH 主站移植与联机测试 |
| 主站应用 | 电机控制 | 主站电机控制实现（AI 编码辅助环境 + 主站控制程序） |

## 关键要点

### EtherCAT 协议
- 开放架构工业以太网，确定性实时总线；报文在从站间「飞越（on-the-fly）」处理，仅用以太网第 1、2 层传递数据，时延低、层次少；
- 主站周期收发过程数据（PDO），经 SDO 配置从站对象字典，DC 实现多从站同步。

### 实时性
- RK3506 AMP 架构可由 A7 核跑 Linux、另核跑 RTOS/裸机，经 RPMsg 分工；
- 参考值：协议栈优化后 1 ms 控制周期抖动约 90 µs（<10%）；该项为参考值，非本机实测，联调时以实际周期与抖动测量为准。

### IgH 主站移植
- 基于开源 IgH EtherCAT Master，适配 RK3506 以太网网卡；
- 编译安装主站模块与用户态工具，联机扫描从站、加载 ESI/XML 描述、映射 PDO 过程数据。

## 接口与内部连接

| 接口 / 链路 | 用途 | 位置 |
|---|---|---|
| 以太网口 | EtherCAT 主站链路，IgH 周期 PDO 过程数据交换与 DC 同步 | `deploy/ethercat.conf` 绑定主站网卡 |
| Unix Socket | 前端 LVGL 与后端 `servo_backend` 间状态请求 / 指令下发（`/run/servo_backend.sock`） | `servo_protocol.h` |
| CAN-FD / UART / RS232 / RS485 | 板级现场总线与串口扩展（按原理图与设备树配置） | 硬件平台层 |
| `/dev/cpu_dma_latency` | PM QoS 守护接口，抑制 C-State 唤醒延迟 | `cpu_dma_latency_keeper.c` |

## 目录结构

```
src/
├── motor_demo/                 # 主站上位应用（UI + 后端 + 实时守护 + init 脚本）
│   ├── servo_ui.c              # LVGL 前端
│   ├── servo_backend.c         # 后端协议适配
│   ├── Rockchip_MADHT1505BA1.c/.h  # 伺服底层驱动
│   ├── servo_protocol.h        # Socket 协议定义
│   ├── servo_state_dump.c      # CiA402 状态转储工具
│   ├── cpu_dma_latency_keeper.c# PM QoS 延迟守护
│   ├── ui_scaler.c/.h          # 界面缩放适配
│   ├── timestamp.c/.h           # 时间戳工具
│   ├── ml_label.c/.h、main.h    # 标签控件与公共定义
│   ├── S09servo_backend         # 后端开机自启脚本
│   ├── S10lv_demo               # 界面开机自启脚本
│   ├── resource/                # 界面图标资源（字体需在目标板工程自备）
│   └── deprecated/              # 早期控制实验归档
├── igh_demo/                   # IgH 主站联机测试工程
│   ├── rk_test.c / rk_test_two.c
│   ├── ec_master_test_*.c
│   ├── Rockchip_MADHT1505BA1.c/.h
│   └── build.sh
├── deploy/                     # 主站部署配置
│   ├── ethercat.conf
│   ├── init.d/ethercat.in
│   ├── ethercat.service.in / ethercatctl.in
│   ├── ifup-eoe.sh
│   └── ethercat.bash_completion
└── notes/                      # 移植落地备忘与概念对照
```

## 构建与部署

| 项 | 内容 |
|---|---|
| 工具链 | `arm-none-linux-gnueabihf` 交叉工具链（armhf，ARMv7-A 32 位，gcc-arm-10.3，随 RK3506 SDK prebuilts 提供）；CMake 3.8+ |
| 目标平台 | RK3506 ARM Linux（Kernel 6.1，PREEMPT_RT / Xenomai 可选） |
| 前置依赖 | IgH EtherCAT Master 用户态库（`ecrt.h` / `libethercat.so`）、LVGL8 |

**构建步骤**
1. 准备 RK3506 SDK 与 IgH 主站用户态库，设置 `IGH_ETHERCAT_PREFIX` 指向 IgH 安装目录；
2. `motor_demo` 经 CMake 构建 UI、`servo_backend`、状态转储工具与实时守护；`igh_demo` 可直接用 `build.sh` 调用交叉 gcc 编译联机测试程序。

   > 注：`igh_demo/build.sh` 编译器前缀已对齐为 SDK 内 `arm-none-linux-gnueabihf-gcc`（armhf，ARMv7-A 32 位）；脚本内 SDK prebuilts 目录路径需上机按实际 RK3506 SDK 填写，仓内无该工具链、未编译验证。
3. 将可执行程序与配置部署到目标根文件系统，加载 `ec_master.ko` 与 `ec_stmmac` / `ec_generic` 设备模块后启动后端与界面。

**运行样例**
- **主站扫描**：模块加载后用 `ethercat` 命令扫描总线上从站，核对从站个数、PDO 映射与链路状态。
- **周期交换**：后端进入实时周期线程，按 2 kHz / 4 kHz 控制频率档位（默认 2 kHz，可经 `SERVO_BACKEND_CYCLE_PROFILE` 环境变量在 `2k` / `4k` 间切换）完成 PDO 过程数据交换、DC 同步与 CSP 位置指令下发，状态快照回传 UI。
- **界面交互**：LVGL 前端经 Unix Socket 请求状态、下发点动 / 回零 / 正反转指令；链路守护检测掉线后回落并卸载模块。

## 依赖与获取

| 依赖 | 说明 | 获取 |
|---|---|---|
| IgH EtherCAT Master | 开源主站协议栈（`ecrt.h`、`libethercat.so`、内核模块） | IgH 官方源码（第三方本体未纳入本仓库） |
| LVGL 8 | 上位界面图形库 | LVGL 官方（端口初始化代码随板级 BSP 提供） |
| RK3506 SDK / BSP | 内核、设备树、驱动与启动镜像 | RK3506 官方 SDK |
| 实时补丁 | PREEMPT_RT / Xenomai 内核补丁 | 对应内核版本 |
| 交叉工具链 | `arm-none-linux-gnueabihf` gcc-arm-10.3（armhf 32 位） | Rockchip SDK 预编译工具链 |

## 设计取舍

- **前后端分离**：LVGL 前端经 Unix Socket 向后端请求状态、下发指令；后端实时周期线程专注 PDO 交换与 DC 同步，界面与实时任务解耦，便于独立调试与替换前端。
- **实时内核选型**：以 PREEMPT_RT 全可抢占内核为主线方案，任务按 `SCHED_FIFO/RR` 调度；文档另评估 Xenomai + Cobalt 双核硬实时路线作为对比。
- **工程分层**：`motor_demo` 上位应用、`igh_demo` 命令行联机测试工程、`deploy/` 部署配置三者分离，便于分别验证总线驱动、周期控制与现场部署。
- **CPU 亲和绑定**：实时周期线程绑定指定 CPU 核心，减少调度迁移对周期抖动的影响。

## 异常与容错

**源码已实现的校验与错误处理：**
- **状态检查**：`check_master_state` / `check_slave_config_states` / `check_domain_state` 周期核对主站、从站配置与过程数据域状态。
- **过程数据采集**：PDO 注册错误码（`0x603f`）与跟随误差（`0x60f4`）实际值，供后端状态快照与上层监控。
- **初始化与退出**：创建域、激活主站、绑定域数据等步骤失败打印日志；退出时经 `MADHT1505BA1_master_deinit` 释放主站资源并去初始化。

**本工程未实现、属后续可扩展项：**
- 总线掉线后的状态恢复与重连策略；周期超时、抖动超阈值的在线告警与降级处理。工程源码未体现，不作为已实现能力陈述。

## 难点与亮点

- **跨层完整链路**：从原理图、系统移植、内核驱动一路到工业以太网主站应用，覆盖嵌入式 Linux 工程师完整技能面；
- **前后端分离主站应用**：界面与实时后端经 Socket 解耦，后端专注 IgH 周期交换与状态快照，界面专注展示与指令下发；
- **面向确定性的实时调优**：CPU/中断亲和、RT-FIFO 优先级、PM QoS、网卡 offload 关闭与链路守护，构成一套可落地的主站实时工程实践；
- **异构 + 实时**：AMP 多核分工配合实时内核，面向确定性运动控制场景；
- **工业总线主站**：IgH 主站移植、PDO/SDO/DC 配置，是多轴运动控制系统的上位核心。

## 个人贡献边界

- **本人整理与实现**：主站上位应用（LVGL 前端、`servo_backend` 后端适配、实时守护、状态转储工具）、IgH 联机测试工程、部署配置与驱动接入整理；板级原理图与 PCB 归属见「硬件 / 平台」。
- **第三方 / SDK 本体**：IgH 主站协议栈、LVGL 图形库、RK3506 SDK/BSP、实时内核补丁本体未入仓，按官方渠道获取。
- **辅助环境**：主站控制程序在 AI 编码辅助环境下编写，架构、接口与调试由本人核对定稿；不表述为自动生成。
- **采购成品**：SOM3506 核心模组为采购部件，非本人设计。

## 验证方法与预期结果

| 验证项 | 方法 / 工具 | 通过判据与预期现象 | 状态 |
|---|---|---|---|
| 主站扫描 | `ethercat` 命令扫描总线 | 从站个数、型号与 PDO 映射和配置一致，链路状态正常 | 待上机复测 |
| 周期交换 | 后端实时周期线程日志 / 状态快照 | 按 2k / 4k 档位周期交换 PDO，DC 同步建立，状态字、实际位置 / 速度回传 | 待上机复测 |
| 界面交互 | LVGL 前端经 Unix Socket 下发指令 | 点动 / 回零 / 正反转指令送达后端，状态快照刷新 | 待上机复测 |
| 周期与抖动 | 日志时间戳 / 示波器测量控制周期 | 实测周期与抖动回填；参考值 1 ms 周期抖动约 90 µs 非本机实测 | 待上机测量 |

## 故障排查记录

> 记录真实遇到或归档核查出的问题，按"现象 → 定位 → 现状 / 处理"归档；未解决项不写成已修复。

- **联机测试工程工具链前缀（已对齐命名，待上机构建）**
  - 现象：`igh_demo/build.sh` 原工具链路径与编译器写 `aarch64-none-linux-gnu-gcc`（沿用自 RK3568 对照工程）。
  - 定位：RK3506 为 ARMv7-A 32 位 armhf 平台，应使用 SDK 内 `arm-none-linux-gnueabihf-gcc`。
  - 现状：脚本编译器前缀已替换为 `arm-none-linux-gnueabihf-`，PATH 注释改为指向 SDK 的 arm 工具链目录；SDK prebuilts 具体目录名仍需上机按实际 RK3506 SDK 路径填写。仓内无该工具链，未编译验证。
- **调试环境变量名拼写（已修正）**
  - 现象：`Rockchip_MADHT1505BA1.c` 读取的调试开关环境变量原写作 `RKOCKCHIP_MADHT1505BA1_DEBUG`。
  - 定位：应为 `ROCKCHIP_...`；`motor_demo` 与 `igh_demo` 两份同名文件均存在该拼写。
  - 现状：两份文件中的 `getenv` 与提示串已统一改为 `ROCKCHIP_MADHT1505BA1_DEBUG`；仅调试开关用途，不影响主链路。

## 实测证据与待补素材

- **已有素材**：RK3506 V1 底板实物与接口标注图（`assets/board-rk3506-v1.png`）。
- **待上机补充**：主站扫描结果截图、周期交换与 DC 同步日志、单 / 双轴联机运行现象、控制周期与抖动实测波形；证据回填后与「验证方法」表对应。

## 已知限制与后续计划

- 除既有经 TwinCAT / IgH 做过的联机验证外，其余周期交换与界面链路未在本环境真机跑通；连通性、时延、抖动以实际上机测量为准。
- 总线掉线后的状态恢复 / 重连策略、周期超时与抖动超阈值告警降级未实现，属后续可扩展项。
- 后续：补真机闭环实测数据；视需要接入从站运动状态上报 L2 的桥接通道。
