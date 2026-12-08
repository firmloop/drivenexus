# EtherCAT 伺服从站 FOC（HPM5E3Y / CiA402 · 有感/无感算法）

## 项目简介

> 所属层级：**L3 · 管控与实时运动控制域**（伺服执行端，CiA402 状态机 + FOC 闭环，挂主站总线）
>
> 跨系统对接关系与配对接口见根目录 README「跨子系统交互矩阵」。

基于 **先楫 HPM5E3Y（RISC-V）** 单芯片的 EtherCAT 从站伺服驱动器：片内集成 EtherCAT 从站控制器（ESC）与双百兆 PHY，MCU 内完成电流采样、FOC 运算与 PWM 输出，经 **CiA402 协议** 挂到 EtherCAT 总线，由主站（TwinCAT 等）以 CSP/CSV 模式控制。项目覆盖硬件电源与接口设计、FOC 算法（有感 / 滑模无感 / 高频注入无感 / 参数辨识）、CoE 与 PDO 映射、DC 分布式时钟同步；工程提供真实电机 FOC 与虚拟电机通信仿真两种模式，联机验证情况见下文「运行验证」一节。

## 应用场景与痛点

面向挂在 EtherCAT 总线上的伺服执行节点——电机驱动器 / 关节转轴：节点需要按主站指令完成力矩、速度或位置闭环，符合 CiA402 状态机并以 CSP / CSV 等模式接收指令，同时处理有感与无感 FOC。本从站在片上完成电流采样、FOC 运算与 PWM 输出，经 CoE 与 PDO 映射挂到总线，配合 DC 分布式时钟与主站同步。

## 硬件 / 平台

| 项 | 内容 |
|---|---|
| 主控 | 先楫 HPM5E3Y（HPM5E00 系列），32 位 RISC-V 单核，RV32-IMAFDCBP，DSP + SIMD，最高 480 MHz |
| 片上存储 | 1 MB Flash，544 KB SRAM；安全启动、AES/SHA、TRNG |
| EtherCAT | 内置 ESC，3 端口；片内合封 2 颗百兆 MII PHY，直连网络变压器 |
| 以太网 | 千兆以太网控制器（1 千兆 MAC + 2 百兆 PHY） |
| 模拟前端 | 2×16 bit SAR ADC（2 MSPS，12 bit 精度时可达 4 MSPS，多通道同步采样），硬件 Sinc3 滤波器，隔离 ΔΣ 接口 |
| 功率/反馈 | 高分辨率互补 PWM（死区插入、触发 ADC）；ABZ/QEI 正交编码器、霍尔、多摩川接口、AS5600 I²C 磁编码器 |
| 电机 | 雷赛 BLM57050-1000 无刷电机（例程默认） |
| 工具链 | Segger Embedded Studio、HPM SDK（CMake / Ninja）、SSC Tool、vofa+ 上位机 |

> **硬件归属**：HPM5E3Y 从站主控板的原理图与 PCB Layout 由本人完成（EasyEDA Pro 工程 `HPM5E3Y.eprj2`）；EDA 工程体积超出 Git 收录上限且属硬件源文件，未纳入本仓，仓内仅保留应用层例程、配置与文档。电机、编码器等为外接成品部件，非本人设计。

## 板载器件（原理图印证，HPM5E3Y-V11）

| 类别 | 器件 |
|---|---|
| 主控 | 先楫 HPM5E3YIVK1（HPM5E3Y，RISC-V） |
| 电源 | LMR16030（输入→12V）、TPS563201×3（12V→5V、5V→3.3V_SYS、5V→1.2V 内核）、TPS7A2033 模拟电源、OPA333 1.65V 电压跟随器 |
| 通信 | 双百兆 PHY + HR915200C 双口 RJ45 集成网络变压器、SIT1042AQT/3 CANFD 收发器、SP3485EN-L/TR RS485 收发器、CH340E USB 转串口 |
| 功率驱动 | FD6288T 三相半桥栅极驱动、DON50N06 MOSFET×6（三相上下桥）、RS624XQ 四运算电流采样运放、5 mΩ 采样电阻 |
| 反馈 | ABZ/霍尔编码器座、I²C 磁编码器座、SPI 编码器座、多摩川 RS485 编码器座、AS5600 I²C 磁编码器、NTC 温度采样 |
| 人机 / 调试 | Type-C USB（下载/串口）、JTAG 仿真口、按键×4、状态指示灯×2 |

