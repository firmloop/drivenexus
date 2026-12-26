# PineCAM 板卡参考档案（从云电脑资料整理）

> 仓内位置：`projects/pineacam-multimodal-agent/boards/`；板端部署路径：`/root/pinecam_boards/`。

这一步不是继续做“通用大模型识别所有板子”，而是给松果 CAM 准备一套**固定板卡参考档案**：

- 一次只拍一块板；
- 先用 OCR/特征匹配确认是哪块板；
- 再把实拍图对齐到参考图，在固定 ROI 里做确定性检查；
- 大模型只负责“拍照问答/异常描述”，不负责判正常/异常。

## 一、云电脑里实际找到的资料

来源目录：`/home/user/Doubao/chats/38457529766886658/`

| 板卡 | 原理图 | 高清参考图来源 |
|---|---|---|
| STM32F103V9.2 | `源码梳理/原理图/STM32F103开发板V9/02-原理图/STM32F103C8T6-V9.2.pdf`；`04-课程配套开发板资料/STM32F103开发板V9.rar` 内也有 V9.2 PDF | `00-课程大纲与配套硬件介绍/00-嵌入式全栈工程师配套硬件.pdf` 第 2 页板卡照片（1111×934） |
| STM32F407V2.2 | `源码梳理/原理图/STM32F407开发板V2/02-原理图/SCH_STM32F407-V22_2025-09-25.pdf` | `STM32F407开发板V2.rar` 内 `02-原理图/SMT2507074610_T.png`（4096×2344 顶面渲染图） |
| i.MX6ULL V2 | `源码梳理/原理图/IMX6ULL开发板V2/02-原理图/SCH_IMX6ULV21_2026-01-16.pdf` | `00-嵌入式全栈工程师配套硬件.pdf` 第 3 页板卡照片（1073×884；板卡丝印实际为 `IMX6ULL V2`） |
| HPM5E3Y V1.1 | `源码梳理/原理图/HPM5E3Y/SCH_HPM5E3Y-V11_2026-10-28.pdf` | `HPM5E3Y平台V1.zip` 内 `02-原理图/3D_HPM5E3Y-260928_2026-09-29-1791695563652-1.png`（2002×1079 3D 渲染图） |
| RK3506 V1 | `RK3506开发板V1.zip` 内 `02-原理图/SCH_RK3506V12_2026-06-29.pdf`；EDA 文件 `源码梳理/原理图/RK3506/main/RK3506V13.epru` | `RK3506开发板V1.zip` 内 `02-原理图/SMT2605195136_T.png`（4096×3032 顶面渲染图）；同目录有 `_B.png` 底面图 |

说明：

- `04-课程配套开发板资料/` 里共 5 个包，分别就是上面的 5 块板。
- 另外的辅助工具板（USB 转串口、CAN 分析仪、逻辑分析仪、电源监测仪、ST-Link）在硬件 PDF 里也有照片，但它们不是 DriveNexus 的主节点板卡，这一版未纳入板卡档案。
- RK3506 有版本号不一致：丝印是 `RK3506 V1`，原理图 PDF 文件名是 V12，EDA 工程文件名是 V13。本档案统一用 `rk3506_v1`，不把修订号写死。
- HPM5E3Y 和 RK3506 暂时拿到的参考图是 EDA 渲染图，不是实物拍照；真正部署后需要用实拍画面再校一次对齐。

## 二、本档案内容

```
boards/
├── README.md
├── boards.json                 # 5 块板、51 个检查点、身份识别规则
├── images/                     # 5 张顶面参考图
└── overlays/                   # 把 ROI 画在参考图上的人工核对图
```

身份匹配代码在 [`../firmware/board_profiles.py`](../firmware/board_profiles.py)，单测在 [`../tests/test_board_profiles.py`](../tests/test_board_profiles.py)。

`boards.json` 的坐标统一是**参考图上的归一化坐标** `[x0, y0, x1, y1]`，左上角为原点。每个检查点字段：

- `id`：检查点编号，例如 `board_silkscreen`、`mcu`、`oled`、`power_led`
- `label`：中文名称
- `kind`：`ocr`（读字）、`led`（灯态）、`presence`（目标在不在）
- `roi`：参考图 ROI；实拍图需要先对齐再映射过去
- `expected_keywords` / `source`：OCR 期望关键词或原理图出处

每块板还标了 `visual_only` 和 `electronic_only`，把边界写死：

