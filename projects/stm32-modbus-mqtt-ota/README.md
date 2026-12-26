# STM32 物联网 OTA 终端（Modbus / MQTT / CANOpen · 双分区升级）

## 项目简介

> 所属层级：**L1 · 现场采集执行域**（现场采集、总线接入、上云与 OTA 升级）
>
> 跨系统对接关系与配对接口见根目录 README「跨子系统交互矩阵」。

基于 **STM32F103** 的工业设备终端实战，按「串口总线通信 → 联网上报 → 现场总线 → 远程升级」递进，覆盖 Modbus RTU、MQTT 联网、CANOpen 与 BootLoader 双分区 OTA 完整链路。工程拆为 8 个子项目，从裸机轮询逐步演进到 FreeRTOS 多任务。

**实机状态（2026-12-26）**：8 个子工程均已在真实 STM32F103C8T6 V9 终端板上完成烧录与 USART1 串口启动观测；`08-boot-ota` 的 BootLoader 正常跳转与强制升级标志（`0xAAAAAAAA`）双区拷贝切换均已实测通过，期间定位并修复了 `MoveCode()` 局部 1 KB 缓冲区在 2 KB 启动栈上导致的栈溢出问题。Modbus RS485 主机问答、WiFi/4G MQTT 上云、CANOpen 对端 SDO 交互因缺外部对端/联网条件，明确列为待联调项。

## 应用场景与痛点

面向工业现场分散布置的仪表、传感器与执行节点（温湿度、电压电流等）：设备布点分散、状态依赖人工巡读，固件升级常需拆机或接调试器，现场维护成本高。本终端作为现场采集执行节点，就近接入外设、经总线采集状态并通过 MQTT / 4G 上云，以 BootLoader 双分区暂存 + 拷贝切换的方式支持远程升级，减少到场维护。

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
| `07-canopen-freertos` | CANOpen + FreeRTOS | RTOS 下的 CANOpen 通信任务，同时保留 MQTT 上报任务 |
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
| BootLoader | `0x08000000` | 8 KB（`0x2000`） | 引导程序，负责升级标志判断、双区拷贝与跳转 |
| Application 1 | `0x08002000` | 28 KB（`0x7000`） | 应用运行区 1（`app1.1` 与升级后的 `app1.2` 均在此地址执行） |
| Application 2 | `0x08009000` | 28 KB（`0x7000`） | 新固件暂存区，升级时拷贝到 APP1，随后擦除 |
| 升级标志 | `0x0800FFFC` | 4 B | 正常 `0xFFFFFFFF`；升级 `0xAAAAAAAA`（位于 APP2 末尾） |

升级流程：
1. 运行在 APP1 的 `app1.1` 通过 MQTT 接收新固件，擦除并写入 APP2（`mqtt.c` 中 `Erase_page(Application_2_Addr, Application_Size/1024)` / `WriteFlash(Application_2_Addr + ...)`）；
2. 写完固件后在 `0x0800FFFC` 写入升级标志 `0xAAAAAAAA` 并复位；
3. BootLoader 读取升级标志；若为 `0xAAAAAAAA`，`MoveCode(Application_2_Addr, Application_1_Addr, Application_Size)` 依次擦除 APP1、将 APP2 整区拷贝到 APP1、擦除 APP2（同时把升级标志清回 `0xFFFFFFFF`）；
4. `IAP_ExecuteApp(Application_1_Addr)` 校验 APP1 首字栈顶地址是否落在 SRAM 范围（`(*(uint32_t*)App_Addr & 0x2FFE0000) == 0x20000000`），重设 MSP 后跳转到复位向量。