## 关键接口与引脚（原理图标注）

| 功能 | 引脚 / 信号 | 说明 |
|---|---|---|
| EtherCAT PHY0 | PA20/PA21（RX N/P）、PA22/PA23（TX N/P） | 第一路从站链路 |
| EtherCAT PHY1 | PA16/PA17（RX N/P）、PA18/PA19（TX N/P） | 第二路从站链路 |
| CANFD | PF08（MCAN2_TXD）、PF09（MCAN2_RXD） | SIT1042AQT/3 收发器 |
| I²C 编码器 | PF12（I2C1_SDA）、PF13（I2C1_SCL） | AS5600 磁编码器等 |
| SPI 编码器 | PC10（SPI1_SCLK）、PC11（SPI1_CS0）、PC12（SPI1_MISO）、PC13（SPI1_MOSI） | 正交/磁编接口 |
| 多摩川（RS485） | PC08（UART2_TXD）、PC09（UART2_RXD） | SP3485EN-L/TR 收发器 |
| 调试串口 | PA00（UART0_TXD）、PA01（UART0_RXD） | CH340E 转 USB |
| JTAG | PA04（TDO）、PA05（TDI）、PA06（TCK）、PA07（TMS） | 在线仿真调试 |
| 电机 PWM | PD00/HIN1、PD01/LIN1、PD02/HIN2、PD03/LIN2、PD04/HIN3、PD05/LIN3 | 三相半桥互补驱动 |
| 电流采样 | IA=PF20、IB=PF22、IC=PF19 | 三相相电流差分采样 |
| 电压 / 温度 | VA=PF14、VB=PF21、VC=PF18（三相相电压）；VBUS=PF23（母线）、COM=PF24（中性点）；NTC=PF16 | 三相相电压、母线、中性点与温度采样 |
| 霍尔 / ABZ | PF07（QEI_A）、PF06（QEI_B）、PF05（QEI_Z） | 正交编码器 / 霍尔反馈 |

## 技术栈

- 控制算法：FOC 磁场定向、SVPWM、电流环 / 速度环 / 位置环 PI、前馈与滤波
- 无感方案：滑模观测器（SMO）、方波高频注入（HFI）两种并列对照例程（归档为独立工程，未做在线互切）
- 现场总线：EtherCAT 从站（Beckhoff SSC 协议栈）、CoE（CANopen over EtherCAT）、PDO 过程数据、CiA402 伺服状态机、DC 同步
- 电机库：HPM MCL（电机控制库，SDK 第三方组件）
- 反馈：ABZ / QEI / 霍尔 / 多摩川 / AS5600 磁编

## 系统架构

```
┌──────────────────────────────────────────────────────────┐
│ 主站侧  TwinCAT NC 轴：CSP 位置 / CSV 速度 · DC 同步          │
├──────────────────────────────────────────────────────────┤
│ 从站协议  SSC 栈 · CoE/PDO/SDO · CiA402 状态机 · EEPROM     │
├──────────────────────────────────────────────────────────┤
│ 控制核心  FOC：电流环 → 速度环 → 位置环 · SVPWM · 观测器      │
├──────────────────────────────────────────────────────────┤
│ 片上外设  ADC 采样 · PWM 互补输出 · 编码器/霍尔接口 · ESC/PHY │
└──────────────────────────────────────────────────────────┘
```

## 源码模块

