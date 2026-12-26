# 松果 CAM 多模态巡检与运维终端（OpenBMB 套件 · 现场版）

> 所属能力域：**⑤ 边缘智能域**（非实时多模态巡检与运维终端，不接入 L3 EtherCAT 实时控制环）

> **当前状态（仓内固件 2.3.0）**：板端巡检/运维代理、640×480 触摸屏界面、MQTT 双向链路与 Qt PineCAM 运维工作台已在固件 2.0.0 基线上完成实机联调（设备 `maixcam2-943c`）。2.0.1~2.0.3 补齐模型 JSON 容错、画质词过滤、整机误检拦截、低置信度复核、`lamps` 优先与 OCR 占位符回退 VLM；2.1.0 新增固定板卡身份识别规则 `board_profile` 与默认清单首项任务，采集改为 1280×960 并先跳过 10 帧稳定曝光；2.2.0 新增 640×480 实时取景预览（启动默认进入，拍照前自动释放预览相机）；2.3.0 精简板端与 Qt 界面：板端主页只保留任务选择条、精简结果卡与「实时预览 / 全检 / 开始巡检」三个主按钮，配置与辅助操作收进 Qt「设置」页。本地 39 项单测（12 项板卡档案 + 27 项规则）全部通过；2026-12-26 已部署 2.3.0（2.2.0 已备份到 `/root/pinecam_backup_2.2.0_20261226/`）并实机验证：启动进入 640×480 实时取景预览，抓取新主界面/结果卡/预览帧布局清晰，经 MQTT 触发巡检可自动关闭预览、拍照并回传结果；已清空旧巡检历史（备份在板端 `/root/pinecam_events_backup_20261226.jsonl` 与 Qt `pinecam_local_history_backup_20261226.jsonl`）。默认清单 `desk-v2` 现有 7 个任务：板卡身份识别、开发板/设备外观、设备标识 OCR、指示灯、接口线束、上位机界面、屏幕/仪表读数；支持单项巡检、全检、定时巡检、拍照问答、语音播报、异常处置闭环、清单下发、心跳/离线补发、历史同步与 HTML 报告导出。

> **目标收束（2026-12-26）**：DriveNexus 里的松果 CAM 不再走“通用 VLM 自动识别多块板、自动理解原理图/元器件”的叙事——镜头一次只能稳定拍一块板，VLM 也不懂原理图。新目标是**单板视觉核验终端（Golden Board Profile）**：把已有 5 块开发板的参考图、型号丝印、可见检查点和原理图出处预装成固定档案；实际核验时一次拍一块板，先确认板卡身份，再按参考档案里的固定 ROI 做 OCR/灯态/目标存在性检查；VLM 只负责拍照问答和异常描述，不参与正常/异常判定。参考档案见 [`boards/`](boards/)，当前已入仓并部署到板端 `/root/pinecam_boards/`；2.1.0 固件已接入 `board_profile` 身份识别任务并完成真实 STM32F103 实拍验证，2.2.0 新增板端实时画面预览方便拍照前对准板卡。实拍图到参考图的对齐与 ROI 逐点核验尚未实现。

## 1. 项目简介

### 定位

面向电控平台桌面与现场的**多模态巡检与运维终端**，作为 DriveNexus DCP 平台在 **⑤ 边缘智能域** 的现场感知与人机交互入口：基于松果 CAM（硬件基于 Sipeed MaixCAM2，主控爱芯元智 AX630C），集成摄像头、640×480 电容触摸屏与扬声器，经 OpenBMB 模型 API 完成图像理解、OCR 与语音合成；板端按巡检清单完成本地规则分级、告警处置状态机、离线缓存与定时调度，并经 MQTT 与 Qt 运维工作台协同。

终端独立承担非实时巡检与运维任务，**不进入 L3 EtherCAT 实时控制周期**，不直接下发运动控制指令；后续与平台对接复用现有 MQTT 通信族。

### 当前已实现能力（板端 + Qt 工作台）

| 能力 | 落地形态 | 状态 |
|---|---|---|
| 动态巡检清单 | 板端 `/root/pinecam_checklist.json`（默认 `desk-v2`，7 个任务）；Qt「计划配置」可编辑任务并经 `setChecklist` 下发，板端持久化并回传 `checklist` | 已落地 |
| 结构化视觉识别 | MiniCPM-V 按任务提示词输出 JSON（目标可见性、观察描述、异常迹象、指示灯、读数等）；解析器可修复缺引号、裸键、尾逗号等常见格式偏差 | 已落地 |
| OCR 核对 | MiniCPM-OCR 提取文字，匹配任务 `expected_keywords`；`hmi` 任务核对 Qt 界面关键文字 | 已落地 |
| 本地规则判定与分级 | `verdict ∈ match/review/unknown`、`level ∈ normal/review/alert` 由板端规则给出；`target_visible=false`、低置信度、疑似整机（笔记本等）非目标对象、指示灯未点亮、仪表占位读数均转 `unknown/review` | 已落地并补单测 |
| 单项巡检与全检 | 单项 `captureNow(+taskId)`；全检 `inspectAll` 顺序执行全部任务并上报汇总 `patrol` | 已实测 |
| 640×480 触摸屏 | 启动默认进入实时取景预览（顶部「实时预览」+ 在线状态，底部「任务页」「切换任务」「拍照巡检」）；任务页为单列布局：顶部品牌/在线/「主页」，任务选择条，结果卡只显示等级、摘要与时间/来源，底部「实时预览」「全检」「开始巡检」三个主按钮；辅助配置与待处置计数收进 Qt 工作台 | 已实机运行 |
| 定时巡检 | `setSchedule` 配置 15~3600 秒周期与启停，持久化到 `/root/pinecam_schedule.json`，到点自动全检 | 已实测 |
| 拍照问答 | `ask` 拍照后调用 MiniCPM-V 回答现场问题，上行 `qa` 事件并在 Qt 问答记录中保存 | 已实测 |
| 语音播报（TTS） | VoxCPM 合成 WAV 经板载扬声器播放巡检结果/处置确认；`setVoice` 开关持久化到 `/root/pinecam_config.json` | 已实测 |
| 异常处置闭环 | 待复核/告警进入 Qt「待处置」页；填写处置说明后经 `ack` 上行，板端写入 `/root/pinecam_acks.json` 并按事件键消减待处置数 | 已实测 |
| 心跳 / 状态 / 离线补发 | `heartbeat` 每 10 秒上报；断网事件写入 `/root/pinecam_outbox.jsonl`，恢复后补发；`state` 同步设备与清单状态 | 已落地 |
| 历史同步与持久化 | 板端 `/root/pinecam_events.jsonl` 追加历史；`syncHistory` 向 Qt 回放最近记录；Qt 本地 JSONL 持久化 | 已实测 |
| MQTT 双向链路 | `PINECAM/UPLoad/<deviceId>` / `PINECAM/DownLoad/<deviceId>`，统一状态、巡检、问答、处置、配置与历史事件族 | 已实机联调 |
| Qt PineCAM 运维工作台 | 顶部设备状态胶囊（已连接/未连接 + 设备/固件/在线/待处置数），四个页签：巡检主页（任务下拉 + 开始巡检 + 全检全部 + 精简结果卡）、待处置、巡检记录、设置（连接、定时与播报、数据与报告、拍照问答、巡检计划、运行日志）；保留 HTML 报告导出 | 2.3.0 已重编译并实机联调 |
| 开机入口 | `launcher.service` 开机进入 MaixCAM 多应用主页；主页注册「PineCAM 巡检」图标，点击图标启动 `/root/pinecam_agent.py`，巡检界面「返回主页」退出后自动回到 Launcher | 已实机验证点击启动、MQTT 上线与返回主页 |