> 说明：当前 BootLoader 仅做栈顶地址合法性检查，不含固件长度 / CRC / 签名校验与 A/B 失败回滚；升级后 APP2 会被擦除，因此“双分区”在这里是暂存区 + 运行区切换，而不是可回滚双备份。`app1.1` 的 MQTT 在线收包写入 APP2 链路本次未联网实测；实机验证的是 BootLoader 在强制写入升级标志后的双区拷贝切换流程。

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
| 工具链 / IDE | STM32CubeMX 6.x + Keil MDK5（ARMCC V5.06 update 7，BootLoader 实测重编译通过） |
| 目标芯片 | STM32F103C8T6（Cortex-M3，72 MHz，64 KB Flash） |
| 调试器 | ST-Link（本次实测 STM32CubeProgrammer CLI v2.13.0，SWD 连接） |
| 串口观测 | 板载 USB 转串口 CH340 接 USART1（PA9/PA10），115200 8N1 |

> 归档仓内保留 `.ioc` 配置与应用层源码，未随仓附带 Keil / CubeIDE 编译工程文件与编译产物；首次构建需先用 STM32CubeMX 由 `.ioc` 生成对应 IDE 工程，再进入编译。本次实机烧录使用原始 Keil 工程产出的 HEX / BIN 镜像（01–07 单镜像，08 为 Boot + APP1 + APP2）。

**构建步骤**
1. 在 `src/` 下选择目标子工程，用 STM32CubeMX 打开对应 `.ioc`，确认时钟、引脚与外设配置后生成 Keil / CubeIDE 工程；
2. Keil MDK 打开工程，编译（Build）确认无错误；
3. 连接调试器，下载程序到片上 Flash，复位运行。首次烧录前建议先读出并备份整片 64 KB Flash（`0x08000000` / `0x08008000` 两段各 32 KB）。

**08-boot-ota 烧录地址（必须按分区表分开烧录）**

| 镜像 | 烧录地址 | 说明 |
|---|---|---|
| `boot.bin` / `boot.hex` | `0x08000000` | BootLoader，8 KB 窗口 |
| `app1_1.bin` / `app1_1.hex` | `0x08002000` | 初始 APP1，运行输出 `OTA1.1` |
| `app1_2.bin` | `0x08009000` | 待升级 APP2 暂存镜像（**用 BIN 指定地址写入**） |
| 升级标志 | `0x0800FFFC` | 正常 `0xFFFFFFFF`；写 `0xAAAAAAAA` 触发一次升级拷贝 |

> **关键注意**：`app1.2` 工程的链接地址与 `app1.1` 一样是 `0x08002000`——因为 BootLoader 会先把 APP2 整区拷贝到 APP1 再跳转执行，`app1.2` 实际始终在 APP1 地址运行。因此 `app1_2.hex` 的地址记录也是 `0x08002000`，**不能直接按 HEX 烧录**（会覆盖 APP1 导致正常启动直接跑成 `OTA1.2`）；烧写 APP2 必须使用 `app1_2.bin` 并显式指定地址 `0x08009000`。

**烧录注意**
- `08-boot-ota` 含 boot、app1.1、app1.2 三个固件，需按上表依次烧录 BootLoader 与两个应用分区；若只验证正常启动，烧录 Boot + APP1 并保持 APP2 末尾升级标志为 `0xFFFFFFFF` 即可；
- 其余子工程为单固件，直接烧录 HEX 到 `0x08000000` 即可。

## 运行样例

- **串口**：上电初始化后串口打印 `Uart1 init is ok`，并按子工程分别打印 `Modbus Test` / `MQTT Test` / `CANopen Test`；周期采集温湿度、电压、电流、电位器电压与内部温度通道采样值（按温度公式换算，F103 片内温度通道未上机核实，不作为实测片温陈述）写入保持寄存器。
- **Modbus 从站**：主机按功能码 03 读保持寄存器——`0x0003` 电压 `Voltage`、`0x0004` 电流 `Current`、`0x0005` 功率 `Pow`、`0x0006` 电位器电压 `VR`、`0x0007` 内部温度通道采样值；写命令位可控制 LED1 / LED2 / 蜂鸣器 / 继电器。
- **MQTT**：WiFi / 4G 模组接入 broker 后定时上行采集报文，订阅下行主题并解析 JSON 命令执行；连接状态在串口与指示灯可见。
- **CANOpen**：CAN 帧收发与对象字典 SDO 上传/下载应答。

