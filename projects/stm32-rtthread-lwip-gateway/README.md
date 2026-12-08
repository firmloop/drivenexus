# RT-Thread 边缘网关（lwIP / FreeModbus / LVGL · 上云 OTA）

## 项目简介

> 所属层级：**L1 · 现场采集执行域**（多设备汇聚、联网上云、本地面板与远程升级）
>
> 跨系统对接关系与配对接口见根目录 README「跨子系统交互矩阵」。

基于 **STM32F407 + RT-Thread** 的边缘网关实战，从 RTOS 内核与内存管理起步，依次叠加以太网 lwIP、FreeModbus 主机、LVGL 图形界面，最终接入 ThingsBoard 云平台并实现 HTTP 分块下载 + CRC32 校验的 OTA 升级。工程按能力递进拆为 9 个子项目，覆盖「本地总线 — 联网 — 人机界面 — 远程升级」完整网关链路。

## 应用场景与痛点

面向车间、产线或设备间内多台下位设备与仪表的汇聚场景：现场协议与设备各自成孤岛、状态缺本地可视手段、远程升级繁琐。本网关经 FreeModbus 汇聚多台设备，lwIP 联网接入云平台，LVGL 提供本地面板，并以双分区 OTA + CRC 校验完成远程升级，作为现场侧的边缘汇聚与人机入口。

## 硬件 / 平台

| 项 | 内容 |
|---|---|
| 主控 | STM32F407ZGT6（Cortex-M4F，168 MHz） |
| 外部存储 | W25Q128 SPI NOR Flash（SFUD 挂载，FAL 分区 + EasyFlash 持久化） |
| 通信 | 以太网（lwIP）、RS485/Modbus、CAN、4G 模组（ML307） |
| 显示 | LVGL 图形界面（板端 + PC 模拟器） |
| 工具链 | RT-Thread Studio / SCons、STM32CubeMX、Keil MDK / IAR |

![F407 网关板与 2.8 寸 TFT 屏显界面（LED / 继电器 / 温湿度 / 电压电流功率）](assets/board-gateway-lcd.png)

## 技术栈

- RTOS：RT-Thread（线程、消息队列、动态内存堆、设备框架、ulog）
- 网络栈：lwIP、paho-mqtt、HTTP 客户端
- 现场总线：FreeModbus 主机
- 持久化 / 分区：FAL（Flash Abstraction Layer）、EasyFlash、SFUD
- 图形：LVGL + GUI Guider
- 升级：双分区 OTA、固件 CRC32 校验

## 系统架构

```
┌──────────────────────────────────────────────────────┐
│ 云平台  ThingsBoard：遥测 telemetry / 属性 attributes / RPC │
├──────────────────────────────────────────────────────┤
│ 应用层  ADC 采集 · MQTT 上报 · HTTP OTA · 图形界面      │
├──────────────────────────────────────────────────────┤
│ 协议层  MQTT(paho) · HTTP · lwIP · FreeModbus · CAN   │
├──────────────────────────────────────────────────────┤
│ RT-Thread  线程调度 · 设备框架 · ulog · 动态内存堆      │
├──────────────────────────────────────────────────────┤
│ 板级 BSP  drivers：ADC/CAN/ETH/Flash/Clk/Common ...    │
└──────────────────────────────────────────────────────┘
```

## 模块划分（子工程）

| 子工程 | 主题 | 要点 |
|---|---|---|
| `01-rtthread-sram` | RT-Thread 内核与内存堆 | Shell 命令、动态内存管理、板级驱动接入 |
| `02-rtthread-sram-lwip` | 以太网 + lwIP | ETH 初始化、lwIP 协议栈联网 |
| `03-rtthread-freemodbus` | FreeModbus 主机 | Modbus 主机轮询现场设备 |
| `04-rtthread-freemodbus-lvgl` | Modbus + LVGL 板端界面 | 界面展示与总线数据联动 |
| `04-rtthread-lvgl-gui` | LVGL PC 模拟器 | GUI Guider 生成的界面工程（custom/generated/images/ports） |
| `06-rtthread-ota` | FAL 分区 OTA 基础 | Flash 分区、固件分区写入与跳转 |
| `07-rtthread-ota-env` | OTA 工程（ENV 配置） | SCons/Kconfig/.config 工程配置与 FAL 应用 |
| `08-rtthread-ota-http` | HTTP 下载 OTA | HTTP 分块拉取固件、写分区、CRC32 校验 |
| `09-rtthread-ota-all` | 全量集成 | ADC + MQTT 上云 + HTTP OTA 一体化 |