### 尚未实现（后续规划）

- CPM Harness 独立工具封装（`chat` / `interrupt` / `led` / `servo` 等）与 PMOD LED/舵机/传感器本地反馈；
- ThingsBoard telemetry / attributes / RPC 通道；
- MiniCPM-o 实时语音对话、角色与音色切换；
- 仪表阈值默认配置（当前 `meter` 支持清单 `min` / `max` 阈值判定，默认无阈值时记录读数并转人工复核）。

### 个人贡献边界

- **本人实现**：板端采集与模型 API 调用、清单驱动提示词、结构化解析与本地规则层、全检/定时调度/处置状态机/离线 outbox/语音播报、触摸屏界面、MQTT 上下行、systemd 服务及 Qt PineCAM 运维工作台；
- **沿用平台既有**：一期 L1 采集终端 / 网关、L2 上位机 / 微桌面、L3 主从站的既有链路与协议约定；
- **第三方 / 采购成品**：OpenBMB 模型 API、MaixPy / MaixCDK 框架、松果 CAM 硬件本体按官方渠道获取，不复制进仓。

## 2. 硬件 / 平台

| 项 | 板载能力 | 用途 |
|---|---|---|
| 主控 | 爱芯元智 AX630C：2× Cortex-A53 @1.2 GHz + 1× RISC-V E907；NPU 3.2 TOPS @INT8 / 12.8 TOPS @INT4 | 板端预处理；NPU 跑预装 YOLO / Pose 等传统算法 |
| 摄像头 | 最高 8MP @30fps | 实物、丝印、铭牌、面板画面采集（当前拍照 1280×960 JPEG 到 `/root/shot.jpg`，先丢弃 10 帧等待曝光稳定） |
| 显示与触摸 | 2.4 英寸 IPS 电容触摸屏，640×480 | 实时取景预览、单任务选择、精简结果卡（等级/摘要）与三个主操作按钮 |
| 音频 | 双麦克风 + 板载功放 + 1W 扬声器 | TTS 播报（经 `aplay` 播放 `/root/pinecam_tts.wav`） |
| 无线 / 连接 | Wi-Fi 6 + 蓝牙 5.4；USB 2.0 Type-C（Device / Host） | 模型 API 联网调用；MQTT 上报；USB 调试 |
| 扩展 | PMOD 20 IO：I2C / SPI / UART / ADC / PWM | LED、舵机、传感器与预留总线对接（当前未接入应用） |
| 传感器 | 六轴 IMU、RTC | 姿态识别、时间戳（当前未接入应用） |
| 安装 | 1/4 英寸标准螺纹孔 | 固定于支架、三脚架或桌面支架 |
| 系统 | Ubuntu 22.04 LTS（aarch64），Python 3.13.2，paho-mqtt 2.x | 板端应用运行环境 |

> **模型与算力口径**：MiniCPM 系列模型与 VoxCPM 语音合成都以 API 形式开放，板子联网绑定后调用，**不在板上本地部署大模型**；板上 NPU 仅承担预装传统视觉算法。本地大模型端侧部署归 RK3588 备选算力节点方向。

## 3. 当前实现技术栈