### `ecat_cia402` — EtherCAT CiA402 从站 FOC 主工程

| 文件 | 职责 |
|---|---|
| `ecat_cia402.c` | 主程序：`CiA402_Init()` 初始化，进入 CiA402 状态机循环，对接 FOC 电机接口 |
| `ecat_config.h` / `user_config.h` | 从站与应用配置 |
| `motor/bldc_foc.c/.h` | 内嵌 FOC 电机控制：电流环 / 速度环 / 位置环初始化与设定、实际速度/位置读取、使能/失能 |
| `motor/mcl_app_config.h` | MCL 电机应用配置 |
| `SSC/Config/*.xml` | SSC Tool 从站配置文件 |
| `SSC/ESI/*.xml` | 从站 ESI 设备描述（导入主站） |
| `SSC/ssc_cia402.patch` | 向 SSC 生成代码补充电机控制逻辑的补丁 |
| `doc/` | SSC 建工程、TwinCAT 扫描 / NC 轴 / CSP·CSV / DC 配置截图 |

### `motor_ctrl/` — FOC 算法对照例程

| 例程 | 算法 / 反馈 | 说明 |
|---|---|---|
| `bldc_foc` | 有感 FOC，ABZ/QEI | 硬/软电流环，电流环 → 速度环 → 位置环三环级联 |
| `bldc_block` | 梯形波方波，HALL/QEI | 速度 PID 闭环，正反转，FOC 对照基线 |
| `bldc_smc` | 无感，滑模观测器（SMO） | 反电动势估算角度，空间矢量调制 |
| `bldc_hfi` | 无感，方波高频注入（HFI） | 静止/低速角度估算，实验性例程 |
| `bldc_offline_param_detection` | 离线参数辨识 | 辨识磁链、直/交轴电感、相电阻 |

### `peripheral_examples/` — 板级外设基础例程

| 例程 | 外设 | 说明 |
|---|---|---|
| `01-led-gpio` | GPIO | GPIO 中断 + 软件消抖，翻转板载 LED |
| `02-adc16` | 16 bit ADC | 多通道单次采样读取原始 ADC 值 |
| `03-as5600-i2c` | I2C 磁编码器 | 读取 AS5600 12 bit 原始角度 |
| `04-mcan` | CAN（MCAN） | CAN 回环通信示例，应用公共收发模块 |
| `05-tamagawa-uart` | 串口 / 多摩川 | 多摩川编码器串口通信例程 |

## 关键流程

### CiA402 伺服状态机
- 主程序初始化 CiA402 轴与电机；协议栈按 CiA402 状态机切换 `Init → Ready → Enabled → Operation`；
- 主站经 PDO 下发控制字与目标位置/速度，从站回读实际位置/速度与状态字；
- FOC 接口：`motor_speed_loop_set()` / `motor_position_loop_set()` 给定目标，`motor_get_actual_speed/position()` 反馈，`motor_enable/disable()` 使能。

### FOC 三环级联
- 电流环：ADC 采样相电流 → Clarke/Park 变换 → 电流 PI → SVPWM 输出互补 PWM；
- 速度环 / 位置环：编码器或观测器反馈角度/速度，外环 PI 给定电流指令；
- 有感用 ABZ/QEI/霍尔/磁编反馈；无感由 SMO 或 HFI 估算角度。
- 工程配置参数（源码定值，非本机运行实测）：PWM 频率 20 kHz，死区 100 tick，电流环带宽 500；电流环与 ADC 采样周期为一个 PWM 周期，速度环周期为 5 个 PWM 周期。

### EtherCAT 从站数据通路
- SSC Tool 导入 `Config.xml` 生成从站协议栈代码，打 `ssc_cia402.patch` 接入电机控制；
- ESI XML 导入 TwinCAT，扫描从站、配置 PDO 映射与 DC 同步单元；
- 编译开关 `CONFIG_CIA402_USING_ACTUAL_MOTOR`：`=1` 接入真实电机，编译 `motor/bldc_foc.c` 并启用 MCL 电机库与 ADC V2；`=0` 为虚拟电机模式，不编译 FOC 电机控制，先在无电机环境验证通信链路。

