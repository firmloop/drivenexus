# 松果 CAM 多模态巡检终端（OpenBMB 套件 · 台架版已落地）

> 所属能力域：**⑤ 边缘智能域**（非实时多模态巡检终端，不接入 L3 EtherCAT 实时控制环）

> **当前状态**：板端 checklist 驱动巡检、结构化视觉/OCR 识别、本地规则分级、屏显反馈、MQTT 上报、巡检历史与班次小结，以及 Qt 上位机 PineCAM 页已联调跑通（设备 `maixcam2-943c`）。语音播报、CPM Harness 外设工具、ThingsBoard 通道与 RK3588 本地推理仍属后续规划，不计入已实现能力。

## 1. 项目简介

### 定位

面向电控平台现场的**多模态巡检终端**，作为 DriveNexus DCP 平台在 **⑤ 边缘智能域** 的现场感知入口：基于松果 CAM（硬件基于 Sipeed MaixCAM2，主控爱芯元智 AX630C），集成摄像头与 640×480 电容触摸屏，经 OpenBMB 模型 API 完成图像理解与 OCR；板端按巡检清单做本地规则判定与告警分级，在屏幕上给出任务与结果反馈，并经 MQTT 将结构化事件上报 Qt 上位机。

终端独立承担非实时巡检任务，**不进入 L3 EtherCAT 实时控制周期**，不直接下发运动控制指令；后续与平台对接复用现有 MQTT 通信族。

### 当前已实现能力（板端 + Qt 上位机联调）

| 能力 | 落地形态 | 状态 |
|---|---|---|
| 巡检清单与任务选择 | `/root/pinecam_checklist.json`（`bench-v1`，6 个任务），Qt 下拉框选择与下发 | 已落地 |
| 结构化视觉识别 | MiniCPM-V 按任务提示词输出 JSON（目标可见性、观察描述、异常迹象、指示灯等） | 已落地 |
| 铭牌 OCR 核对 | MiniCPM-OCR 提取文字，匹配清单关键词 `DriveNexus` / `DCP` | 已落地 |
| 本地规则判定与分级 | `verdict ∈ match/review/unknown`、`level ∈ normal/review/alert` 由板端规则给出 | 已落地 |
| 本地屏显与触摸面板 | 640×480 屏：任务条（点按切换）、最近结果/班次小结卡片、底部“立即巡检”按钮 | 板端运行 |
| MQTT 双向链路 | `PINECAM/UPLoad/<deviceId>` / `PINECAM/DownLoad/<deviceId>`，支持 `captureNow`、`taskId`、`setTask`、`summary` | 已联调 |
| 巡检记录与班次小结 | 板端追加 `/root/pinecam_events.jsonl`；Qt 展示本机累计统计与历史表格；`summary` 统计正常/待复核/告警/不确定 | 已落地 |
| 开机自启 | `pinecam-agent.service`（`enabled`，`Restart=always`，`Conflicts=launcher.service`） | 实测重启后自启 |
| Qt 上位机 PineCAM 页 | 任务选择、拍照巡检、生成班次小结、结构化结果卡、统计、历史表、通信日志 | 已重编译并实机联调 |

### 尚未实现（后续规划）

- 语音交互与 TTS 播报（MiniCPM-o / VoxCPM）、角色与音色切换；
- CPM Harness 工具封装、PMOD LED/舵机/传感器与本地灯效/动作姿态表；
- ThingsBoard telemetry / attributes / RPC 通道；
- 人员越界/防护装备识别、问答播报 `qa`、心跳 `heartbeat` 等事件；
- 仪表阈值基线默认配置（当前 `meter` 任务只记录读数并转人工复核，可在清单中加 `min` / `max` 启用自动越界判定）。

### 个人贡献边界

- **本人实现**：板端采集与模型 API 调用、清单驱动提示词、结构化解析与本地规则层、屏显巡检面板、MQTT 上下行、历史与小结、systemd 服务及 Qt PineCAM 页；
- **沿用平台既有**：一期 L1 采集终端 / 网关、L2 上位机 / 微桌面、L3 主从站的既有链路与协议约定；
- **第三方 / 采购成品**：OpenBMB 模型 API、MaixPy / MaixCDK 框架、松果 CAM 硬件本体按官方渠道获取，不复制进仓。

