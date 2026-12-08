# STM32 物联网 OTA 终端（Modbus / MQTT / CANOpen · 双分区升级）

## 项目简介

> 所属层级：**L1 · 现场采集执行域**（现场采集、总线接入、上云与 OTA 升级）
>
> 跨系统对接关系与配对接口见根目录 README「跨子系统交互矩阵」。

基于 **STM32F103** 的工业设备终端实战，按「串口总线通信 → 联网上报 → 现场总线 → 远程升级」递进，覆盖 Modbus RTU、MQTT 联网、CANOpen 与 BootLoader 双分区 OTA 完整链路。工程拆为 8 个子项目，从裸机轮询逐步演进到 FreeRTOS 多任务。

## 应用场景与痛点

面向工业现场分散布置的仪表、传感器与执行节点（温湿度、电压电流等）：设备布点分散、状态依赖人工巡读，固件升级常需拆机或接调试器，现场维护成本高。本终端作为现场采集执行节点，就近接入外设、经总线采集状态并通过 MQTT / 4G 上云，以双分区 OTA 支持远程升级与回滚，减少到场维护。

## 硬件 / 平台

| 项 | 内容 |
|---|---|
| 主控 | STM32F103C8T6（Cortex-M3，72 MHz） |
| 板载外设 | AHT20 温湿度（I2C）、INA226 电压电流采样（I2C）、OLED 显示（I2C）、ADC、RTC、定时器、多路串口 |
| 通信模组 | ESP8266 WiFi 模组 / 4G 模组（AT 指令接入） |
| 工具链 / IDE | STM32 HAL 库、Keil MDK、STM32CubeMX（`.ioc`） |

## 技术栈

- 语言：C；RTOS：FreeRTOS
- 总线协议：Modbus RTU、CANOpen
- 联网：MQTT（cJSON 解析上下行报文）
- 升级：片上 Flash IAP、BootLoader + 双应用分区 OTA

## 系统架构

```
┌─────────────────────────────────────────────┐
│ 应用层   传感器采集 / 显示 / 命令解析 / 联网上报  │
├─────────────────────────────────────────────┤
│ 协议层   Modbus RTU · MQTT · CANOpen         │
├─────────────────────────────────────────────┤
│ 驱动层   GPIO/ADC/I2C/USART/TIM/RTC 等 HAL 封装 │
└─────────────────────────────────────────────┘
        通信下行：服务器/主站命令 → 本地执行
        通信上行：传感器数据 → 总线 / 云平台
```

## 模块划分（8 个子工程）

| 子工程 | 主题 | 要点 |
|---|---|---|
| `01-modbus` | Modbus RTU 从站 | 串口帧解析、保持寄存器读写、命令位控制 LED/蜂鸣器/继电器 |
| `02-modbus-freertos` | Modbus + FreeRTOS | 在 RTOS 多任务下运行 Modbus 从站 |
| `03-mqtt-wifi` | MQTT over WiFi | ESP8266 接入 EMQ broker，定时上报、订阅下发 |
| `04-mqtt-4g` | MQTT over 4G | 4G 模组接入 MQTT 云平台 |
| `05-mqtt-freertos` | MQTT + FreeRTOS | RTOS 任务化的 MQTT 联网上报与命令解析 |
| `06-canopen` | CANOpen 从站 | CAN 总线通信、对象字典、SDO 读写 |
| `07-canopen-freertos` | CANOpen + FreeRTOS | RTOS 下的 CANOpen 通信任务 |
| `08-boot-ota` | BootLoader 双分区 OTA | Boot + APP1 + APP2 三固件，双区拷贝与跳转升级 |

## 关键流程

### Modbus RTU 从站
- 接收串口帧 → 校验设备地址/功能码/CRC → 解析保持寄存器请求 → 组装应答帧返回。
- 串口参数：RTU 从站默认地址 `1`，波特率 `115200`，`MB_PAR_NONE` 无校验（`eMBInit(MB_RTU, SlaveAddress, 0, 115200, MB_PAR_NONE)`）。
- 命令位定义：`LED1_CMD`、`LED2_CMD`、`BEEP_CMD`、`RELAY_CMD`，写入对应寄存器位即驱动外设。