- **板端应用**：Python 3 + MaixPy（`maix.camera` / `maix.display` / `maix.image` / `maix.touchscreen`）+ paho-mqtt 2.x；
- **模型分工**：MiniCPM-V-4.7-1B 做任务化图像理解与拍照问答，MiniCPM-OCR-1.0 做文字提取，VoxCPM 做 TTS；
- **规则层**：板端 `parse_model_json()` 与 `judge()` 解析模型 JSON/OCR 文本，统一产出 `verdict`、`level`、`note`、`fields`；解析器容错修复缺引号/裸键/尾逗号，规则层按任务配置的 `target_terms` / `not_target_terms` 拦截“把笔记本当板卡”的误判，关键词告警与阈值比较在本地完成，模型不直接定级；
- **并发模型**：MQTT 网络线程只入队；主线程处理下行、定时调度、触摸与绘制；采集/模型调用/发布放入后台线程，`busy` 互斥避免重复触发；
- **屏显**：640×480 界面，启动默认进入 640×480 实时取景预览，顶部只显示「实时预览」+ 在线状态，底部「任务页」「切换任务」「拍照巡检」；任务页为单列布局：顶部品牌 + 在线状态 + 右上角「主页」，任务选择条 + 左右箭头，结果卡只显示等级、摘要与时间/来源，底部「实时预览」「全检」「开始巡检」三个主按钮；预览与正式拍照共用摄像头但互斥，进入巡检（含 MQTT 触发）时先关闭预览相机，拍照仍以 1280×960 + 10 帧预热采集；点击「主页」后应用清理预览相机、MQTT/触摸/显示资源并退出，由 Launcher 恢复桌面；
- **持久化**：`/root/pinecam_events.jsonl`（历史）、`/root/pinecam_acks.json`（处置）、`/root/pinecam_schedule.json`（定时）、`/root/pinecam_config.json`（语音）、`/root/pinecam_outbox.jsonl`（离线补发）、`/root/pinecam_checklist.json`（清单）；
- **启动方式**：`launcher.service` 开机自启，先进入多应用主页；Launcher 应用 `/maixapp/apps/pinecam_agent/`（`app.yaml` + `main.py` + `icon.png`）注册为「PineCAM 巡检」，点击后由 `main.py` 启动 `/root/pinecam_agent.py`。`pinecam-agent.service` 保留为手动调试 fallback，已 `disabled` 且与 `launcher.service` 冲突，不再开机抢占屏幕；
- **TLS 说明**：精简系统 CA 证书位于 `/etc/ssl/certs/ca-certificates.crt`，应用启动时设置 `SSL_CERT_FILE` 指向该文件，保证 VoxCPM TTS 调用通过证书校验。

## 4. 系统架构与对接

### 4.1 当前数据闭环

```
触摸「单项巡检/全检」 / Qt 下发 / 定时调度
              │
              ▼
     拍照 /root/shot.jpg（1280×960 JPEG，先跳过 10 帧稳定曝光）
              │
              ├─ visual / lamp / meter → MiniCPM-V（任务结构化提示词）
              ├─ label / hmi          → MiniCPM-OCR（文字提取）
              └─ ask                  → MiniCPM-V（现场问答）
              │
              ▼
   本地规则 judge() → verdict / level / note / fields
              │
   ┌──────────┼────────────────────┬───────────────────┐
   ▼          ▼                    ▼                   ▼
640×480 屏   /root/pinecam_events.jsonl   TTS 语音播报   MQTT 上行
（状态/基线）  (历史+处置记录)             (VoxCPM)       │
   ▲                                                     ▼
   │                                           Qt PineCAM 运维工作台
触摸/定时/Qt 控制                          （结果卡/历史/异常处置/计划配置/问答/日志）
```

- **职责分离**：模型只做观察、文字提取与语音合成；分级规则、关键词核对、待处置状态机与上报全部在板端应用层完成；
- **非实时**：视觉任务与 L3 周期控制异步，互不占用；
- **Qt 侧**：连接成功后自动下发 `getState` / `syncHistory` / `setTask`；点击「单项巡检」下发 `{"captureNow":true,"taskId":"..."}`；点击「全检全部」下发 `{"inspectAll":true}`；班次小结下发 `{"summary":true}`；计划配置页下发 `setChecklist`；异常处置页下发 `ack`。

### 4.2 与一期各域的对接映射

| 平台侧 | 通道 | 方向 | 数据 | 状态 |
|---|---|---|---|---|
| L2 Qt 上位机 PineCAM 页 | MQTT `PINECAM/UPLoad/<deviceId>` / `PINECAM/DownLoad/<deviceId>` | 上行 `check`/`patrol`/`qa`/`summary`/`state`/`heartbeat`/`checklist`/`schedule`/`config`/`ack`/`history`；下行 `captureNow`/`inspectAll`/`ask`/`summary`/`setTask`/`setChecklist`/`setSchedule`/`setVoice`/`ack`/`getState`/`syncHistory` | 结构化巡检与运维事件、控制命令 | **已联调**（`maixcam2-943c` + Qt 页） |
| L2 微桌面 / 云平台 | ThingsBoard telemetry / attributes / RPC | 预留 | 事件字段映射 | 规划，未实现 |
| L1 网关 / OTA 终端 | PMOD UART 或网络 MQTT | 只读辅助 | 现场 IO / 传感器状态 | 预留，未实现 |
| L3 主站 / 从站 | 不直连 EtherCAT 实时总线 | — | 运动状态仅经 L1/L2 桥接后只读展示 | 架构边界 |
| RK3588 备选节点 | 以太网 / CAN | 前后端互补 | CAM 做联网多模态前端，RK3588 做本地推理 | 备选规划未实现 |

### 4.3 算力 / 实时边界

- **L3 主站**：负责 EtherCAT 周期调度与总线控制；
- **本终端**：负责非实时多模态巡检、运维交互、屏显播报与上报；
- **RK3588 备选节点**：本地端侧推理与视觉决策，属二期备选规划；
- 主站实时调度、终端非实时巡检与备选节点本地推理分层，不混写为同一已实现能力。

### 4.4 与 RK3588 备选节点的分工（互补，不可整体替代）

| 维度 | 松果 CAM 终端 | RK3588 备选节点（二期） |
|---|---|---|
| 定位 | 联网多模态前端 + 现场巡检与运维终端 | 本地算力后端 |
| 模型与算力 | 走 OpenBMB API 联网调用，板上仅跑轻量预装视觉算法 | 八核 + NPU，模型量化后本地部署，可离线运行 |
| 传感器 / 外设 | 自带摄像头、双麦、喇叭、触屏、IMU、PMOD | 外接采集与板卡扩展，经以太网 / CAN 对接平台 |
| 承担任务 | 清单巡检、图像理解、OCR、规则判定、问答、播报、处置闭环与上报 | 视觉 / 状态推理、决策下发、预测性维护 |
| 实时性 | 非实时巡检，不进 EtherCAT 控制环 | 非实时推理，同样不替代主站实时调度 |
| 当前状态 | 现场巡检与运维链路已落地并实测 | 备选规划待入，板上系统与部署素材待归集 |