### EEPROM 初始化
- 程序检查 ESC EEPROM 配置区 checksum；校验失败或 Product Code / Revision 不符时，用固件内固化的 EEPROM 初始数据初始化 EEPROM；
- EEPROM 由片上 Flash 模拟（`CONFIG_EEPROM_EMULATION=1`，预留 16 KB 仿真空间），回调见板级移植层 `port/hpm_ecat_e2p_emulation.c`（未入仓）；
- 升级时 Revision Number 增大即可自动刷新 EEPROM，无需主站工具重新烧写。

## 接口与内部连接

| 接口 / 链路 | 用途 | 对应模块 / 位置 |
|---|---|---|
| EtherCAT PHY0 / PHY1（PA16–PA23） | 主站总线级联上行 / 下行链路 | SSC 协议栈 + ESC 板级移植层 `port/hpm_ecat_hw.c`、`hpm_ecat_phy.c`（未入仓） |
| CANFD（PF08 / PF09，SIT1042AQT/3） | 板级 CAN 扩展与调试通信 | 板级外设层 |
| RS485（PC08 / PC09，SP3485EN-L/TR） | 多摩川编码器串口 | 板级外设层 |
| I²C 编码器（PF12 / PF13） | AS5600 磁编码器读取 | 外设例程 `03-as5600-i2c` |
| SPI 编码器（PC10–PC13） | 正交 / 磁编接口 | 板级外设层 |
| 调试串口（PA00 / PA01，CH340E） | 启动日志与运行打印 | `ecat_cia402.c` 主程序 |
| JTAG（PA04–PA07） | 在线仿真调试 | 板级调试口 |
| 电机功率级（PD00–PD05 栅极驱动 + DON50N06 三相桥） | 三相互补 PWM 输出 | `motor/bldc_foc.c` FOC 输出级 |
| 相电流采样（IA=PF20、IB=PF22、IC=PF19） | 三相相电流差分采样进 ADC | FOC 电流环反馈 |
| 相电压/母线/温度（VA=PF14、VB=PF21、VC=PF18、VBUS=PF23、COM=PF24、NTC=PF16） | 相电压、母线、中性点与温度采样进 ADC | FOC 母线保护与温升监测 |
| 位置 / 速度反馈（QEI_A/B/Z、霍尔） | 编码器 / 霍尔位置速度反馈 | FOC 速度环 / 位置环反馈 |

## 目录结构

```
src/
├── ecat_cia402/                 # EtherCAT CiA402 从站 FOC 主工程
│   ├── ecat_cia402.c
│   ├── ecat_config.h / user_config.h
│   ├── motor/                   # 内嵌 FOC 电机控制
│   ├── SSC/                     # 从站配置 / ESI 描述 / 补丁
│   ├── doc/                     # 配置与联调截图
│   └── README_zh.rst
├── motor_ctrl/                   # FOC 算法对照例程
│   ├── bldc_foc/                # 有感 FOC
│   ├── bldc_block/              # 梯形波方波
│   ├── bldc_smc/                # 滑模无感
│   ├── bldc_hfi/                # 高频注入无感
│   └── bldc_offline_param_detection/  # 离线参数辨识
└── peripheral_examples/           # 板级外设基础例程
    ├── 01-led-gpio/              # GPIO 中断消抖
    ├── 02-adc16/                # 16bit ADC 采样
    ├── 03-as5600-i2c/           # AS5600 磁编读取
    ├── 04-mcan/                 # CAN 回环通信
    └── 05-tamagawa-uart/        # 多摩川串口通信
```

## 构建与烧录