> **示例地址说明**：源码 AT 指令中出现的 `192.168.1.186`、`172.20.10.11` 等为示例局域网 / 热点目标地址，非生产服务器；联调时按现场 broker / 服务器地址与端口修改。

![MQTTX 订阅 `stm32/ysl` 主题并收到终端上报报文](assets/mqttx-subscribe.png)

## 验证方法与预期结果

**测试环境**：STM32F103C8T6 V9 终端板；ST-Link SWD 连接；USART1（PA9/PA10）接板载 CH340 到 PC `COM6`，115200 8N1；烧录用 `STM32_Programmer_CLI.exe`（v2.13.0）配合 `-rst` 复位，串口用 PowerShell `System.IO.Ports.SerialPort` 抓取；BootLoader 用 Keil MDK（ARMCC V5.06 update 7）重编译。每个子工程烧录后复位并在 4–9 s 窗口内抓取串口输出。

| 子工程 | 烧录镜像 | 通过判据（预期现象） | 2026-12-26 实测结果 | 未覆盖项 |
|---|---|---|---|---|
| `01-modbus` | `01-modbus.hex` | 串口输出 `Uart1 init is ok` / `Modbus Test` / `SlaveAddress=1`；RS485 主机读写保持寄存器有应答 | 启动三行均出现，烧录校验通过 | 未接 RS485 主机，Modbus RTU 报文收发未测 |
| `02-modbus-freertos` | `02-modbus-freertos.hex` | 同上，FreeRTOS 调度器启动后从站任务运行 | 启动三行均出现 | 同上 |
| `03-mqtt-wifi` | `03-mqtt-wifi.hex` | 启动打印 `MQTT Test`；ESP8266 配网后 `AT+MQTTUSERCFG` / `AT+MQTTCONN` / `AT+MQTTSUB` 成功并周期上报 | ESP8266 AT 串口有应答：`AT+CWMODE=1 → OK`、`AT+CWJAP → ERROR`、`AT+CWSTARTSMART=3,3 → ERROR`、`AT+MQTTUSERCFG... → ERROR`、`AT+MQTTPUB... → ERROR` | WiFi 未配网、未连 broker，MQTT 上云未通过 |
| `04-mqtt-4g` | `04-mqtt-4g.hex` | 启动打印 `MQTT Test` 与 `cpuid`；4G 联网后 `AT+DTUTASK` 成功并周期输出 JSON | 启动打印 `cpuid:8710491548578571066DFF49`；`AT+DTUTASK="1","20" → ERROR`；随后周期输出 `{"TP":1971,"RH":2856,"VO":494,"CU":192,"PW":950,"VR":160,"CPU":2321}` | 4G 未联网、未连 broker，云端上报未通过 |
| `05-mqtt-freertos` | `05-mqtt-freertos.hex` | 启动打印 `MQTT Test` / `SlaveAddress=1` / `cpuid`；FreeRTOS 任务周期上报并解析下行 | 启动打印齐全；`AT+DTUTASK="1","20" → ERROR`；随后周期输出 `{"TP":4996,"RH":0,"VO":0,"CU":0,"PW":0,"VR":160,"CPU":2565}` | 同上；温湿度等字段为 0 的原始输出，未做传感器校准与上云核验 |
| `06-canopen` | `06-canopen.hex` | 启动打印 `CANopen Test` / `SlaveAddress=1`；CAN 分析仪或第二节点可观察对象字典 SDO 应答 | 启动两行均出现 | 无 CAN 分析仪/第二节点，SDO 与对象字典交互未测 |
| `07-canopen-freertos` | `07-canopen-freertos.hex` | 启动打印 `CANopen Test` / `SlaveAddress=1` / `cpuid`；FreeRTOS 下 CANopen 与 MQTT 任务运行 | 启动打印齐全；`AT+DTUTASK="1","20" → ERROR`；周期输出 `{"TP":4996,"RH":0,"VO":0,"CU":0,"PW":0,"VR":161,"CPU":2415}` | CANOpen 对端 SDO 与 MQTT 上云均未联调 |
| `08-boot-ota` 正常启动 | `08_boot.bin` + `08_app1_1.bin` + `08_app1_2.bin`（按 0x08000000 / 0x08002000 / 0x08009000 写入） | 复位后依次输出 BootLoader 横幅、`> Normal start...`、`> Start APP1...`、`> OTA Control`、`> OTA1.1` | 与预期一致，正常跳转 APP1.1 | OLED 目视显示、APP 内 MQTT 上云未测 |
| `08-boot-ota` 强制升级 | 同上，另向 `0x0800FFFC` 写 `0xAAAAAAAA` 后复位 | BootLoader 输出 `> Start update...`，依次完成擦 APP1 → 拷贝 APP2→APP1 → 擦 APP2 → 跳转 APP1，打印 `OTA1.2`；升级完成后再次复位应回到 `> Normal start...` → `OTA1.2`，标志恢复 `0xFFFFFFFF` | 修复 BootLoader 栈溢出后完整通过；升级后读 `0x0800FFF8` 起 8 字节全为 `FF`；再复位输出 `> Normal start...` → `OTA1.2`；恢复 APP1.1 + APP2 后再次输出 `OTA1.1` | 未走 APP1.1 通过 MQTT 下载固件写 APP2 的在线升级链路 |