## 5. 通信协议 / 接口（固件 2.3.0）

### 5.1 MQTT 主题

- 设备前缀 `PINECAM`，设备标识 `<deviceId>`（当前 `maixcam2-943c`）；
- 上行主题：`PINECAM/UPLoad/<deviceId>`；
- 下行主题：`PINECAM/DownLoad/<deviceId>`；
- 示例 broker `broker.emqx.io:1883`，现场按实际平台修改；Qt 端配置保存在 `config.ini` 的 `PineCAM/*` 键。

**上行事件 JSON（CAM → 平台）**

| `evt` | 触发时机 | 关键字段 |
|---|---|---|
| `check` | 单项巡检/全检中每个任务 | `taskId/taskName/obj/level/verdict/ocr/fields/expected/note/model_kind/sessionId/duration_ms/source/ts` |
| `patrol` | 全检全部任务结束 | `sessionId/total/normal/review/alert/unknown/duration_ms/note/source/ts` |
| `qa` | 拍照问答完成 | `question/answer/source/duration_ms/ts` |
| `summary` | 班次小结 | `total/normal/review/alert/unknown/pendingAck/note/summary/source/ts` |
| `state` | 连接成功/状态查询/清单切换后 | `checklist/name/tasks/schedule/voiceEnabled/pendingAck/lastEvent/ts` |
| `heartbeat` | 每 10 秒 | `uptimeSec/busy/checklist/taskCount/schedule/voiceEnabled/pendingAck/ts` |
| `checklist` | `setChecklist` 落盘后确认 | `checklist/name/taskCount/tasks/ts` |
| `schedule` | `setSchedule` 生效后确认 | `enabled/intervalSec/ts` |
| `config` | `setVoice` 生效后确认 | `voiceEnabled/ts` |
| `ack` | 异常处置同步后 | `taskId/eventTs/disposition/operator/pendingAck/ts` |
| `history` | 响应 `syncHistory` | `count/events[]/ts` |

`check` 示例：

```json
{
  "evt": "check", "deviceId": "maixcam2-943c", "firmware": "2.3.0", "checklist": "desk-v2",
  "taskId": "board", "taskName": "开发板/设备外观巡检", "obj": "device",
  "level": "normal", "verdict": "match", "ocr": "",
  "fields": {"observed": "画面中是一块开发板，接口连接正常…", "abnormal_signs": []},
  "expected": "设备外观正常，无明显烧焦、破损或松脱",
  "note": "设备外观正常，未见明显异常。", "model_kind": "vlm",
  "sessionId": "S1797840000", "duration_ms": 2450, "source": "Qt 上位机", "ts": 1797840000123
}
```

**下行命令 JSON（平台 / HMI → CAM）**

| 字段 | 含义 | 取值 / 说明 |
|---|---|---|
| `captureNow` | 触发一次单项拍照巡检 | 布尔；可同时带 `taskId` 指定任务 |
| `inspectAll` | 顺序执行清单中全部任务 | 布尔；结束后上行 `patrol` |
| `ask` | 拍照问答 | 字符串问题；回复 `qa` |
| `summary` | 触发班次巡检小结 | 布尔；统计板端历史并上行 `summary` |
| `setTask` / `taskId` | 仅切换当前任务并刷新屏显 | 任务 ID；不触发拍照 |
| `setChecklist` | 下发自定义巡检清单 | 对象含 `checklist/name/tasks[]`；板端校验后持久化并回传 `checklist` |
| `setSchedule` | 配置定时全检 | `{"enabled":true,"intervalSec":60}`，周期 15~3600 秒 |
| `setVoice` | 开关语音播报 | `{"enabled":true}` 或布尔 |
| `ack` / `ackAlert` | 确认异常处置 | `{"ack":true,"eventTs":<检查事件ts>,"taskId":"board","disposition":"...","operator":"Qt 上位机"}` |
| `getState` | 请求回传设备状态 | 布尔 |
| `syncHistory` | 请求回放最近历史 | `{"syncHistory":true,"limit":80}`，上限 200 |

### 5.2 ThingsBoard（规划未实现）

- 遥测 `v1/devices/me/telemetry`、属性 `v1/devices/me/attributes`、RPC `v1/devices/me/rpc/request/+` / `response/<requestId>` 仍为规划映射，尚未接入调试。

### 5.3 CPM Harness 工具清单（规划未实现）

- `capture` / `ocr` / `vision` / `compare` / `summarize` / `report` 当前由板端 `pinecam_agent.py` 内置流程等价实现；
- `chat` / `interrupt` / `speak` / `led` / `servo` / `screen`（独立工具化）与 `busSend` 仍为后续规划，不声称已实现。

## 6. 巡检任务与本地规则（清单 `desk-v2`）

### 6.1 固定板卡参考档案（单板视觉核验）

档案目录：[`boards/`](boards/)，内容来自云电脑课程资料里的 5 块开发板原理图与高清参考图：

| 板卡 ID | 参考图来源 | 原理图 | 身份关键词 | 检查点数 |
|---|---|---|---|---:|
| `stm32f103_v92` | 硬件 PDF 第 2 页板卡照片 | `STM32F103C8T6-V9.2.pdf` | `STM32F103` / `V9.2` | 10 |
| `stm32f407_v22` | SMT 顶面渲染图 `SMT2507074610_T.png` | `SCH_STM32F407-V22_2025-09-25.pdf` | `STM32F407ZG` / `V2` | 11 |
| `imx6ull_v2` | 硬件 PDF 第 3 页板卡照片（丝印 `IMX6ULL V2`） | `SCH_IMX6ULV21_2026-01-16.pdf` | `IMX6ULL` / `V2` | 10 |
| `hpm5e3y_v11` | 3D 渲染图 `3D_HPM5E3Y-260928_...png` | `SCH_HPM5E3Y-V11_2026-10-28.pdf` | `ECAT-IN` + `BOOT` 至少 2 项 | 10 |
| `rk3506_v1` | SMT 顶面渲染图 `SMT2605195136_T.png` | `SCH_RK3506V12_2026-06-29.pdf` / EDA `RK3506V13.epru` | `RK3506` / `V1` | 10 |