## 2. 硬件 / 平台

| 项 | 板载能力 | 用途 |
|---|---|---|
| 主控 | 爱芯元智 AX630C：2× Cortex-A53 @1.2 GHz + 1× RISC-V E907；NPU 3.2 TOPS @INT8 / 12.8 TOPS @INT4 | 板端预处理；NPU 跑预装 YOLO / Pose 等传统算法 |
| 摄像头 | 最高 8MP @30fps | 实物、丝印、铭牌、面板画面采集（当前拍照 640×480 JPEG） |
| 显示 | 2.4 英寸 IPS 电容触摸屏，640×480 | 任务条、结果卡、班次小结与操作按钮 |
| 音频 | 双麦克风 + 板载功放 + 1W 扬声器 | 语音收音与 TTS 播报（当前未接入应用） |
| 无线 / 连接 | Wi-Fi 6 + 蓝牙 5.4；USB 2.0 Type-C（Device / Host） | 模型 API 联网调用；MQTT 上报；USB 调试 |
| 扩展 | PMOD 20 IO：I2C / SPI / UART / ADC / PWM | 按键、LED、舵机、传感器与预留总线对接（当前未接入应用） |
| 传感器 | 六轴 IMU、RTC | 姿态识别、时间戳（当前未接入应用） |
| 安装 | 1/4 英寸标准螺纹孔 | 固定于支架、三脚架或设备台架 |
| 系统 | Ubuntu 22.04 LTS（aarch64），Python 3.13.2，paho-mqtt 2.x | 板端应用运行环境 |

> **模型与算力口径**：MiniCPM 系列模型以 API 形式开放，板子联网绑定后调用，**不在板上本地部署大模型**；板上 NPU 仅承担预装传统视觉算法。本地大模型端侧部署归 RK3588 备选算力节点方向。

## 3. 当前实现技术栈

- **板端应用**：Python 3 + MaixPy（`maix.camera` / `maix.display` / `maix.image` / `maix.touchscreen`）+ paho-mqtt 2.x；
- **模型分工**：MiniCPM-V-4.7-1B 做任务化图像理解（提示词约束输出 JSON），MiniCPM-OCR-1.0 做铭牌丝印文字提取；
- **规则层**：板端 `judge()` 解析模型 JSON/OCR 文本，统一产出 `verdict`、`level`、`note`、`fields`；关键词告警与阈值比较在本地完成，模型不直接定级、不输出“合格/不合格”；
- **并发模型**：MQTT 网络线程只入队，主线程处理下行与触摸并绘制界面；耗时采集/模型调用/发布放入后台线程，`busy` 互斥避免重复触发；
- **屏显**：640×480 界面，任务条点按轮换 6 个任务，底部按钮触发当前任务，“立即巡检”与 Qt 下发共享同一 `inspect()` 流程；
- **持久化**：每次 `check` 事件追加 `/root/pinecam_events.jsonl`，启动时恢复最近一次结果，`summary` 从历史统计班次数据；
- **启动方式**：`pinecam-agent.service` 自启；与桌面 `launcher.service` 冲突，服务单元设置 `Conflicts=launcher.service`，开机直接进入巡检面板。

## 4. 系统架构与对接

### 4.1 当前数据闭环

```
触摸“立即巡检” / Qt 下发 captureNow(+taskId)
              │
              ▼
     拍照 /root/shot.jpg（640×480 JPEG）
              │
              ├─ 普通任务 → MiniCPM-V-4.7-1B（任务结构化提示词）
              └─ label 任务 → MiniCPM-OCR-1.0（铭牌文字）
              │
              ▼
   本地规则 judge() → verdict / level / note / fields
              │
   ┌──────────┴───────────┐
   ▼                      ▼
640×480 触摸屏标签页     /root/pinecam_events.jsonl
（任务/结果/小结）              │
   ▲                           ▼
   │                  MQTT → Qt 上位机 PineCAM 页
触摸切换任务/触发      （结果卡/统计/历史/日志）
```