> 子工程编号沿用归档源码目录原名；其中 `04-rtthread-freemodbus-lvgl` 与 `04-rtthread-lvgl-gui` 同属归档既有编号，目录缺 `05` 为归档原貌，未做重排。

## 关键流程

### ThingsBoard 接入（MQTT）
- 主题约定（ThingsBoard 设备侧）：
  - 遥测上报：`v1/devices/me/telemetry`
  - 属性上报：`v1/devices/me/attributes`
  - RPC 请求：`v1/devices/me/rpc/request/+`
  - RPC 响应：`v1/devices/me/rpc/response/<requestId>`（按请求主题后缀回拼请求 ID）
- 流程：`mqtt_start()` 建连 → 发布初始属性 → `mqtt_telemetry()` 每 5 秒周期上报设备状态；RPC 回调按主题后缀解析下行命令并回复响应。

### HTTP OTA 升级
1. `http_tb_ota_init()` 初始化并查询平台属性，判断是否有新版本；
2. `http_tb_ota_download_firmware()` 经 HTTP 分块下载，`http_tb_ota_chunk_download_handle()` 边收边写入 FAL 下载分区；
3. `http_tb_ota_verify_checksum()` 计算整包 CRC32 并比对；
4. 校验通过后按状态机上报升级状态（`tb_ota_state_t`），重启由 BootLoader 切换分区启动。

### Flash 存储
- W25Q128 经 SPI1 挂载，`rt_sfud_flash_probe()` 识别为 NOR Flash；
- FAL 划分引导/应用/下载分区，EasyFlash 保存参数；`fal_app.c` 完成 SPI Flash 与块设备初始化。

## 外设与接口

> 下表外设类型由源码工程配置确认；具体引脚号、复用与时钟以各子工程 BSP / CubeMX 配置为准。

| 外设 | 用途 | 对应子工程 |
|---|---|---|
| ETH | 以太网接入，lwIP 联网与 MQTT / HTTP 通信 | `02` 及联网集成工程 |
| SPI1 | 挂载 W25Q128 NOR Flash，SFUD 识别 + FAL 分区 | OTA / 持久化相关工程 |
| CAN1 / CAN2 | CAN 总线现场设备通信 | 总线采集工程 |
| USART1 / UART1 | 调试日志、4G 模组（ML307）AT 指令口 | 调试与联网工程 |
| ADC1 | 模拟量采集上云 | `09-rtthread-ota-all` 等集成工程 |
| I2C1 | 板载传感器 / 外设扩展 | 按工程配置 |
| TIM1 / TIM2 / TIM3 / TIM4 | 周期采样、定时调度 | 按工程配置 |

## 引脚分配

> 引脚与信号取自各子工程 `cubemx.ioc` 与板级驱动；不同子工程按功能启用对应外设，未列出的引脚为板级未用/保留。

