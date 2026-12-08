# Qt 嵌入式微桌面（应用矩阵 + 中英文软键盘输入法）

## 项目简介

> 所属层级：**L2 · 人机交互域**（嵌入式触摸屏 HMI 外壳、应用矩阵与输入法）
>
> 跨系统对接关系与配对接口见根目录 README「跨子系统交互矩阵」。

面向 **i.MX6 嵌入式 Linux 触摸屏** 的 Qt5 微桌面（Micro Desktop）外壳系统：一个桌面主框架负责应用清单、自启动与应用切换，下挂一组独立 Qt 应用（传感器、GPIO、按键、WiFi、定时器、MQTT 上云、HTTP OTA），并集成一套 **Qt5 中英文软键盘输入法插件**，构成可在设备上直接操作的完整图形桌面环境。

## 应用场景与痛点

面向带触摸屏的嵌入式整机 / 工业平板：设备需要一个本地操作桌面来承载状态查看、外设操作、联网与升级入口，并支持中文输入；痛点是嵌入式 Linux 上往往缺通用桌面外壳，各应用各自为政，也没有可用的软键盘。本微桌面提供应用清单、自启动与应用切换，下挂一组设备应用，并集成中英文软键盘输入法插件。

## 硬件 / 平台

| 项 | 内容 |
|---|---|
| 目标板 | i.MX6（ARM 32bit），触摸屏 |
| 框架 | Qt 5.15（Widgets），C++ |
| 系统 | Ubuntu 22.04 根文件系统 / 嵌入式 Linux |
| 交叉编译 | IMX6 Qt 5.15.8 GCC 32bit；PC 侧 Qt 5.15.2 GCC 64bit 可仿真 |
| 通信 | 串口/CAN/GPIO、WiFi、MQTT、HTTP 固件下载 |

## 板载接口（原理图印证，IMX6ULV21）

> 板级引脚在 Linux 设备树 / BSP 层配置，仓内 Qt 应用层不直接操作寄存器；下表为原理图上的接口类别与网络名。

| 类别 | 接口 / 网络 | 说明 |
|---|---|---|
| 主控 | NXP i.MX6ULL（ARM Cortex-A7，32 bit） | 核心板 SoC |
| 显示 | LCD 并口（DATA0–23、HSYNC / VSYNC / DE / PCLK / RESET / PWREN）+ 触摸 | 触摸屏 HMI |
| 网络 | ENET1 / ENET2 双路以太网（MDIO：MDC / MDDC） | 有线联网 |
| USB | USB OTG1 / OTG2（DP / DN / ID / VBUS） | 外设接入 / 下载 |
| 串行 | UART1 / UART2 / UART3 / UART7（TXD / RXD / CTS / RTS） | 串口模组 / 调试 |
| 现场总线 | CAN1 / CAN2、I2C1 / I2C2、SPI1 | 板级外设扩展 |
| 存储 | NAND Flash、SD1 卡 | 根文件系统与数据存储 |
| 人机 | 按键（KEY_OK / ESC / UP / DOWN / LEFT / RIGHT）、LCD 背光 | 触摸屏操作 |

## 板载器件（原理图印证，IMX6ULV21）

> 型号取自原理图位号旁标注；阻容、排阻、连接器等无源件按类别归并。

| 类别 | 型号 | 用途 |
|---|---|---|
| 网络 | HR911105A 网口变压器座；RTL8188EUS-13 USB WiFi 模组 | 双以太网 + 无线联网 |
| 总线 | SIT1040T CAN 收发器；SP3485EN-L/TR RS485 收发器 | CAN / RS485 现场总线扩展 |
| 调试串口 | CH340G / CH340 USB 转串口 | 板级调试 |
| 传感 / 监测 | AHT20 温湿度传感器；INA226 电压电流监测；AT24C02 I²C EEPROM | 板载外设与参数存储 |
| 保护 / 滤波 | SRV05-4 USB ESD 防护阵列；BLM21 磁珠 | 接口保护与电源滤波 |
| 电源 | UZ1085L-33 LDO（3.3 V）；VDD_5V / 3V3 / 1V8 电源轨 | 板级供电 |

## 技术栈

- 桌面外壳：QWidget 绘制、应用项模型、自启动判断、进程拉起
- 应用矩阵：独立 `.pro` 工程，界面 + 业务逻辑分离
- 输入法：Qt 平台上下文插件（platforminputcontexts），拼音引擎 + 中英文软键盘
- 联网：QtMqtt 上报、HTTP 客户端分块下载固件、CRC32 校验
- 信号槽：应用开关状态、下载进度/状态/完成事件跨对象通信

## 系统架构

```
┌──────────────────────────────────────────────────────────┐
│ MicroDesktop 桌面主框架                                    │
│   应用清单(AppItem) · 自启动 · 桌面/应用切换 · 后台绘制      │
├────────────┬────────────┬────────────┬─────────────────┤
│ Sensor     │ GPIO       │ Key        │ Wifi            │
│ 传感器采集  │ GPIO 控制   │ 按键/键盘   │ WiFi 连接配置    │
├────────────┼────────────┼────────────┼─────────────────┤
│ Timer      │ AutoManager│ Mqtt       │ im 软键盘输入法  │
│ 定时器      │ 应用开关管理 │ 上云+HTTP OTA│ 拼音引擎/中英文  │
└────────────┴────────────┴────────────┴─────────────────┘
```