**08 强制升级实测关键日志（修复后）**

```
*        BootLoader               *
> Start update...
> Start erase des flash......
> Erase des flash down......
> Start copy......
> Copy down......
> Start erase src flash......
> Erase src flash down......
> Update down......
> Start APP1...
> OTA Control
> OTA1.2
```

**待上机 / 待联调清单（未通过，不得写成已通过）**
- Modbus RTU：需 RS485 转换器接 USART2/SP3485 或外部 Modbus RTU 主机，读 `0x0003–0x0007` 保持寄存器并验证写命令位驱动 LED/蜂鸣器/继电器；
- MQTT：需给 ESP8266 配网或给 4G 模组插卡联网，连接真实 broker 后验证上行主题 `STM32V9/UPLoad/<CPUID>` 与下行 `STM32V9/DownLoad/<CPUID>`；
- CANOpen：需 CAN 分析仪或第二 CAN 节点，验证 SDO 上传/下载与对象字典；
- 在线 OTA：需 MQTT broker 下发固件到 APP1.1，由 `mqtt.c` 写入 APP2、置升级标志后复位完成 BootLoader 切换；
- 板载外设：OLED 显示、按键、继电器、蜂鸣器、AHT20/INA226 读数精度的目视/仪器核验。

## 故障排查记录

**1. 正常启动却打印 `OTA1.2`：`app1_2.hex` 直接烧录覆盖了 APP1**
- **现象**：按 Boot + `app1_1.hex` + `app1_2.hex` 依次用 STM32CubeProgrammer 烧录后，复位输出 `> Normal start...` → `> Start APP1...` → `> OTA1.2`，与预期 `OTA1.1` 不符。
- **定位过程**：查看三个 HEX 的起始地址：`08_boot.hex` 从 `0x08000000` 开始，而 `app1_1.hex` 与 `app1_2.hex` 首行扩展地址后均从 `0x08002000` 开始；检查 `app1.2` 工程 scatter/链接配置，确认其为按“被 BootLoader 拷贝到 APP1 后执行”而链接在 `0x08002000`，并非 APP2 运行地址。因此直接用 `-w app1_2.hex` 烧录时，HEX 中的地址记录把 `app1.2` 写进了 APP1，而不是 `0x08009000` 的 APP2。
- **解决方式**：从原始 Keil 工程取 `app1_1.bin` 与 `app1_2.bin`，用 `STM32_Programmer_CLI -c port=SWD -w <bin> <address> -v` 分别显式写入 `0x08002000` 与 `0x08009000`，Boot 写入 `0x08000000`；同时确认升级标志 `0x0800FFFC` 保持 `0xFFFFFFFF`。
- **结果**：复位后输出 `> Normal start...` → `> Start APP1...` → `> OTA1.1`，APP1.1 正常执行。