| 功能 | 引脚 | 信号 / 标签 | 说明 |
|---|---|---|---|
| SWD 调试 | PA13 / PA14 | SWDIO / SWCLK | 烧录与在线调试 |
| 调试串口 | PA9 / PA10 | USART1_TX / USART1_RX | 运行日志打印 |
| 以太网 RMII | PA1 / PA2 / PA7 / PC1 / PC4 / PC5 / PG11 / PG13 / PG14；PE2 | REF_CLK / MDIO / CRS_DV / MDC / RXD0 / RXD1 / TX_EN / TXD0 / TXD1；ETH_NRST | lwIP 联网与 MQTT / HTTP |
| SPI1 | PB3 / PB4 / PB5 / PB15 | SCK / MISO / MOSI / CS | W25Q128 NOR Flash |
| FSMC 并口 | PD / PE / PF / PG 总线 | FSMC_D / FSMC_A | 外部 SRAM 与 TFT LCD 总线 |
| 电阻触摸 | PA5 / PB0 / PB1 / PB2 / PF11 | T_CLK / T_CS / T_MOSI / T_MISO / T_PEN | XPT2046 触摸控制器 |
| CAN1 / CAN2 | PB8 / PB9；PB12 / PB13 | CAN1_TX/RX；CAN2_TX/RX | CAN 现场总线 |
| 模组串口 | PC6 / PC7 | U6_TX / U6_RX | ML307 4G 模组 AT 指令口 |
| I2C1 | PB6 / PB7 | I2C1_SCL / I2C1_SDA | 板载外设扩展 |
| LED | PA3 / PA4 / PA6 | LED3 / LED2 / LED1 | 状态指示灯 |
| 蜂鸣器 | PA0 | BEEP | S8050 三极管驱动 |
| 按键 | PG8 / PA8 | OK / ESC | 外部中断按键 |
| USB OTG HS | PB14 / PB15 | DM / DP | USB 接口 |

## 板载器件（原理图印证）

| 类别 | 器件 |
|---|---|
| 主控 | STM32F407ZGT6（Cortex-M4F，168 MHz） |
| 网络 | 以太网 RMII PHY |
| 存储 | W25Q128 SPI NOR Flash、外部 SRAM IS62WV51216 |
| 显示 / 触摸 | 2.8 寸 TFT LCD（ILI9341，FSMC 并口）、XPT2046 电阻触摸 |
| 通信 | ML307 4G 模组、RS485 收发器、CAN1 / CAN2 收发器 |
| 交互 | 蜂鸣器、3 路 LED、按键、USB OTG |
| 电源 / 时钟 | 板级电源、8 MHz 主晶振、32.768 kHz RTC 晶振、备用电池 |

## 目录结构

```
src/
├── 01-rtthread-sram/            # 内核与内存堆
├── 02-rtthread-sram-lwip/       # 以太网 lwIP
├── 03-rtthread-freemodbus/      # Modbus 主机
├── 04-rtthread-freemodbus-lvgl/ # 板端 LVGL
├── 04-rtthread-lvgl-gui/        # LVGL PC 模拟器
├── 06-rtthread-ota/             # FAL 分区 OTA
├── 07-rtthread-ota-env/         # ENV 配置 OTA 工程
├── 08-rtthread-ota-http/        # HTTP 下载 OTA
└── 09-rtthread-ota-all/         # 全量集成
```

标准工程内：`applications/`（业务代码）、`drivers/`（板级 BSP 驱动）、`cubemx/Inc`、`cubemx/Src`（外设配置）、`linkscripts/`（链接脚本）、`SConstruct/SConscript/Kconfig/.config`（RT-Thread 工程定义）。

## 构建与烧录

| 项 | 内容 |
|---|---|
| 工具链 / IDE | RT-Thread Studio，或 SCons 命令行构建；亦可 Keil MDK / IAR |
| 目标芯片 | STM32F407ZGT6（Cortex-M4F，168 MHz） |
| 板级外设 | W25Q128 SPI NOR Flash、以太网、RS485、CAN、ML307 4G 模组、LVGL 屏 |

> 归档仓内保留 CubeMX `.ioc`、BSP 与应用源码，RT-Thread 内核及第三方组件包未入仓；首次构建需在 RT-Thread Studio 中由对应 BSP 新建 / 导入工程，或在工程根目录执行 `scons` 补齐依赖后构建。

**构建步骤**
1. 在 RT-Thread Studio 中导入对应子工程（或在工程根目录执行 `scons`），补齐 RT-Thread 内核与第三方组件包；
2. 配置 BSP 引脚、时钟与组件（lwIP / FreeModbus / LVGL / FAL / EasyFlash）；
3. 编译生成固件映像，经调试器下载到 STM32 Flash 后复位运行。

**注意**：引导固件 `rtboot_f4.bin` 未随本仓纳入；仓内各子工程为完整应用工程。

## 运行样例