- 共 5 张参考图、51 个归一化 ROI 检查点（`kind=ocr/led/presence`），并附 5 张带 ROI 框的人工核对图 `overlays/`；
- [`firmware/board_profiles.py`](firmware/board_profiles.py) 负责加载/校验 `boards.json`，并按 OCR 文本做确定性板卡身份匹配：多个候选同分或证据不足时返回 `None`，交人工在屏幕选择，**不让 VLM 猜板卡**；
- 能力边界写死在档案里：摄像头只看型号丝印、主控/连接器/按键/跳线/继电器是否可见、LED 灯态、屏幕文字；电压电流、通信、时钟、FOC、烧录和运行状态全部属于 `electronic_only`，只能电子测试；0402/0603 小封装、焊点虚焊、芯片引脚级 AOI 不在当前能力范围；
- 当前状态：档案已入仓并部署到 PineCAM `/root/pinecam_boards/`；`tests/test_board_profiles.py` 12 项与 `tests/test_pinecam_rules.py` 27 项共 39 项单测全部通过；2.1.0 已把 `board_profile` 接入 `pinecam_agent.py` 和默认清单，实测 1280×960 + `skip_frames(10)` 采集清晰，真实 STM32F103 V9.2 板通过 MQTT 触发返回 `match/normal`、`boardId=stm32f103_v92`（命中 `STM32F103`、`V9.2`）；2.2.0 新增实时取景预览与任务页「实时预览」入口；**尚未**实现实拍图到参考图的对齐和 ROI 逐点实拍核验，当前只做身份确认，不把身份命中当作整板健康结论。

### 6.2 默认清单 `desk-v2`

清单文件：[`firmware/pinecam_checklist.json`](firmware/pinecam_checklist.json)，共 7 个任务：

| taskId | 名称 | 对象 | 模型路径 | 本地判定规则 |
|---|---|---|---|---|
| `board_profile` | 板卡身份识别（固定参考档案） | `board` | MiniCPM-OCR + VLM 文字兜底 | 用 `boards.json` 的 5 块板身份关键词匹配 OCR 文字；唯一最高分 → `match/normal` 并写入 `boardId`；同分/无命中 → `review/review`；无文字 → `unknown/review` |
| `board` | 开发板/设备外观巡检 | `device` | MiniCPM-V | 未见目标 → `unknown/review`；检出异常迹象按关键词分 `review/alert` 或 `review/review`；目标可见且无异常迹象 → `match/normal` |
| `label` | 设备标识 OCR 核对 | `label` | MiniCPM-OCR | 提取文字并过滤空占位；命中任一关键词（DriveNexus / DCP / HPM5E3Y / MaixCAM / Sipeed）→ `match/normal`；未命中 → `review/review`；无文字 → `unknown/review` |
| `lamp` | 状态指示灯巡检 | `lamp` | MiniCPM-V | 红灯 → `review/alert`；黄/琥珀灯 → `review/review`；绿灯 → `match/normal`；无明确灯态 → `unknown/review` |
| `port` | 接口与线束巡检 | `port` | MiniCPM-V | 同外观类；关键词覆盖松脱/脱落/破损/裸露/断裂等 |
| `hmi` | 上位机界面核对 | `hmi` | MiniCPM-OCR | 提取界面文字，核对是否包含 PineCAM / 巡检 等关键词 |
| `meter` | 屏幕/仪表读数记录 | `meter` | MiniCPM-V（OCR 兜底） | 未配置阈值时记录读数并 `review/review`；清单配置 `min`/`max` 后越界 `alert`、范围内 `match/normal` |

**设计原则**：

- 模型只返回观察到的内容；目标不可见（如镜头对着无关物体）时诚实给出 `unknown/review` 与“未识别到目标对象”，不臆造读数或结论；
- 告警级别 `level` 与核对结论 `verdict` 由板端本地规则给出，不由模型直接判定；
- 告警事件不自动消失，必须在 Qt「待处置」填写处置说明并同步到板端，写入 `/root/pinecam_acks.json` 后才从待处置计数中消减。

## 7. 仓内源码与部署

### 7.1 文件清单

| 仓内路径 | 板端路径 / 用途 |
|---|---|
| [`firmware/pinecam_agent.py`](firmware/pinecam_agent.py) | `/root/pinecam_agent.py`：板端主应用（MQTT + 采集/模型调度 + 规则 + 全检/定时/处置/语音 + 历史/outbox + 触摸屏） |
| [`firmware/pinecam_vlm.py`](firmware/pinecam_vlm.py) | `/root/pinecam_vlm.py`：模型调用脚本（自定义 base64 提示词；`ocr` 参数切 MiniCPM-OCR） |
| [`firmware/pinecam_checklist.json`](firmware/pinecam_checklist.json) | `/root/pinecam_checklist.json`：默认巡检清单 `desk-v2` |
| [`firmware/board_profiles.py`](firmware/board_profiles.py) | 板卡档案加载/校验与 OCR 身份匹配（板端与本地测试共用） |
| [`boards/`](boards/) | `/root/pinecam_boards/`：5 块开发板固定参考档案（`boards.json`、`images/`、`overlays/`、`README.md`） |
| [`firmware/pinecam-agent.service`](firmware/pinecam-agent.service) | `/etc/systemd/system/pinecam-agent.service`：手动调试用 fallback 单元（禁用自启，与 launcher 冲突） |
| [`firmware/launcher_app/`](firmware/launcher_app/) | `/maixapp/apps/pinecam_agent/`：Launcher 应用（`app.yaml`、`main.py`、`icon.png`），主页入口「PineCAM 巡检」 |
| [`tests/test_pinecam_rules.py`](tests/test_pinecam_rules.py) | 本地规则层单测（stub `maix`/`paho`，含 `board_profile`，共 26 项，不依赖板端硬件） |
| [`tests/test_board_profiles.py`](tests/test_board_profiles.py) | 板卡档案校验与身份匹配单测（12 项） |
| Qt 侧 `projects/qt-modbus-can-mqtt-client/src/IOTClient/pinecam.h/.cpp` | Qt 上位机 PineCAM 运维工作台（巡检 / 待处置 / 巡检记录 / 设置四页签，状态胶囊、精简结果卡、计划配置、报告导出） |