**2. 强制升级卡在 `> Start update...`：BootLoader `MoveCode()` 局部 1 KB 数组导致 2 KB 启动栈溢出**
- **现象**：向 `0x0800FFFC` 写入 `0xAAAAAAAA` 后复位，串口输出 BootLoader 横幅与 `> Start update...` 后停住，没有后续 `> Start erase des flash......` 输出；SWD 读回 Flash 发现 APP1、APP2 与升级标志均未改变，说明在擦除/拷贝之前已跑飞。
- **定位过程**：对比 BootLoader 源码与启动文件：`Startup` 中 `Stack_Size EQU 0x800`（仅 2 KB），而 `MoveCode()` 内声明 `unsigned int temp[256];`（1 KB）作为 1024 字节拷贝缓冲，位于栈上；函数入口压栈分配 1 KB 后，再进入 `printf`（串口逐字节阻塞发送 + microlib 格式化调用链）会超出 2 KB 栈空间并触发 HardFault，所以连 `MoveCode` 内第一条 `printf` 都未发出，Flash 也未改动。仅把该缓冲改为静态存储后同一流程一次通过，反证了该定位。
- **解决方式**：将 `MoveCode()` 内拷贝缓冲改为静态存储 `static unsigned int temp[256];`，把 1 KB 从栈上挪到 `.bss`；用 Keil MDK（ARMCC V5.06 update 7）重编译 BootLoader，`boot.axf` 0 Error(s)、0 Warning(s)，生成的 `boot.bin` 由 5940 B 变为 5928 B（Code=5596、RO-data=312、RW-data=20、ZI-data=3180）。源码修复已同步到仓内 `src/08-boot-ota/boot/Core/Src/boot.c`。
- **结果**：将修复后的 BootLoader 烧回 `0x08000000`，保持 APP1=1.1、APP2=1.2 和 `0x0800FFFC=0xAAAAAAAA` 复位，完整输出：`> Start update...` → `> Start erase des flash......` → `> Erase des flash down......` → `> Start copy......` → `> Copy down......` → `> Start erase src flash......` → `> Erase src flash down......` → `> Update down......` → `> Start APP1...` → `> OTA Control` → `> OTA1.2`。再次复位输出 `> Normal start...` → `OTA1.2`；SWD 读回 `0x0800FFF8` 起 8 字节为 `FF FF FF FF FF FF FF FF`（升级标志已随 APP2 擦除清除）。

**3. MQTT 子工程 AT 指令返回 `ERROR`：模组串口通但未完成联网**
- **现象**：`03-mqtt-wifi` 启动后 `AT+CWMODE=1` 返回 `OK`，但 `AT+CWJAP`、`AT+CWSTARTSMART=3,3`、`AT+MQTTUSERCFG...`、`AT+MQTTPUB...` 返回 `ERROR`；`04-mqtt-4g` / `05-mqtt-freertos` / `07-canopen-freertos` 的 `AT+DTUTASK="1","20"` 返回 `ERROR`，但本地 JSON 采集输出仍周期打印。
- **定位过程**：`AT+CWMODE=1` 有 `OK` 说明 USART3 到 ESP8266 的 AT 指令通道、波特率与发送接收正常；后续 `CWJAP` 等失败说明未配置可用 AP、或模组未进入可联网状态；4G 的 `DTUTASK` 返回 `ERROR` 同样说明模组未注册网络/未配置服务器参数（源码中的服务器地址是示例地址）。本地采集与 JSON 组包不依赖模组应答，所以仍能打印数据，但这不等于 MQTT 上报成功。
- **解决方式 / 当前处理**：未伪造联网结果；先在 README 与路线图中明确标为“AT 通道有应答、MQTT 上云待联调”，后续联调时按现场 AP / SIM / broker 配置重试并抓取 MQTTX 实际订阅报文。
- **结果**：待现场网络条件齐备后补测；本次板级验证只确认启动与 AT 串口链路正常。

## 依赖与获取