### MQTT 上下行
- 上行：每 5 秒采集一次数据，经 `MQTT_SendData()` 发布到主题 `STM32V9/UPLoad/<CPUID>`。
- 下行：订阅 `STM32V9/DownLoad/<CPUID>` 主题，`MQTT_Parse_JsonData()` 用 cJSON 解析服务器下发命令并执行。
- 示例 broker：`broker.emqx.io`，端口 `1883`（联调时按现场平台修改）。
- 设备标识：CPUID 由 MCU 唯一 ID 寄存器 `0x1FFFF7F0` / `0x1FFFF7EC` / `0x1FFFF7E8` 三段读取，按 `%08X%08X%08X` 拼成 24 位十六进制串，作为上下行主题后缀。
- 连接流程：`ESP8266_Connect_MQTTServer()` 完成模组接入、用户配置（`AT+MQTTUSERCFG`）、建连（`AT+MQTTCONN`）与订阅（`AT+MQTTSUB`）。

### CANOpen 从站
- 基于 CAN 帧实现 CANOpen 通信，维护对象字典，支持 SDO 上传/下载；后续在 FreeRTOS 任务中调度。

### BootLoader 双分区 OTA
Flash 分区布局（单片 64KB Flash）：

| 区域 | 起始地址 | 大小 | 说明 |
|---|---|---|---|
| BootLoader | `0x08000000` | 8 KB（`0x2000`） | 引导程序，负责校验与跳转 |
| Application 1 | `0x08002000` | 28 KB（`0x7000`） | 应用区 1 |
| Application 2 | `0x08009000` | 28 KB（`0x7000`） | 应用区 2（备份/待升级区） |

升级流程：
1. APP 侧通过串口/网络接收新固件，写入待升级分区；
2. 写入升级标志（`0xAAAAAAAA`）后复位；
3. BootLoader 读取升级标志，`MoveCode()` 完成双分区拷贝，`Erase_page()` / `WriteFlash()` 操作片上 Flash；
4. `IAP_ExecuteApp()` 校验栈顶地址合法性后，重设 MSP 并跳转到目标应用。

## 外设与接口

> 下表外设类型由源码工程配置确认；具体引脚号、复用与时钟以各子工程 `.ioc` / CubeMX 配置为准。

| 外设 | 用途 | 对应子工程 |
|---|---|---|
| USART1 | 调试串口，初始化与运行日志打印 | 全部 |
| USART2 / USART3 | Modbus RTU 总线、WiFi / 4G 模组 AT 指令口 | `01/02`、`03/04/05` |
| CAN1 | CANOpen 总线收发，对象字典 SDO 读写 | `06/07` |
| ADC1 | 电位器电压、模拟量采样 | `01/02` |
| I2C1 | AHT20 温湿度、INA226 电压电流、OLED 显示 | 采集 / 显示相关工程 |
| TIM1 / TIM2 / TIM3 / TIM4 | 周期采样、定时调度与脉冲测量 | 按工程配置 |

## 引脚分配

> 引脚与信号取自各子工程 `.ioc`（CubeMX）配置；不同子工程按功能启用对应外设，未列出的引脚为板级未用/保留。

| 功能 | 引脚 | 信号 / 标签 | 说明 |
|---|---|---|---|
| SWD 调试 | PA13 / PA14 | SWDIO / SWCLK | 烧录与在线调试 |
| 调试串口 | PA9 / PA10 | USART1_TX / USART1_RX | 初始化与运行日志打印 |
| Modbus RTU 总线 | PA2 / PA3 | USART2_TX / USART2_RX | 经 SP3485 转 RS485；PB2 为 RS485 方向控制 |
| 联网模组串口 | PB10 / PB11 | USART3_TX / USART3_RX | ESP8266 WiFi / 4G 模组 AT 指令口 |
| CAN 总线 | PA11 / PA12 | CAN_RX / CAN_TX | CANOpen，TJA1050 收发器 |
| I2C 总线 | PB6 / PB7 | I2C1_SCL / I2C1_SDA | AHT20 温湿度、INA226 电压电流、OLED |
| 模拟采样 | PA1 | ADCx_IN1 | 电位器 / 模拟量输入 |
| 板载 LED | PB9 / PB8 | LED1 / LED2 | 状态指示灯 |
| 继电器输出 | PB1 | RELAY | 功率继电器 |
| 按键 | PA8 / PB5 / PB12 / PB13 / PB14 / PB15 | KEY_ESC / KEY_LEFT / KEY_OK / KEY_UP / KEY_DOWN / KEY_RIGHT | EXTI 外部中断按键 |