- **摄像头能做的**：型号丝印、主控封装、连接器/按键/跳线/继电器有没有出现在画面里、LED 亮没亮（上电且曝光可控时）、屏幕上的文字；
- **只能电子测试的**：供电电压/电流、I2C/SPI/RS485/CAN/EtherCAT 通信、晶振频率、FOC 电流采样、烧录和程序运行状态。

## 三、5 块板的档案摘要

| 板卡 ID | 身份 OCR 关键词 | 主要可见检查点 | 明确不能靠 CAM 判的 |
|---|---|---|---|
| `stm32f103_v92` | STM32F103 / V9.2 | 型号丝印、主控、OLED、BOOT 跳线、电源灯、LED1/2、按键、继电器、排座 | 电压电流、AHT20/Flash 通信、CAN/RS485、晶振、烧录状态 |
| `stm32f407_v22` | STM32F407ZG / V2 | 型号丝印、主控、SRAM、W25Q128、电源灯、按键、电源座、RS232/RS485/CAN、网口、LCD 座 | 以太网链路、Modbus 轮询、RT-Thread/LVGL、Flash 读写、OTA |
| `imx6ull_v2` | IMX6ULL / V2 | 型号丝印、核心板、启动拨码、复位键、Flash/EEPROM、LCD 座、电源、4G 模块、按键、USB OTG | Linux 启动、LCD/触摸驱动、传感器通信、网络、OTA |
| `hpm5e3y_v11` | ECAT-IN / BOOT 等组合 | 主控、3 个 BOOT 键、ECAT IN/OUT、电机端子、多摩川口、RS485、CANFD、USB/JTAG、LED/KEY1 | FOC、SSC/ESI/PDO、CiA402、125 μs 同步、相电流 |
| `rk3506_v1` | RK3506 / V1 | 型号丝印、主控区、SW1–SW3、网口、USB 调试口、电源座、电源灯、RS232/485/CAN 排座、MIPI LCD 座、RTC 电池 | Linux 启动、IgH 主站、WKC/DC、IP、周期抖动 |

## 四、当前接入进度

1. 已完成：`images/`、`boards.json` 已部署到 PineCAM `/root/pinecam_boards/`，板端 `/root/board_profiles.py` 可加载 5 块板档案。
2. 已完成（固件 2.1.0）：`pinecam_agent.py` 新增 `board_profile` 规则并作为默认清单首项；先拍整板图，用 `identity` 关键词匹配板卡，唯一最高分才返回 `match/normal`，同分或无命中转 `review/review`，**不让 VLM 猜板卡**；触摸屏候选板卡人工选择界面尚未实现。
3. 待做：实拍图到参考图的对齐——用板框/特征点把实拍图映射到参考图，再把 `roi` 映射到实拍图；没对齐成功就明确报“未对齐，不判”。
4. 待做：确定性 ROI 规则——只对 `kind=ocr/led/presence` 的 ROI 出结果；看不清/过曝/遮挡统一是“待复核”，不算异常。
5. 待做：VLM 只保留拍照问答和画面描述；结果里必须带板卡 ID、参考图名、ROI、实拍证据图、固件版本和时间。
6. 已完成（采集侧）：固件 2.1.0 改为 1280×960 + `skip_frames(10)` 等待自动曝光稳定，真实 STM32F103 实拍整板清晰、丝印可读；固定俯拍工装和均匀补光仍待现场布置。

## 五、已验证/未验证

- 已验证：5 张参考图与 `boards.json` 路径存在；51 个 ROI 都在 0–1 内且无重复 ID；人工看过 5 张 `overlays/`，ROI 都落在对应对象上。
- 已验证（2026-12-26，固件 2.1.0）：真实 STM32F103 V9.2 开发板实拍经 MQTT 触发 `board_profile`，OCR 命中 `STM32F103`、`V9.2`，返回 `match/normal`、`boardId=stm32f103_v92`；同分候选、未知文字、空文字的本地单测均转 `review/review` 或 `unknown/review`。
- 未验证：还没有在 PineCAM 实机上跑“实拍图→参考图对齐→ROI 检查”；这一步要接着做，且必须用实拍结果重新校正 ROI。
- 未验证：其他 4 块板尚未逐块实拍验证；HPM5E3Y/RK3506 当前只有 EDA 渲染图参考图。
- 未验证：小封装电阻电容、焊点虚焊、芯片引脚状态，当前摄像头分辨率和这套参考图都不支持，不要把能力写成 AOI。