| 依赖 | 说明 | 获取 |
|---|---|---|
| STM32 HAL 库 | 片上外设驱动，工程自带（仓内保留应用层，HAL 需随完整工程提供） | ST 官方 STM32CubeF1 |
| FreeRTOS | 实时内核，工程配置见 `FreeRTOSConfig.h` | FreeRTOS 官方 |
| FreeModbus | Modbus 协议栈（部分工程引入） | 开源 FreeModbus |
| cJSON | MQTT 上下行 JSON 解析与组包 | 开源 cJSON |
| CANfestival | CANOpen 协议栈与对象字典（`06/07` 工程引入） | 开源 CANfestival |

> 第三方库与编译产物未纳入本仓库；在 Keil MDK / CubeMX 中打开对应 `.ioc` 或工程即可复现。本次 BootLoader 修复版使用 Keil MDK（ARMCC V5.06 update 7）重编译通过。
>
> **源码缺口**：`06-canopen` / `07-canopen-freertos` 引用的 `testslave` 模块（测试从站）归档内未提供源码，仅剩 MDK 编译产物；仓内 main / modbus 等应用层源码已保留。

## 实测证据与待补素材

**已留证据**
- 串口实测汇总日志： [`assets/f103-bringup-test-log.txt`](assets/f103-bringup-test-log.txt)（2026-12-26，01–08 烧录启动、08 修复前强制升级卡死、修复后强制升级与升级后复位、恢复 APP1.1 常态，含关键串口输出）；
- 历史 MQTTX 订阅截图： [`assets/mqttx-subscribe.png`](assets/mqttx-subscribe.png)（课程原工程阶段的 MQTTX 订阅 `stm32/ysl` 主题参考图，非 2026-12-26 本次板测结果；本次因模组未联网未重新抓取）。

**待补素材**
| 素材 | 工具 / 条件 | 预期现象 |
|---|---|---|
| Modbus RTU 主机问答录屏/报文截图 | RS485 转换器接 USART2/SP3485 + PC Modbus 主站（或 Qt 上位机 Modbus 页） | 读到保持寄存器数据；写命令位后 LED/蜂鸣器/继电器动作 |
| MQTTX 上云截图 | ESP8266 配网（或 4G 模组联网）+ 可达 broker | 订阅 `STM32V9/UPLoad/<CPUID>` 收到周期 JSON；下行主题命令被执行 |
| CANOpen SDO 报文抓包 | CAN 分析仪 / candle 适配器 + 第二节点 | 对象字典 SDO 上传/下载应答帧 |
| 在线 OTA 演示视频 | MQTT broker 下发 `app1.2` 固件到 APP1.1 | `Erase APP2 ...` → 写入进度 → 复位 → BootLoader 拷贝 → `OTA1.2` |
| OLED 与外设动作实拍 | 板卡上电目视 | OLED 显示状态、LED/继电器/蜂鸣器按命令动作 |
| 板卡实物与接线照片 | 手机/相机 | STM32F103 终端板、ST-Link、CH340 接线与上电状态 |

## 已知限制与后续计划

**已知限制**
- **外部总线/联网对端未联调**：01/02 的 Modbus RTU 只验证了板端启动与从站初始化打印，未接 RS485 主机验证真实问答；03/04/05 的 MQTT 模组 AT 通道有应答但未配网/未连 broker，MQTT 上云未通过；06/07 的 CANOpen 缺 CAN 对端与 `testslave` 源码，SDO 与对象字典交互未验证。
- **BootLoader 仅做栈顶检查**：没有固件长度 / CRC / 签名校验，也没有 A/B 失败回退；APP2 在拷贝完成后立即擦除，当前不具备“双备份回滚”能力。
- **在线 OTA 下载未实测**：已实测的是强制写入 `0x0800FFFC=0xAAAAAAAA` 后 BootLoader 的双区拷贝与跳转；APP1.1 通过 MQTT 下载固件写 APP2 的链路未联网验证。
- **传感器与外设未做精度/动作核验**：04/05/07 的周期 JSON 中 RH/VO/CU/PW 存在 0 值，不能作为温湿度/电流/电压精度证据；OLED、按键、继电器、蜂鸣器、AHT20/INA226 未目视或仪器核验；W25Q32/AT24C02/RTC 等板载器件未测试。
- **源码缺口**：`06-canopen` / `07-canopen-freertos` 所需 `testslave` 模块源码未入仓，`06/07` 无法仅凭仓内源码直接完整重建。