### 7.2 板端部署步骤

```bash
# 0. 本地先跑规则单测（在仓库根目录或项目目录）
python projects/pinecam-multimodal-agent/tests/test_pinecam_rules.py
python projects/pinecam-multimodal-agent/tests/test_board_profiles.py

# 1. 部署巡检应用本体与板卡档案（板端 /root）
cp firmware/pinecam_agent.py firmware/pinecam_vlm.py firmware/pinecam_checklist.json firmware/board_profiles.py /root/
mkdir -p /root/pinecam_boards
cp -r boards/boards.json boards/images /root/pinecam_boards/
python3 -m py_compile /root/pinecam_agent.py /root/pinecam_vlm.py /root/board_profiles.py

# 2. 部署 Launcher 应用并注册到 app.info
mkdir -p /maixapp/apps/pinecam_agent
cp firmware/launcher_app/app.yaml firmware/launcher_app/main.py firmware/launcher_app/icon.png /maixapp/apps/pinecam_agent/
chmod +x /maixapp/apps/pinecam_agent/main.py
# 在 /maixapp/apps/gen_app_info.py 的 high_priority_apps 中，把 "pinecam_agent" 放到 "settings" 之后
cd /maixapp/apps && /usr/local/bin/python3 gen_app_info.py /maixapp/apps
grep -A6 '^\[pinecam_agent\]' /maixapp/apps/app.info

# 3. 开机先进入 Launcher 主页；禁用巡检服务自启（保留为手动 fallback）
rm -f /maixapp/auto_start.txt
systemctl disable --now pinecam-agent.service
systemctl enable --now launcher.service
systemctl is-enabled launcher.service pinecam-agent.service   # enabled / disabled
systemctl is-active launcher.service pinecam-agent.service    # active / inactive
```

- 开机先进入 MaixCAM Launcher 多应用主页；主页可见「PineCAM 巡检」图标，点击图标由 Launcher 启动 `/root/pinecam_agent.py`；
- 点击图标后日志应出现 `[checklist] loaded desk-v2 tasks= 7`、`[ui] display ready 640 x 480`、`[ui] preview camera opened 640x480`、`[mqtt] connected rc= Success`、`[mqtt] subscribed PINECAM/DownLoad/...`；屏幕默认显示摄像头实时画面，点底部「返回任务」进入任务页，点「实时预览」可重新回到取景；点击任务页底部「返回主页」应出现 `[ui] return to launcher` 并自动恢复 Launcher；
- `launcher.service` 与 `pinecam-agent.service` 互斥（`Conflicts=launcher.service`），不要同时运行；需要不经 Launcher 手动调试巡检界面时，先 `systemctl stop launcher.service` 再 `systemctl start pinecam-agent.service`（`Restart=always`，日志 `/root/pinecam_agent.log`），调试完切回 `systemctl stop pinecam-agent && systemctl start launcher`；
- systemd 单元需显式设置 `LD_LIBRARY_PATH=/usr/local/lib:/usr/lib:/opt/lib:/opt/usr/lib:/soc/lib`（`pinecam-agent.service` 已带），否则导入 `maix` 会缺 `libonnxruntime.so.1`；
- TTS 依赖 `SSL_CERT_FILE=/etc/ssl/certs/ca-certificates.crt`（代理启动时已设置），并需板端已绑定 ModelBest 凭证。

### 7.3 Qt 上位机编译与使用

- 在笔记本 `C:\Users\11694\build-IOTClient` 执行 `build.bat` 生成 `release\IOTClient.exe`；
- 打开 `PineCAM | 巡检` 页：
  - 右上角点「连接设备」，状态胶囊显示已连接/重连中/未连接，设备栏只显示设备、固件、在线状态与待处置数；
  - 「巡检」页：任务下拉选择任务 → 「开始巡检」；「全检全部」执行 7 项全检；结果卡只显示等级大字、简短摘要与任务/时间/来源；
  - 「待处置」页：查看待复核/告警记录，选中一条填写处置说明后「确认处置」；
  - 「巡检记录」页：顶部一行累计统计 + 历史表；
  - 「设置」页：连接设置（MQTT 服务器/端口/上下行主题）、定时与播报（周期、开启定时巡检、语音播报）、数据与报告（班次小结 / 导出报告 / 清空界面）、拍照问答、巡检计划（编辑后下发清单到 CAM）、运行日志（原始 MQTT 报文）；
- Qt 会自动重连 MQTT，并在启动时加载本地 `pinecam_local_history.jsonl` / `pinecam_acks.json`；「清空界面」只清 Qt 本地显示与缓存，不删除板端 `/root/pinecam_events.jsonl`。

## 8. 实测记录与当前边界