| 项 | 内容 |
|---|---|
| 工具链 / IDE | 先楫 HPM SDK + Segger Embedded Studio（或命令行 CMake 构建） |
| 目标芯片 | 先楫 HPM5E3Y（RISC-V 480 MHz，片上 ESC + 双百兆 PHY） |
| 下载 / 调试 | 板载调试器或 J-Link；支持 USB Type-C、UART0（CH340E 转串口）与 JTAG 下载 |
| 前置依赖 | HPM MCL 电机库；SSC Tool 生成的从站协议栈代码；板级移植层（未随本仓纳入） |

**构建步骤**
1. 安装 HPM SDK 与 Embedded Studio，按目标工程 `CMakeLists.txt` / `app.yaml` 配置 BSP；
2. 由 Beckhoff SSC Tool 生成从站协议栈代码并放入 `SSC/Src/`；板级移植层需在 HPM SDK 环境另行补齐；
3. 编译固件映像，经调试器 / USB / 串口下载到片内 Flash，复位运行；按住 BOOT 键再复位可进入 ISP 下载模式。

**运行样例**
- **EtherCAT 从站**：主站扫描到从站后，按 CoE/PDO 完成对象字典与过程数据交换；CiA402 状态字经状态机切换（初始化 → 使能 → 运行）。
- **FOC 闭环**：有感/无感算法在周期中断内完成电流环、速度环、位置环调节；编码器反馈（ABZ / QEI / 霍尔 / 多摩川 / 磁编）回传位置与速度。
- **外设例程**：GPIO 中断消抖翻转 LED；ADC16 多通道采样；I2C 读取 AS5600 磁编角度；MCAN 回环通信；多摩川串口编码器数据读取。

## 运行验证（TwinCAT 联机）

下为主站 NC 轴 CSP 位置模式联机截图：轴已使能并正向运行，界面回读设定位置与实际速度，从站按 PDO 过程数据反馈位置 / 速度与状态字。

![TwinCAT NC 轴 CSP 位置模式联机运行](assets/csp-axis-running.png)

> 图中位置、速度为单次联机调试读数；更多扫描、NC 轴、CSP/CSV、DC 配置截图见 `src/ecat_cia402/doc/`。

## 依赖与获取

| 依赖 | 说明 | 获取 |
|---|---|---|
| HPM SDK（sdk_env） | 板级支持、驱动、MCL 电机库、中间件 | 先楫官方 SDK（未整体纳入本仓库） |
| Beckhoff SSC Tool | 生成 EtherCAT 从站协议栈代码 | 倍福官网（许可另议） |
| Embedded Studio | 编译调试 IDE | Segger 官方 |
| ESI / 配置 XML | 随本仓库例程提供 | `ecat_cia402/SSC/` |

> **现状说明**：受许可与体积限制，本仓库仅纳入应用层例程、配置文件与文档；SSC 生成的从站协议栈源码、HPM SDK 内核/驱动/MCL 电机库、编译产物未入仓。在 HPM SDK 环境中导入例程、用 SSC Tool 生成协议栈代码并打补丁后，方可在 HPM5E3Y 板上构建烧录。

## 设计取舍

- **协议层与算法层分离**：`ecat_cia402` 负责 CiA402 状态机、CoE/PDO/DC 总线通路；`motor_ctrl` 沉淀 FOC 算法对照例程，总线通信与电机控制互不耦合。
- **多套算法并列组织**：方波基线、有感 FOC、SMO/HFI 无感、离线参数辨识各自成独立例程，便于对比不同位置估计与控制方案，而非揉进单一工程。
- **外设例程独立分层**：`peripheral_examples` 单独组织板级 ADC / GPIO / 编码器 / CAN 等基础例程，与主工程和算法例程分开复用。

## 异常与容错