- **RT-Thread Shell**：上电进入 msh 命令行，可用 `free`、`list_memheap` 查看内存堆，`ps` 查看线程，`ifconfig` 查看网卡，`ping` 验证联网。
- **联网**：以太网初始化成功后日志出现 `Socket Abstraction Layer initialize success.`，可 `ping` 外网验证链路。
- **上云**：MQTT 建连后周期向 ThingsBoard 上报遥测与属性；收到 RPC 请求时按主题解析下行命令并回复。
- **OTA**：HTTP 分块下载固件写入 FAL 下载分区，整包 CRC32 校验通过后由状态机上报升级结果，重启切换分区启动。

![串口调试助手接收的总线数据帧（HEX）](assets/serial-data-frames.png)

## 依赖与获取

| 依赖 | 说明 | 获取 |
|---|---|---|
| RT-Thread 内核 | 实时操作系统与设备框架 | RT-Thread 官方 |
| lwIP | 以太网协议栈 | lwIP 官方 |
| paho-mqtt | MQTT 客户端 | Eclipse Paho |
| FAL / EasyFlash / SFUD | Flash 抽象、参数持久化、SPI Flash 驱动 | 开源组件包 |
| FreeModbus | Modbus 协议栈 | 开源 FreeModbus |
| LVGL | 图形库 | LVGL 官方 |

> RT-Thread 内核、第三方组件包与编译产物未纳入本仓库；在 RT-Thread Studio / SCons 环境中导入工程、补齐组件包即可复现。
>
> **源码缺口**：`freemaster_client`（NXP FreeMASTER 调试组件）与 `gg_external_data` 等模块归档内未提供源码，仅剩编译产物；仓内保留应用层与板级驱动源码。

## 设计取舍

- **选 RT-Thread 而非裸机**：采集、联网、界面等任务线程化隔离，借助 RT-Thread 设备框架与 ulog 统一接入板级驱动，便于多任务并发与后续功能扩展。
- **联网分层解耦**：lwIP 承担 TCP/IP，MQTT 接入走协议组件，应用层只实现遥测上报、属性上报与 RPC 命令解析，业务与协议栈分离。
- **存储分层组织**：SFUD 挂载 SPI NOR Flash，FAL 划分引导 / 应用 / 下载分区，EasyFlash 单独保存参数，固件与参数分区互不覆盖。
- **OTA 先校验后切换**：HTTP 分块下载边收边写下载分区，整包 CRC32 与平台校验值比对通过后，才由状态机上报结果并重启切换分区。

## 异常与容错

**源码已实现的校验与错误处理：**
- **固件完整性校验**：下载完成后计算整包 CRC32，与平台下发的 `fw_checksum` / 校验算法属性比对，不一致则不切换分区。
- **升级状态机**：以 `tb_ota_state_t` 记录下载 / 校验 / 切换各阶段并上报平台，便于追踪升级卡点。
- **下行命令处理**：MQTT RPC 回调按请求主题后缀解析命令并回复响应；总线数据经 Modbus 协议栈校验后再进入应用。

**本工程未实现、属后续可扩展项：**
- MQTT 断线自动重连与退避重试；看门狗与喂狗策略；长稳运行、内存 / 堆碎片监控。这些在归档源码中未体现，不作为已实现能力陈述。

## 难点与亮点

- **网关全链路闭环**：本地 Modbus/CAN 采集 → lwIP 联网 → MQTT 上云 → RPC 下行控制 → HTTP OTA 远程升级；
- **分块下载与完整性校验**：固件边下边写分区，CRC32 整包校验避免刷写变砖；
- **RT-Thread 设备化设计**：外设统一接入 RT-Thread 设备框架，业务线程与驱动解耦；
- **双形态 GUI**：既有板端 LVGL 界面，也保留可在 PC 上预览的模拟器工程。

## 个人贡献边界

- **本人整理与实现**：网关应用层固件、板级驱动接入整理、工程配置与文档。
- **板卡归属**：STM32F407 V2 网关板沿用既有原理图与外设，不主张独立画板。
- **第三方 / 采购成品**：RT-Thread 内核、lwIP、FreeModbus、LVGL、paho、FAL/EasyFlash/SFUD 等组件未入仓，按官方渠道获取；板上器件为采购部件。