## 板载器件（原理图印证）

| 类别 | 器件 |
|---|---|
| 主控 | STM32F103C8T6（Cortex-M3，72 MHz） |
| 传感器 | AHT20 温湿度、INA226 电压电流采样 |
| 显示 | OLED 显示屏（SSD1306） |
| 存储 | AT24C02 EEPROM、W25Q32 SPI Flash |
| 通信 | ESP8266 WiFi 模组、4G 模组、SP3485 RS485 收发器、TJA1050 CAN 收发器、USB 转串口 |
| 执行 / 交互 | SRD-05VDC 继电器、有源蜂鸣器、按键阵列 |
| 电源 / 时钟 | 板级电源、32.768 kHz RTC 晶振 |

## 目录结构

```
src/
├── 01-modbus/            # Modbus RTU 从站（裸机）
├── 02-modbus-freertos/   # Modbus + FreeRTOS
├── 03-mqtt-wifi/         # MQTT over WiFi
├── 04-mqtt-4g/           # MQTT over 4G
├── 05-mqtt-freertos/     # MQTT + FreeRTOS
├── 06-canopen/           # CANOpen 从站
├── 07-canopen-freertos/  # CANOpen + FreeRTOS
└── 08-boot-ota/          # BootLoader + 双分区 OTA
    ├── boot/             # 引导程序
    ├── app1.1/           # 应用固件 A
    └── app1.2/           # 应用固件 B
```

每个子工程内：`Core/Inc`（头文件）、`Core/Src`（应用源码）、`*.ioc`（CubeMX 配置）。

## 构建与烧录

| 项 | 内容 |
|---|---|
| 工具链 / IDE | STM32CubeMX 6.x + Keil MDK5（亦可 STM32CubeIDE） |
| 目标芯片 | STM32F103C8T6（Cortex-M3，72 MHz，64 KB Flash） |
| 调试器 | ST-Link / J-Link |

> 归档仓内保留 `.ioc` 配置与应用层源码，未随仓附带 Keil / CubeIDE 编译工程文件；首次构建需先用 STM32CubeMX 由 `.ioc` 生成对应 IDE 工程，再进入编译。

**构建步骤**
1. 在 `src/` 下选择目标子工程，用 STM32CubeMX 打开对应 `.ioc`，确认时钟、引脚与外设配置后生成 Keil / CubeIDE 工程；
2. Keil MDK 打开工程，编译（Build）确认无错误；
3. 连接调试器，下载程序到片上 Flash，复位运行。

**烧录注意**
- `08-boot-ota` 含 boot、app1.1、app1.2 三个固件，需按 Flash 分区表依次烧录 BootLoader 与两个应用分区；
- 其余子工程为单固件，直接编译下载即可。

## 运行样例

- **串口**：上电初始化后串口打印 `Uart1 init is ok`、`Modbus Test`；周期采集温湿度、电压、电流、电位器电压与内部温度通道采样值（按温度公式换算，F103 片内温度通道未上机核实，不作为实测片温陈述）写入保持寄存器。
- **Modbus 从站**：主机按功能码 03 读保持寄存器——`0x0003` 电压 `Voltage`、`0x0004` 电流 `Current`、`0x0005` 功率 `Pow`、`0x0006` 电位器电压 `VR`、`0x0007` 内部温度通道采样值；写命令位可控制 LED1 / LED2 / 蜂鸣器 / 继电器。
- **MQTT**：WiFi / 4G 模组接入 broker 后定时上行采集报文，订阅下行主题并解析 JSON 命令执行；连接状态在串口与指示灯可见。
- **CANOpen**：CAN 帧收发与对象字典 SDO 上传/下载应答。