## 模块划分

| 模块 | 工程 | 职责 |
|---|---|---|
| `MicroDesktop` | 桌面主框架 | `AppItem`（ID/名称/图标/执行路径/运行状态）、自启动应用判断、桌面与应用切换、`paintEvent` 背景绘制 |
| `AutoManager` | 应用管理 | `appswitch` 单应用开关控件，点击发出 `switchStateChanged` 信号；应用启停管理 |
| `Sensor` | 传感器应用 | 定时采集（`timer_timeout`），界面展示温湿度等数据 |
| `GPIO` | GPIO 控制 | 板级 GPIO 电平/方向控制界面 |
| `Key` | 按键应用 | 按键事件采集与界面响应 |
| `Wifi` | WiFi 配置 | 输入 SSID/密码，发起 WiFi 连接 |
| `Timer` | 定时器应用 | 定时任务/倒计时界面 |
| `Mqtt` | 上云 + OTA | 传感器数据组 JSON 上报；HTTP 下载固件到 `download/`，CRC32 校验，进度/状态/完成回调 |
| `im` | 软键盘输入法 | Qt5 平台输入法插件：`core` 核心库、`ui` 组件库、`imvirtualkeyboard` 拼音输入插件与拼音字典 |
| `simpleclient` | MQTT 示例 | 精简 QtMqtt 连接/发布/订阅示例 |

> **源码缺口说明**：`im/ui/widgetfactory.cpp` 是桌面应用工厂，注册了背光、ADC、网络、4G、SPI、OpenGL、RTC、串口、SQLite、About、WiFi、终端等预留界面类；这些下挂 widget 的头文件与实现不在归档源码内（归档即未提供），仓内仅含桌面框架与上表所列已提供的应用工程。

## 关键设计

### 桌面框架与应用拉起
- `AppItem` 保存每个应用的 ID、名称、图标路径、可执行路径与运行状态；
- `hasAutoStartApp()` / `startWithAutoApp()` 判断并直接启动自启动应用（不进桌面），否则 `showDesktop()` 展示桌面；
- 主框架按应用配置拉起对应独立进程，实现桌面与应用解耦。

### 软键盘输入法
- 工程分三层：`core`（核心功能库 `libcore`）、`ui`（组件库 `libui`）、`imvirtualkeyboard`（输入法插件 `libIM`，含拼音引擎与字典 `dict_pinyin.dat`）；
- 作为 Qt `platforminputcontexts` 插件加载，输入框聚焦时自动弹出软键盘，支持中英文输入；部署路径通过 `QT_PLUGIN_PATH` 或系统插件目录指定。
- 显示模式：默认跟随输入框位置；应用可经 `qApp->setProperty("bottom", true)` 让键盘固定在窗口底部。

### MQTT 上云与 HTTP OTA
- 传感器数据组 JSON 经 MQTT 上报云平台；设备侧主题约定：
  - 遥测上报：`v1/devices/me/telemetry`
  - 属性上报：`v1/devices/me/attributes`
  - RPC 请求：`v1/devices/me/rpc/request/+`；RPC 响应：`v1/devices/me/rpc/response/<requestId>`
- 上行遥测字段（源码实测）：`TP` 温度、`RH` 湿度、`VR` 电位器电压、`VO` 母线电压、`CU` 电流、`PW` 功率、`CPU` CPU 温度；
- 下行 RPC 以 `method` + `params` 下发：`led1Set` / `led2Set` / `io1Set` / `beepSet` 等置位命令，`led1Status` / `led2Status` / `io1Status` / `beepStatus` 等状态查询，状态经响应主题回发平台；
- `http_ota`：`startDownload(host, fwSize, downloadDir, …)` 经 HTTP 拉取固件，`progress(percent)` 上报进度，`finished(success, error)` 回调结果，校验算法支持 CRC32；固件落地设备 `download/` 目录。

## 目录结构

```
src/
├── MicroDesktop/        # 桌面主框架
├── AutoManager/        # 应用开关管理
├── Sensor/             # 传感器采集应用
├── GPIO/               # GPIO 控制应用
├── Key/                # 按键应用
├── Wifi/               # WiFi 配置应用
├── Timer/              # 定时器应用
├── Mqtt/               # MQTT 上云 + HTTP OTA
├── im/                 # 中英文软键盘输入法插件
│   ├── core/            # 核心功能库
│   ├── ui/             # UI 组件库
│   └── imvirtualkeyboard/  # 拼音输入插件 + 字典
└── simpleclient/        # 精简 MQTT 示例
```

各应用含 `*.pro` 工程文件与 `*.cpp/*.h/*.ui` 源码；`im` 另含 `README.md` 部署指南与故障排除说明。

## 构建与部署