- **职责分离**：模型只做观察与文字提取；分级规则、关键词核对、状态机与上报全部在板端应用层完成；
- **非实时**：视觉任务与 L3 周期控制异步，互不占用；
- **Qt 侧**：选择任务后下发 `{"captureNow":true,"taskId":"..."}`；切换下拉框或连接成功时下发 `{"setTask":"..."}` 同步板端当前任务；点击“生成班次小结”下发 `{"summary":true}`。

### 4.2 与一期各域的对接映射

| 平台侧 | 通道 | 方向 | 数据 | 状态 |
|---|---|---|---|---|
| L2 Qt 上位机 PineCAM 页 | MQTT `PINECAM/UPLoad/<deviceId>` / `PINECAM/DownLoad/<deviceId>` | 上行 `check` / `summary`；下行 `captureNow` / `taskId` / `setTask` / `summary` | 结构化巡检事件、班次小结、任务控制 | **已联调**（`maixcam2-943c` + Qt 页） |
| L2 微桌面 / 云平台 | ThingsBoard telemetry / attributes / RPC | 预留 | 事件字段映射 | 规划，未实现 |
| L1 网关 / OTA 终端 | PMOD UART 或网络 MQTT | 只读辅助 | 现场 IO / 传感器状态 | 预留，未实现 |
| L3 主站 / 从站 | 不直连 EtherCAT 实时总线 | — | 运动状态仅经 L1/L2 桥接后只读展示 | 架构边界 |
| RK3588 备选节点 | 以太网 / CAN | 前后端互补 | CAM 做联网多模态前端，RK3588 做本地推理 | 备选规划未实现 |
| BMS | CAN / UART / RS485 预留 | 预留 | 电芯状态播报 | 二期规划未实现 |

### 4.3 算力 / 实时边界

- **L3 主站**：负责 EtherCAT 周期调度与总线控制；
- **本终端**：负责非实时多模态巡检、屏显与上报；
- **RK3588 备选节点**：本地端侧推理与视觉决策，属二期备选规划；
- 主站实时调度、终端非实时巡检与备选节点本地推理分层，不混写为同一已实现能力。

### 4.4 与 RK3588 备选节点的分工（互补，不可整体替代）

| 维度 | 松果 CAM 终端 | RK3588 备选节点（二期） |
|---|---|---|
| 定位 | 联网多模态前端 + 现场巡检终端 | 本地算力后端 |
| 模型与算力 | 走 OpenBMB API 联网调用，板上仅跑轻量预装视觉算法 | 八核 + NPU，模型量化后本地部署，可离线运行 |
| 传感器 / 外设 | 自带摄像头、双麦、喇叭、触屏、IMU、PMOD | 外接采集与板卡扩展，经以太网 / CAN 对接平台 |
| 承担任务 | 清单巡检、图像理解、OCR、规则判定、屏显与上报 | 视觉 / 状态推理、决策下发、预测性维护 |
| 实时性 | 非实时巡检，不进 EtherCAT 控制环 | 非实时推理，同样不替代主站实时调度 |
| 当前状态 | 台架巡检链路已落地并实测 | 备选规划待入，板上系统与部署素材待归集 |

## 5. 通信协议 / 接口（已落地 v1）

### 5.1 MQTT 主题

- 设备前缀 `PINECAM`，设备标识 `<deviceId>`（当前 `maixcam2-943c`）；
- 上行主题：`PINECAM/UPLoad/<deviceId>`；
- 下行主题：`PINECAM/DownLoad/<deviceId>`；
- 示例 broker `broker.emqx.io:1883`，现场按实际平台修改；Qt 端配置保存在 `config.ini` 的 `PineCAM/*` 键。

**上行事件 JSON（CAM → 平台）**