**源码已实现的校验与错误处理：**
- **初始化失败告警**：ESC 外设、EEPROM、PHY 初始化失败时打印错误信息；PWM 波形 / 通道配置失败记录日志。
- **控制接口返回码**：电机控制流程在异常分支返回 `mcl_fail`，调用方据此判断控制结果。
- **反馈与停机保护**：编码器读取带超时判断；异常路径下调 `pwm_stop_counter` 停止 PWM 输出，并配置故障通道。

**本工程未实现、属后续可扩展项：**
- 过流 / 堵转闭环保护、故障后的安全停机流程、参数辨识异常回退策略。工程源码未形成完整闭环，不作为已实现能力陈述。

## 难点与亮点

- **单芯片伺服**：ESC + PHY + 高性能 MCU 合一，片内完成采样—FOC—PWM 闭环，延迟低、BOM 精简；
- **全谱系 FOC**：从方波基线到有感 FOC，再到 SMO / HFI 无感与参数辨识，覆盖主流电机控制方案；
- **总线级伺服集成**：CiA402 状态机 + CoE/PDO + DC 同步，与主站 NC 轴闭环对接，是完整 EtherCAT 伺服从站；
- **工程化细节**：EEPROM 自动初始化与版本升级、虚拟电机先行验证、整机联调与验收流程。

## 个人贡献边界

- **本人整理与实现**：CiA402 主工程应用层、FOC 与算法对照例程的接入配置、接口整理与文档；HPM5E3Y 从站主控板原理图与 PCB Layout 由本人完成（EDA 工程未入仓，归属口径见「硬件 / 平台」）。
- **第三方 / SDK 本体**：HPM SDK 与 MCL 电机库、SSC 生成的从站协议栈代码未入仓，按先楫官方 SDK / Beckhoff SSC 环境生成接入；`motor_ctrl` 下部分算法例程版权为 HPMicro、BSD-3-Clause，属 SDK 官方 samples 对照归档。
- **采购成品**：电机、编码器等为外接成品部件，非本人设计。

## 验证方法与预期结果

| 验证项 | 方法 / 工具 | 通过判据与预期现象 | 状态 |
|---|---|---|---|
| 从站扫描 | 主站 / TwinCAT 扫描总线 | 从站被识别，ESI 描述与 PDO 映射一致 | 已联机验证（见上方截图） |
| CiA402 状态机 | 状态字 / 控制字跟踪 | Init → Ready → Enabled → Operation 切换正常，故障字可读 | 待上机复测 |
| FOC 三环闭环 | 编码器反馈 + 电流 / 位置波形 | 电流环 → 速度环 → 位置环跟踪平稳，实际位置 / 速度经 PDO 回传 | 待上机补波形 |
| 运动模式 | CSP / CSV 试运行 | 位置 / 速度指令被跟踪，跟随误差在合理范围 | 部分联机，待补实测 |

## 故障排查记录

> 记录真实遇到或归档核查出的问题，按"现象 → 定位 → 现状 / 处理"归档；未解决项不写成已修复。

- 归档核查阶段未发现需保留的待修源码项；真机调试中遇到的波形异常、位置抖动、通断故障等定位过程，待上机后按上述格式补充。

## 实测证据与待补素材

- **已有素材**：TwinCAT NC 轴 CSP 位置模式联机运行截图（`assets/csp-axis-running.png`）；更多扫描、NC 轴、CSP/CSV、DC 配置截图见 `src/ecat_cia402/doc/`。
- **待上机补充**：电流环 / 速度环 / 位置环波形、转速与位置闭环表现、有感 / 无感方案对照记录；实测数据回填后与「验证方法」表对应。

## 已知限制与后续计划

- 过流 / 堵转闭环保护、故障安全停机流程、参数辨识异常回退策略尚未形成完整闭环，不作为已实现能力陈述。
- 当前为单轴参考实现，多轴联动与更长时长稳运行未实测；PWM 频率、死区、环带宽等为源码定值，非本机实测标定值。
- 后续：补真机闭环波形与实测指标；视需要完善故障保护与安全停机流程。