| 项 | 内容 |
|---|---|
| 工具链 / IDE | Qt Creator + Qt 5.15；PC 侧 Qt 5.15.2 GCC 64bit 可仿真；i.MX6 用 Qt 5.15.8 GCC 32bit 交叉工具链 |
| 目标环境 | PC Ubuntu 22.04 仿真 / i.MX6 嵌入式 Linux 触摸屏 |
| 前置依赖 | QtMqtt 库；拼音字典 `dict_pinyin.dat` |

**构建步骤**
1. PC 仿真：Qt Creator 打开各应用 `.pro`，qmake 后编译 Release，桌面直接运行；
2. 交叉部署：在 i.MX6 交叉工具链环境下编译各应用，连同 Qt 运行库推送到根文件系统；
3. 输入法插件：编译 `imvirtualkeyboard` 生成 `libIM.so`，拷贝到目标 Qt 的 `plugins/platforminputcontexts/` 目录，或启动前通过 `QT_PLUGIN_PATH` 指定插件路径。

**运行样例**
- **桌面框架**：启动后进入 MicroDesktop 桌面，展示应用清单；配置为自启动的应用直接拉起，否则停留在桌面等待选择。
- **功能应用**：Sensor 周期采集刷新温湿度等数据；GPIO / Key / Wifi / Timer 各自完成电平控制、按键响应、网络配置与定时任务界面。
- **输入法**：任意输入框聚焦时弹出软键盘，可切换中英文输入；插件路径与系统 Qt 版本需保持一致。
- **上云与 OTA**：Mqtt 应用组 JSON 上报云平台；HTTP 下载固件到 `download/`，进度经信号回调刷新界面，完成后做 CRC32 校验并上报结果。

> **运行界面截图待补**：未提供微桌面主框架、应用矩阵与输入法弹窗的运行截图，仓内暂以系统架构图、源码结构与上述运行流程为说明依据；PC 仿真或 i.MX6 真机界面截图待上机补充，未配图处不臆造运行画面。

> **示例地址说明**：部署文档与网络配置注释中出现的 `192.168.2.7`、`172.16.24.112` 为示例局域网地址，联调时按现场设备 IP / 网关修改。

## 依赖与获取

| 依赖 | 说明 | 获取 |
|---|---|---|
| Qt 5.15 | Widgets / Network / MQTT | Qt 官方（含 i.MX6 交叉编译版） |
| QtMqtt | MQTT 客户端库 | QtMqtt 源码（随文件系统编译部署） |
| 拼音字典 | 输入法运行时词库 | 工程 `pinyin/data/dict_pinyin.dat` |

> 编译产物（`build/`、`*.o`、`*.so`、`moc_*`）、第三方 QtMqtt 源码包与 IDE 缓存未纳入本仓库；在 PC Qt 环境可仿真部分界面，i.MX6 上需用交叉编译工具链与对应 Qt 库构建部署。

## 设计取舍

- **外壳与应用解耦**：桌面主框架只负责应用清单、自启动与切换，各应用（Sensor / GPIO / Key / WiFi / Timer / MQTT / HTTP OTA）为独立 Qt 工程，业务逻辑互不耦合。
- **输入法插件化**：中英文软键盘作为 Qt5 输入法插件接入，不侵入各应用业务，桌面与输入能力分离。
- **应用内职责单一**：每个应用围绕自身硬件入口组织——定时器采集、GPIO 电平控制、按键响应、网络配置或升级流程，便于单独调试与替换。

## 异常与容错

**源码已实现的校验与错误处理：**
- **子进程错误处理**：应用经 `QProcess` 拉起，`errorOccurred` 信号接入 `onChildProcessError`，按 `FailedToStart` 等进程错误分类记录；自启动失败写入告警。
- **OTA 完整性校验**：固件下载后做 CRC32 校验，校验失败即上报「校验失败 / CRC32 校验失败」，不执行安装。
- **外设操作日志**：GPIO 写 LED / 蜂鸣器失败时打印日志；WiFi 状态经定时器周期巡检。

**本工程未实现、属后续可扩展项：**
- 应用崩溃后的守护与自动重启；OTA 断点续传；桌面配置 / 应用状态的掉电持久化恢复。工程源码未体现，不作为已实现能力陈述。

## 难点与亮点

- **完整嵌入式桌面形态**：主框架 + 多应用 + 输入法插件，接近真实工业 HMI 设备的软件结构；
- **插件化输入法**：独立三层输入法工程，拼音引擎与 UI 分离，可挂到任意 Qt 输入框；
- **设备端 OTA 闭环**：桌面侧 MQTT 上报 + HTTP 固件下载 + CRC32 校验，与下位机升级链路呼应；
- **双目标构建**：同一套代码兼顾 PC 仿真与 i.MX6 ARM 32bit 交叉部署。

## 个人贡献边界

- **本人整理与实现**：桌面外壳、应用矩阵与中英文软键盘输入法插件源码及文档。
- **板卡归属**：i.MX6ULL V2 微桌面板沿用既有原理图与外设，不主张独立画板。
- **第三方**：Qt5 框架、QtMqtt 等未随仓提供，按官方渠道获取。