| 字段 | 含义 | 取值 / 说明 |
|---|---|---|
| `evt` | 事件类型 | `check` 巡检核对 / `summary` 班次小结（`qa` / `alarm` / `heartbeat` 预留） |
| `deviceId` | 设备标识 | 例如 `maixcam2-943c` |
| `checklist` | 清单版本 | 当前 `bench-v1` |
| `taskId` / `taskName` | 任务标识 / 中文名 | `panel` / `lamp` / `label` / `wire` / `joint` / `meter` |
| `obj` | 对象类别 | `joint` / `person` / `panel` / `meter` / `lamp` / `label` / `wire` |
| `level` | 告警级别 | `normal` / `review` / `alert`；由板端规则给出 |
| `verdict` | 核对结论 | 只能 `match` / `review` / `unknown`，不输出“合格 / 不合格” |
| `ocr` | OCR 提取文本 | 铭牌/丝印等识别原文，自动过滤空占位文本 |
| `fields` | 结构化观察结果 | `observed`、`abnormal_signs`、`lamps`、`ocr_text`、`reading`、`expected_keywords` 等 |
| `expected` | 任务基线描述 | 来自清单，便于界面展示与人工对照 |
| `note` | 要点说明 | 本地规则生成的中文说明/告警要点 |
| `source` | 触发来源 | `屏幕触摸` / `Qt 上位机` |
| `ts` | 时间戳 | 毫秒时间戳 |
| `summary` | 班次小结文本 | `evt=summary` 时携带 |
| `total` / `normal` / `review` / `alert` / `unknown` | 班次统计 | `evt=summary` 时携带，来自板端历史记录 |

`check` 示例：

```json
{
  "evt": "check", "deviceId": "maixcam2-943c", "checklist": "bench-v1",
  "taskId": "panel", "taskName": "电控面板检查", "obj": "panel",
  "level": "review", "verdict": "unknown", "ocr": "",
  "fields": {"observed": "画面中是一台亮着屏幕的笔记本电脑…", "abnormal_signs": []},
  "expected": "面板外观正常，无异常迹象，指示灯状态正常",
  "note": "未识别到目标对象：电控面板检查。…",
  "source": "Qt 上位机", "ts": 1797838748236
}
```

**下行命令 JSON（平台 / HMI → CAM）**

| 字段 | 含义 | 取值 / 说明 |
|---|---|---|
| `captureNow` | 触发一次拍照巡检 | 布尔；可同时带 `taskId` 指定任务 |
| `taskId` | 巡检任务 ID | `panel` / `lamp` / `label` / `wire` / `joint` / `meter` |
| `setTask` | 仅切换当前任务并刷新屏显任务条 | 任务 ID；不触发拍照 |
| `summary` | 触发班次巡检小结 | 布尔；统计板端历史并上行 `evt=summary` |
| `role` / `voice` / `checklist` / `speak` / `led` / `pose` | 角色、音色、播报与本地反馈扩展 | **预留，当前未实现** |

### 5.2 ThingsBoard（规划未实现）

- 遥测 `v1/devices/me/telemetry`、属性 `v1/devices/me/attributes`、RPC `v1/devices/me/rpc/request/+` / `response/<requestId>` 仍为规划映射，尚未接入调试。

### 5.3 CPM Harness 工具清单（规划未实现）

- `capture` / `ocr` / `vision` / `compare` / `summarize` / `report` 当前由板端 `pinecam_agent.py` 内置流程等价实现；
- `chat` / `interrupt` / `speak` / `led` / `servo` / `screen`（独立工具化）与 `busSend` 仍为后续规划，不声称已实现。

## 6. 巡检任务与本地规则（清单 `bench-v1`）

清单文件：[`firmware/pinecam_checklist.json`](firmware/pinecam_checklist.json)，共 6 个任务：

| taskId | 名称 | 对象 | 模型路径 | 本地判定规则 |
|---|---|---|---|---|
| `panel` | 电控面板检查 | `panel` | MiniCPM-V | 未见目标 → `unknown/review`；检出异常迹象按关键词分 `review/alert` 或 `review/review`；目标可见且无异常迹象 → `match/normal` |
| `lamp` | 指示灯状态巡检 | `lamp` | MiniCPM-V | 红灯 → `review/alert`；黄/琥珀灯 → `review/review`；绿灯 → `match/normal`；无明确灯态 → `unknown/review` |
| `label` | 铭牌丝印核对 | `label` | MiniCPM-OCR | 提取文字并过滤空占位；命中 `DriveNexus` 或 `DCP` → `match/normal`；未命中 → `review/review`；无文字 → `unknown/review` |
| `wire` | 线束接头巡检 | `wire` | MiniCPM-V | 同面板类；关键词覆盖松脱/破损/裸露/断裂等 |
| `joint` | 作业机构巡检 | `joint` | MiniCPM-V | 同面板类；关键词覆盖变形/松动/卡滞/异物/损伤等 |
| `meter` | 仪表读数记录 | `meter` | MiniCPM-V（OCR 兜底） | 未配置阈值时记录读数并 `review/review`；清单增加 `min`/`max` 后越界 `alert`、范围内 `match/normal` |