**后续计划**
- 接 RS485 适配器与 PC 主站完成 Modbus RTU 读写与命令位控制实测；
- 配置 ESP8266 / 4G 模组接入可达 broker，补 MQTT 上下行与在线 OTA 演示；
- 接 CAN 分析仪或第二节点验证 CANOpen SDO，并补齐 `testslave` 源码或替代测试从站说明；
- 为 BootLoader 增加固件长度/CRC 校验与升级失败保护，再评估是否需要真正的 A/B 回滚；
- 补 OLED/外设动作实拍、板卡接线照片与在线 OTA 录屏，完善 `assets/` 证据。

## 设计取舍

- **裸机 → RTOS 递进**：同一通信主题先给轮询实现，再给 FreeRTOS 任务化实现，便于对比任务划分、优先级与调度开销，而不是一开始就上 RTOS。
- **联网走模组 AT 串口**：MCU 侧应用层只负责采集组包与 JSON 解析，TCP/MQTT 协议栈由 ESP8266 / 4G 模组承担，主控不跑联网协议栈，降低 MCU 资源占用。
- **BootLoader + 双应用分区升级**：引导程序负责升级标志判断、APP2→APP1 分区拷贝与栈顶检查；新固件先写入 APP2 暂存区，APP1 在拷贝完成前保留旧版本。当前实现不含 CRC/签名校验与 A/B 回滚，APP2 拷贝后即擦除。
- **采集 / 显示主干复用**：Modbus、MQTT、CANOpen 叠加在同一套传感器采集与 OLED 显示主干上，总线与联网层可独立替换。

## 异常与容错

**源码已实现的校验与错误处理：**
- **总线帧校验**：Modbus 从站先校验设备地址、功能码与 CRC，错误帧不进入保持寄存器处理。
- **模组指令超时**：每条 AT 指令经 `Test_WIFI4G_CMD_Status(timeout)` 等待应答，超时或应答异常返回 `WIFI4G_ERROR`。
- **采样与读取保护**：ADC 转换带超时轮询；传感器读取按状态位忙等待；cJSON 在内存分配 / 解析失败时返回错误，不继续解包。

**本工程未实现、属后续可扩展项：**
- MQTT 断线自动重连与退避重试；独立看门狗与喂狗策略；关键参数掉电持久化。这些在归档源码中未体现，不作为已实现能力陈述。

## 难点与亮点

- **双分区 OTA**：BootLoader 识别升级标志、将 APP2 整区拷贝到 APP1、擦除 APP2，并通过栈顶地址合法性检查后重设 MSP 跳转；实机定位并修复 `MoveCode()` 局部 1 KB 数组在 2 KB 启动栈上叠加 `printf` 调用链导致的栈溢出问题，修复后强制升级切换与复位清标志全流程通过；
- **协议栈递进移植**：从 Modbus 到 MQTT 再到 CANOpen，同一套采集/显示主干上叠加不同总线；
- **裸机 → RTOS 演进**：同一通信主题分别给出轮询与 FreeRTOS 多任务两种实现，便于对比任务划分与调度；
- **联网链路代码闭环**：采集组包、ESP8266/4G AT 指令、MQTT 上行与 cJSON 下行解析已实现；当前模组未配网、云平台联调待补（见“已知限制与后续计划”）。

## 个人贡献边界

- **本人整理与实现**：8 个子工程的应用层固件、工程配置与文档；2026-12-26 在真实 STM32F103C8T6 板上完成 01–08 烧录与串口启动实测，定位并将 BootLoader `MoveCode()` 拷贝缓冲改为静态存储、重编译并验证 08 双分区强制升级流程。
- **板卡归属**：STM32F103C8T6 V9 终端板沿用既有原理图与外设，不主张独立画板。
- **第三方 / 采购成品**：STM32 HAL 库、FreeRTOS 内核、FreeModbus、cJSON、CANfestival 等协议栈 / 组件未入仓，按官方渠道获取；传感器、收发器等板上器件为采购部件。