- **2.0.0 基线实机记录**：`launcher.service` 为 `enabled` + `active`，`pinecam-agent.service` 为 `disabled` + `inactive`；板端主屏已注册「PineCAM 巡检」图标，实测点击图标可启动巡检界面并建立 MQTT 连接，点击「返回主页」退出后 Launcher 自动恢复；
- **2.0.1 规则层修订（2026-12-26）**：`python tests/test_pinecam_rules.py` 16 项全部通过；覆盖真实 `meter` 畸形 JSON 修复与 `scan_once` 集成、笔记本整机/端口误检拦截、低置信度转复核、指示灯绿色未点亮、仪表占位读数、目标不可见、OCR 关键词与读数阈值；`pinecam_agent.py`、`pinecam_checklist.json` 与 `launcher_app/app.yaml` 已同步到 `maixcam2-943c`（2.0.0 已备份），板端启动日志打印 `fw 2.0.1`，Qt 状态条显示固件 2.0.1 在线；对亮屏笔记本执行 `board` 单项巡检返回 `unknown/review`（`target_visible=false`），不再误判为 `normal/match`；
- **2.0.2 真实板卡规则修订（2026-12-26）**：针对真实 STM32F103 板全检 0 正常/6 待复核暴露的问题，补齐 `abnormal_signs":[]"` 多余引号 JSON 修复、过滤光照/过曝/反光/模糊等纯拍摄画质描述（保留烧焦/破损/松脱等硬件缺陷）、显式 `lamps` 在 `target_visible=false` 时仍按灯态判定、`board` 提示词声明拍摄质量问题不写入异常、`label` 关键词补入 `STM32`/`STM32F103`/`V9.2`、OCR 为空时回退 VLM 提取文字；单测扩充到 20 项并全部通过；
- **2.0.3 OCR 占位图兜底（已部署并实机复测，2026-12-26）**：实测发现 OCR 模型会返回 `![image]()` 占位符而非空串，2.0.3 先将 Markdown 图片占位符剔除再判断是否为空，并回退 VLM；2.0.3 已部署到 `maixcam2-943c`（2.0.1/2.0.2 均有备份），Qt 状态条显示固件 2.0.3 在线；
- **2.3.0 界面精简（已部署并实机验证，2026-12-26）**：板端主页重排为单列：顶部品牌/在线状态/右上角「主页」，任务选择条（左右箭头 + 任务名 + `n/m`），结果卡只保留等级色块、摘要（最多 3 行）与时间/来源，底部三个主按钮「实时预览」「全检」「开始巡检」；预览页叠加条缩为「实时预览」+ 在线状态 + 「任务页」「切换任务」「拍照巡检」。模型返回格式异常时不再把原始 JSON 塞进界面，统一显示「识别结果格式异常，需人工复核」（完整原文仍保留在日志与 `fields.raw_excerpt`）。Qt 工作台同步精简为四页签（巡检 / 待处置 / 巡检记录 / 设置），设备栏只显示设备、固件、在线状态与待处置数，结果卡只留等级大字、短摘要和一行元信息。部署前将 2.2.0 备份到 `/root/pinecam_backup_2.2.0_20261226/`；实机验证：启动日志 `[ui] preview camera opened 640x480`，抓取主界面/结果卡/预览帧确认布局，经 Qt 触发巡检返回结果并自动关闭预览；旧历史已备份并清空（板端 `/root/pinecam_events_backup_20261226.jsonl`、Qt `pinecam_local_history_backup_20261226.jsonl`），待处置归零；本地 39 项单测通过；
- **2.2.0 实时取景预览（已部署并实机验证，2026-12-26）**：`pinecam_agent.py` 增加 640×480 实时预览模式：启动默认在屏幕上实时显示摄像头画面，顶部叠加当前任务与在线状态，底部提供「返回任务」「切换任务」「拍照巡检」三个触摸按钮；任务页底部扩充为「单项巡检」「全检全部」「实时预览」「返回主页」四个按钮。预览相机与 1280×960 正式拍照共用摄像头并以 `PREVIEW_LOCK` + `close_preview_camera()` 互斥，任何巡检触发（触摸或 MQTT/定时）进入 busy 前先释放预览相机；预览打开失败时显示「摄像头预览不可用」并每 2 秒重试。部署前已将 2.1.0 备份到 `/root/pinecam_backup_2.1.0_20261226/`。实机验证：服务启动日志输出 `[ui] preview camera opened 640x480`，抓取预览帧与主界面帧核对叠加文字/按钮布局清晰、画面为真实开发板；在预览状态下经 MQTT 触发 `board_profile`，日志出现 `[ui] preview off while busy`，随后 1280×960 拍照成功并在 6.7 秒返回 `match/normal`、`boardId=stm32f103_v92`，证明预览与正式采集的相机切换正常；本地 39 项单测（12 + 27，含预览相机先关闭再拍照的回归用例）全部通过；
- **2.1.0 单板身份识别接入（已部署并通过 MQTT 实机触发，2026-12-26）**：`pinecam_agent.py` 增加 `board_profile` 规则与 `load_board_profiles_cached()`，采集改为 `camera.Camera(1280, 960)` + `skip_frames(10)`；默认清单 `desk-v2` 新增首项 `board_profile`（共 7 任务），`launcher_app/app.yaml` 同步 2.1.0；38 项本地单测通过（含两项新增模型 JSON 容错：真实 `board` 日志出现 `OLED 显示 "Modbus Control"、...` 的值内未转义双引号，新增 `_escape_inner_quotes` 按 JSON 结构边界只转义字符串内部引号；真实 `board` 日志还出现模型输出过长在 `ocr` 字段中途截断，新增 `_close_truncated_json`，仅在 `observed`/`abnormal_signs` 已存在时才闭合字符串和括号做兜底解析）；部署前已备份 2.0.3 到 `/root/pinecam_backup_2.0.3_20261226/`。实测日志 `[checklist] loaded desk-v2 tasks= 7`，MQTT 下发 `{"setTask":"board_profile","captureNow":true}` 后 6.2 秒返回 `match/normal`、`boardId=stm32f103_v92`（OCR 命中 `STM32F103`、`V9.2`），板端 TTS 播报“板卡身份识别（固定参考档案），正常。”；结果注明“只完成身份匹配，ROI 实拍核验尚未对齐”；补上模型 JSON 值内引号/输出截断容错后再次经 MQTT 触发 `board`，3.6 秒返回 `match/normal`（VLM 描述“一张 blue PCB 开发板…外观完整无严重破损”，OCR 读到 `STM32F103 V9.2`），说明 1280×960 采集下既有外观任务也可正常解析；
- **真实 STM32F103 V9.2 开发板全检实测（2.0.3，2026-12-26 16:49:45~16:50:05）**：`board` 正常/核对一致（OCR `STM32F103 V9.2`，`abnormal_signs=[]`）；`label` 正常/核对一致（OCR 命中 `STM32`、`STM32F103`、`V9.2`）；`lamp` 正常/核对一致（绿色指示灯正常）；`port` 待复核/不确定（未接线缆，画面仅单块电路板）；`hmi` 待复核/需关注（摄像头未对准 Qt 上位机界面，OCR 读到板卡丝印而非 `PineCAM`/`巡检`）；`meter` 待复核/不确定（板载屏幕未点亮）。全检共 6 项：正常 3、待复核 3、告警 0、不确定 2，耗时 23.2 秒；
- **已通过 MQTT 实机验证**：
  - 连接后自动 `getState` / `syncHistory` / `setTask`，状态条同步固件 2.0.3、计划 `desk-v2`、6 个任务与心跳；
  - 单项巡检（`board`）返回 `normal/match` 并进入 Qt 结果卡与历史；`label` OCR 无文字时返回 `unknown/review` 并进入待处置；
  - 全检 6 项实测耗时约 19.9 秒，汇总 `patrol` 正常/待复核/告警/不确定计数并在 Qt 展示；
  - 拍照问答经 `ask` 上行 `qa`，Qt 问答卡片与记录页更新；
  - 定时巡检开启/关闭后板端回传 `schedule` 并持久化；
  - 语音开关切换后板端回传 `config`，开启时经 VoxCPM 合成并播放 `开发板/设备外观巡检，正常。` 等提示；
  - 异常处置经 `ack` 同步，板端写入 `/root/pinecam_acks.json` 并下行确认，板端/本地待处置数分别从 12/11 降为 11/10；
  - 计划配置页下发 `setChecklist` 后板端保存 `custom-v1` 6 任务并回传 `checklist`；随后已恢复默认 `desk-v2`；
  - 报告导出生成 UTF-8 HTML 文件，包含异常处置、巡检记录、拍照问答三张表；