**设计原则**：

- 模型只返回观察到的内容；目标不可见（如镜头对着电脑屏幕）时诚实给出 `unknown/review` 与“未识别到目标对象”，不臆造读数或结论；
- 告警级别 `level` 与核对结论 `verdict` 由板端本地规则给出，不由模型直接判定；
- 巡检记录不删除失败事件，`/root/pinecam_events.jsonl` 逐条追加，便于回溯与小计核对。

## 7. 仓内源码与部署

### 7.1 文件清单

| 仓内路径 | 板端路径 / 用途 |
|---|---|
| [`firmware/pinecam_agent.py`](firmware/pinecam_agent.py) | `/root/pinecam_agent.py`：板端主应用（MQTT + 采集/模型调度 + 规则 + 历史/小结 + 屏显） |
| [`firmware/pinecam_vlm.py`](firmware/pinecam_vlm.py) | `/root/pinecam_vlm.py`：模型调用脚本（自定义 base64 提示词；`ocr` 参数切 MiniCPM-OCR） |
| [`firmware/pinecam_checklist.json`](firmware/pinecam_checklist.json) | `/root/pinecam_checklist.json`：巡检清单 `bench-v1` |
| [`firmware/pinecam-agent.service`](firmware/pinecam-agent.service) | `/etc/systemd/system/pinecam-agent.service`：systemd 自启单元 |
| Qt 侧 `projects/qt-modbus-can-mqtt-client/src/IOTClient/pinecam.h/.cpp` | Qt 上位机 PineCAM 页（任务选择/结果卡/统计/历史/日志） |

### 7.2 板端部署步骤

```bash
# 1. 停止桌面 launcher（与巡检面板争用显示 VO）并部署文件
systemctl stop launcher.service
systemctl disable launcher.service
# 将 firmware 下三个运行文件放到 /root/，service 放到 /etc/systemd/system/
python3 -m py_compile /root/pinecam_agent.py /root/pinecam_vlm.py
# 2. 启用并启动
systemctl daemon-reload
systemctl enable --now pinecam-agent.service
journalctl -u pinecam-agent -n 20 --no-pager
tail -f /root/pinecam_agent.log
```

- 服务启动后日志应出现 `[checklist] loaded bench-v1 tasks= 6`、`[ui] display ready 640 x 480`、`[mqtt] connected rc= Success`、`[mqtt] subscribed PINECAM/DownLoad/...`；
- 注意：`display.Display()` 不能与 `launcher.service` 同时占用显示，必须停用并禁用 launcher；systemd 单元需显式设置 `LD_LIBRARY_PATH=/usr/local/lib:/usr/lib:/opt/lib:/opt/usr/lib:/soc/lib`，否则导入 `maix` 会缺 `libonnxruntime.so.1`；
- 回桌面环境：`systemctl stop pinecam-agent && systemctl start launcher`。

### 7.3 Qt 上位机编译与使用

- 在笔记本 `C:\Users\11694\build-IOTClient` 执行 `build.bat` 生成 `release\IOTClient.exe`；
- 打开 `PineCAM | 巡检` 页：连接服务器 → 下拉框选择巡检任务 → 点击“拍照巡检”；结果卡显示级别、判定、基线、OCR/字段详情；下方“巡检记录”累计本机统计与历史，“通信日志”保留原始 MQTT 报文；点击“生成班次小结”下发 `summary` 并展示板端累计统计；
- “清空本机显示”只清 Qt 本地表格与统计，不删除板端 `/root/pinecam_events.jsonl`。

## 8. 实测记录与当前边界