> **示例地址说明**：源码 AT 指令中出现的 `192.168.1.186`、`172.20.10.11` 等为示例局域网 / 热点目标地址，非生产服务器；联调时按现场 broker / 服务器地址与端口修改。

![MQTTX 订阅 `stm32/ysl` 主题并收到终端上报报文](assets/mqttx-subscribe.png)

## 依赖与获取

| 依赖 | 说明 | 获取 |
|---|---|---|
| STM32 HAL 库 | 片上外设驱动，工程自带 | ST 官方 STM32CubeF1 |
| FreeRTOS | 实时内核，工程配置见 `FreeRTOSConfig.h` | FreeRTOS 官方 |
| FreeModbus | Modbus 协议栈（部分工程引入） | 开源 FreeModbus |

> 第三方库与编译产物未纳入本仓库；在 Keil MDK / CubeMX 中打开对应 `.ioc` 或工程即可复现。
>
> **源码缺口**：`06-canopen` / `07-canopen-freertos` 引用的 `testslave` 模块（测试从站）归档内未提供源码，仅剩 MDK 编译产物；仓内 main / modbus 等应用层源码已保留。

## 设计取舍

- **裸机 → RTOS 递进**：同一通信主题先给轮询实现，再给 FreeRTOS 任务化实现，便于对比任务划分、优先级与调度开销，而不是一开始就上 RTOS。
- **联网走模组 AT 串口**：MCU 侧应用层只负责采集组包与 JSON 解析，TCP/MQTT 协议栈由 ESP8266 / 4G 模组承担，主控不跑联网协议栈，降低 MCU 资源占用。
- **BootLoader + 双应用分区升级**：引导程序负责栈顶校验与分区拷贝，新固件先写入待升级区，校验通过再切换，避免单分区刷写中途失败导致变砖。
- **采集 / 显示主干复用**：Modbus、MQTT、CANOpen 叠加在同一套传感器采集与 OLED 显示主干上，总线与联网层可独立替换。

## 异常与容错

**源码已实现的校验与错误处理：**
- **总线帧校验**：Modbus 从站先校验设备地址、功能码与 CRC，错误帧不进入保持寄存器处理。
- **模组指令超时**：每条 AT 指令经 `Test_WIFI4G_CMD_Status(timeout)` 等待应答，超时或应答异常返回 `WIFI4G_ERROR`。
- **采样与读取保护**：ADC 转换带超时轮询；传感器读取按状态位忙等待；cJSON 在内存分配 / 解析失败时返回错误，不继续解包。

**本工程未实现、属后续可扩展项：**
- MQTT 断线自动重连与退避重试；独立看门狗与喂狗策略；关键参数掉电持久化。这些在归档源码中未体现，不作为已实现能力陈述。

## 难点与亮点

- **双分区 OTA**：BootLoader 负责固件校验、分区拷贝与栈顶合法性检查，实现无固件变砖风险的远程升级；
- **协议栈递进移植**：从 Modbus 到 MQTT 再到 CANOpen，同一套采集/显示主干上叠加不同总线；
- **裸机 → RTOS 演进**：同一通信主题分别给出轮询与 FreeRTOS 多任务两种实现，便于对比任务划分与调度；
- **联网闭环**：传感器采集 → 云端上报 → 下行命令执行，形成完整物联网终端链路。

## 个人贡献边界

- **本人整理与实现**：8 个子工程的应用层固件、工程配置与文档。
- **板卡归属**：STM32F103C8T6 V9 终端板沿用既有原理图与外设，不主张独立画板。
- **第三方 / 采购成品**：STM32 HAL 库、FreeRTOS 内核与通信协议栈 / 组件未入仓，按官方渠道获取；传感器、收发器等板上器件为采购部件。