- **本地规则单测**：`tests/test_pinecam_rules.py` 已扩充到 26 项，覆盖 JSON 容错（含真实 `board` 日志的值内未转义双引号和输出截断兜底）、目标可见性缺省、目标/非目标对象拦截、低置信度复核、拍摄画质词过滤与硬件缺陷保留、显式 `lamps` 优先、关键词异常、红/黄/绿灯与未点亮、铭牌命中/未命中、OCR 占位符回退 VLM、读数阈值与占位读数、`board_profile` 身份唯一命中/同分候选/未知文字/空文字、OCR 回退 VLM 文本提取以及 1280×960 采集与 `skip_frames(10)` 参数；另 `tests/test_board_profiles.py` 12 项覆盖档案校验与 5 块板身份匹配；
- **现场边界**：当前默认清单面向桌面与通用电控对象；若部署到具体设备台架，应在「计划配置」按对象替换基线描述、关键词与 `meter` 阈值，再用全检复核；当前不声称识别准确率、响应时延或现场覆盖率指标；
- **尚未实现**：PMOD 外设、ThingsBoard、CPM Harness 独立工具、实时语音对话等仍为后续规划。

## 9. 依赖与获取

| 类别 | 组件 | 获取方式 / 当前版本 |
|---|---|---|
| 模型 API | OpenBMB / ModelBest 平台 MiniCPM 系列、VoxCPM | platform.modelbest.cn；当前调用 `MiniCPM-V-4.7-1B`、`MiniCPM-OCR-1.0`、VoxCPM TTS |
| 板端框架 | MaixPy · MaixCDK · MaixVision · MaixHub | Sipeed 官方 Wiki；板端系统 Ubuntu 22.04 + Python 3.13.2 |
| MQTT | paho-mqtt 2.x、broker.emqx.io:1883 | 示例 broker 仅供联调，现场替换为平台 broker |
| Qt 侧 | Qt 5.15.2 MinGW + QtMqtt 5.15.2 | 笔记本 `C:\Users\11694\Qt` 与 `C:\Users\11694\build-IOTClient` |
| 硬件 | 松果 CAM（基于 MaixCAM2，AX630C） | OpenBMB 火种计划发放 / 采购 |

> 第三方框架、模型与协议栈本体不复制进仓；设备 API 凭证由板端绑定/环境变量提供，不写入仓库。

## 10. 后续演进

1. **台架与场景校准**：在「计划配置」中按真实对象维护任务基线、关键词与 `meter` 阈值，并启用定时巡检；
2. **本地反馈扩展**：PMOD LED 分级灯效、舵机姿态与更多声光交互；
3. **交互升级**：接入 MiniCPM-o 实时问答、角色/音色切换与 CPM Harness 工具封装；
4. **平台通道**：接入 ThingsBoard telemetry/attributes/RPC；与 L1 网关只读状态桥接；
5. **联调与素材**：录制现场巡检、语音播报与 Qt 联调演示，补充响应时延与识别覆盖统计。

## 11. 边界与口径

- 本工程已落地的是**现场多模态巡检与运维终端**：清单巡检 + 全检/定时 + 结构化识别 + 本地规则 + 触摸屏 + 语音播报 + 拍照问答 + 异常处置闭环 + MQTT 双向链路 + Qt 工作台；不声称已实现本地端侧大模型部署、实时全双工语音对话或识别准确率指标；
- 模型不替代人工判定：`verdict` 只输出 `match / review / unknown`，最终检修/合格判定由现场人员负责；模型不臆造读数；
- 告警分级、关键词匹配、阈值比较与班次统计由板端本地规则完成；
- 本地端侧推理与离线部署属 RK3588 备选节点方向，与本终端前后端互补；
- 规划中的 PMOD 外设、ThingsBoard 与实时语音参数，以后续上机实测为准；
- 二期联调链路见 [`../../docs/系统集成与联调路线图.md`](../../docs/系统集成与联调路线图.md) 阶段 5。