- **板端运行**：`pinecam-agent.service` 为 `enabled` + `active`；重启板子后自动恢复显示与 MQTT 连接；日志无 `paint failed`；
- **已通过 MQTT 实机验证**：`panel`、`lamp`、`label`（MiniCPM-OCR）巡检事件，`summary` 班次小结；设备当前镜头对着笔记本屏幕时，`panel`/`lamp` 均返回 `unknown/review` 与“未识别到目标对象”，不把电脑屏幕误报成设备正常；
- **Qt 页实机联调**：下拉选择 `panel` 后点击“拍照巡检”收到真实板端事件并刷新结果卡、统计与历史；点击“生成班次小结”收到板端 `summary` 并显示板端累计；“清空本机显示”与任务切换同步已实测；
- **本地规则单测**：6 类任务的 `target_visible` 缺省、关键词异常、红/黄/绿灯、铭牌命中/未命中、读数阈值、`summary` 统计等用例均已用假模型输出通过；
- **尚未在真实台架上核准的部分**：清单 `bench-v1` 针对笔记本现场临时使用，真实电控面板 / 指示灯 / 铭牌 / 线束 / 机构 / 仪表的基线描述与 `meter` 阈值需在台架摆放后逐项复核；当前不声称识别准确率、响应时延或现场覆盖率指标；
- 屏幕界面初始化与状态刷新已正常运行，触摸任务条与“立即巡检”按钮的现场手势体验需在台架前由人工复核；
- 语音、PMOD 外设、ThingsBoard、人员检测等仍为后续规划。

## 9. 依赖与获取

| 类别 | 组件 | 获取方式 / 当前版本 |
|---|---|---|
| 模型 API | OpenBMB / ModelBest 平台 MiniCPM 系列 | platform.modelbest.cn；当前调用 `MiniCPM-V-4.7-1B`、`MiniCPM-OCR-1.0` |
| 板端框架 | MaixPy · MaixCDK · MaixVision · MaixHub | Sipeed 官方 Wiki；板端系统 Ubuntu 22.04 + Python 3.13.2 |
| MQTT | paho-mqtt 2.x、broker.emqx.io:1883 | 示例 broker 仅供台架联调，现场替换为平台 broker |
| Qt 侧 | Qt 5.15.2 MinGW + QtMqtt 5.15.2 | 笔记本 `C:\Users\11694\Qt` 与 `C:\Users\11694\build-IOTClient` |
| 硬件 | 松果 CAM（基于 MaixCAM2，AX630C） | OpenBMB 火种计划发放 / 采购 |

> 第三方框架、模型与协议栈本体不复制进仓；设备 API 凭证由板端绑定/环境变量提供，不写入仓库。

## 10. 后续演进

1. **台架清单校准**：将 `bench-v1` 的 6 个任务基线替换为真实台架对象描述；为 `meter` 配置量程 `min`/`max`；补充每类对象的预期关键词；
2. **本地反馈扩展**：PMOD LED 分级灯效、舵机姿态、扬声器 TTS 播报与角色/音色配置；
3. **交互升级**：接入 MiniCPM-o 实时问答与 `qa` 事件、CPM Harness 工具封装；
4. **平台通道**：接入 ThingsBoard telemetry/attributes/RPC；与 L1 网关只读状态桥接；
5. **联调与素材**：录制台架实拍视频、屏显与 Qt 联调演示，补充响应时延与识别覆盖统计。

## 11. 边界与口径

- 本工程已落地的是**台架巡检 MVP**：清单巡检 + 结构化识别 + 本地规则 + 屏显 + MQTT + Qt 上位机闭环；不声称已实现本地端侧大模型部署、语音全双工对话或识别准确率指标；
- 模型不替代人工判定：`verdict` 只输出 `match / review / unknown`，最终检修/合格判定由现场人员负责；模型不臆造读数；
- 告警分级、关键词匹配、阈值比较与班次统计由板端本地规则完成；
- 本地端侧推理与离线部署属 RK3588 备选节点方向，与本终端前后端互补；
- 规划中的语音、PMOD 外设与 ThingsBoard 参数，以后续上机实测为准；
- 二期联调链路见 [`../../docs/系统集成与联调路线图.md`](../../docs/系统集成与联调路线图.md) 阶段 5。