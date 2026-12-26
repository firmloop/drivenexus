#!/usr/bin/env python3
"""PineCAM v3 multimodal inspection & operations terminal (firmware 2.0.3).

Board side: checklist-driven VLM/OCR inspection, local rule grading, full patrol,
scheduled patrol, alarm acknowledgement, photo Q&A, TTS voice feedback, touchscreen UI,
MQTT state/heartbeat/outbox/history sync. Designed for DriveNexus DCP edge domain.
"""

import base64
import copy
import json
import os
import queue
import re
import signal
import subprocess
import sys
import threading
import time

from maix import camera, display, image, touchscreen
import paho.mqtt.client as mqtt

try:
    import board_profiles as _board_profiles
except Exception:
    _board_profiles = None

# Lean rootfs ships CA bundle at /etc/ssl/certs/ca-certificates.crt, while Python's
# compiled default path points at /usr/lib/ssl/cert.pem (missing). Point urllib/SSL
# at the real bundle before map_demos.speech creates its default context.
if os.path.exists("/etc/ssl/certs/ca-certificates.crt"):
    os.environ.setdefault("SSL_CERT_FILE", "/etc/ssl/certs/ca-certificates.crt")

FW_VERSION = "2.2.0"
BROKER = "broker.emqx.io"
PORT = 1883
DEVID = "maixcam2-943c"
TOPIC_UP = "PINECAM/UPLoad/" + DEVID
TOPIC_DOWN = "PINECAM/DownLoad/" + DEVID
SHOT = "/root/shot.jpg"
CAPTURE_WIDTH = 1280
CAPTURE_HEIGHT = 960
CAPTURE_WARMUP_FRAMES = 10
PREVIEW_WIDTH = 640
PREVIEW_HEIGHT = 480
PREVIEW_WARMUP_FRAMES = 10
BOARD_PROFILES_PATH = "/root/pinecam_boards/boards.json"
VLM = "/root/pinecam_vlm.py"
CHECKLIST_PATH = "/root/pinecam_checklist.json"
EVENTS_PATH = "/root/pinecam_events.jsonl"
ACKS_PATH = "/root/pinecam_acks.json"
SCHEDULE_PATH = "/root/pinecam_schedule.json"
CONFIG_PATH = "/root/pinecam_config.json"
OUTBOX_PATH = "/root/pinecam_outbox.jsonl"
TTS_PATH = "/root/pinecam_tts.wav"
FONT = "/maixapp/share/font/SourceHanSansCN-Regular.otf"
MAP_APP = "/maixapp/modelbest/current/apps/map_vision_cam2"

DOWN_Q = queue.Queue()
STOP = threading.Event()
STATE_LOCK = threading.Lock()
ACK_LOCK = threading.RLock()
OUTBOX_LOCK = threading.Lock()
SPEECH_LOCK = threading.Lock()
SCHED_LOCK = threading.Lock()
TASKS = []
CHECKLIST = {}
BOARD_PROFILES = None
ACKS = {}
SCHEDULE = {"enabled": False, "intervalSec": 60}
NEXT_PATROL_AT = 0.0
SPEECH_PENDING = None
SPEECH_EVENT = threading.Event()
LAST_HB = 0.0
LAST_OUTBOX_TRY = 0.0

STATE = {
    "connected": False,
    "busy": False,
    "busy_label": "",
    "task_idx": 0,
    "last_evt": None,
    "last_source": "",
    "last_error": "",
    "last_time": "",
    "publish_error": "",
    "version": 0,
    "pending_count": 0,
    "progress": "",
    "voice_enabled": True,
    "schedule_enabled": False,
    "schedule_interval": 60,
}

screen = None
touch = None
PREVIEW_CAM = None
PREVIEW_LOCK = threading.Lock()
canvas = None
W, H = 640, 480
BTN_Y = 362
BTN_H = 88

BG = None
CARD = None
BORDER = None
FG = None
SUBTEXT = None
ACCENT = None
SECOND = None
GREEN = None
AMBER = None
RED = None
MUTED = None
GRAY = None
LEVEL_MAP = {}
VERDICT_MAP = {}

ALERT_WORDS = [
    "冒烟", "烧焦", "烧毁", "烧蚀", "焦糊", "发黑", "碳化", "起火", "火花", "漏电",
    "裸露", "破损", "断裂", "脱落", "松脱", "故障", "报警", "击穿", "裂痕", "断线",
    "虚接", "短路", "过压", "欠压", "异味", "smoke", "burn", "spark", "damage",
    "broken", "loose", "leak", "crack",
]

# 防止整机电脑/桌面无关对象被模型当成“板卡/接口”而误判为正常。
TARGET_GUARD_TERMS = {
    "device": [
        "pcb", "pcba", "开发板", "控制板", "驱动板", "电路板", "板卡", "核心板",
        "底板", "电子模块", "芯片", "元器件", "焊点", "排针", "接线端子",
    ],
    "port": [
        "插头", "插接", "端子", "排针", "排线", "线束", "连接器", "接线",
        "usb口", "type-c", "type c", "杜邦线", "排母", "插座",
    ],
}
NOT_TARGET_GUARD_TERMS = {
    "device": ["笔记本电脑", "笔记本", "键盘", "显示器", "手机", "平板", "laptop", "notebook", "keyboard", "monitor"],
    "port": ["笔记本电脑", "笔记本", "键盘", "laptop", "notebook", "keyboard"],
}

DEFAULT_TASKS = [
    {
        "id": "board",
        "name": "开发板/设备外观巡检",
        "obj": "device",
        "goal": "检查画面中的开发板、控制器或电子设备外观与接口状态。",
        "expected": "设备外观正常，无明显烧焦、破损或松脱",
        "rule": "visual",
    }
]


def handle_signal(signum, frame):
    STOP.set()


signal.signal(signal.SIGTERM, handle_signal)
signal.signal(signal.SIGINT, handle_signal)


def now_ms():
    return int(time.time() * 1000)


def one_line(s, limit=160):
    return re.sub(r"\s+", " ", str(s or "")).strip()[:limit]


def update_state(**kw):
    with STATE_LOCK:
        STATE.update(kw)
        STATE["version"] += 1


def load_json(path, default):
    try:
        with open(path, encoding="utf-8") as f:
            return json.load(f)
    except Exception:
        return copy.deepcopy(default)


def atomic_write_json(path, obj):
    tmp = path + ".tmp"
    with open(tmp, "w", encoding="utf-8") as f:
        json.dump(obj, f, ensure_ascii=False, indent=2)
    os.replace(tmp, path)


def load_config():
    data = load_json(CONFIG_PATH, {"voice": True})
    return {"voice": bool(data.get("voice", True))}


def save_config(cfg):
    atomic_write_json(CONFIG_PATH, cfg)


def load_schedule():
    data = load_json(SCHEDULE_PATH, {"enabled": False, "intervalSec": 60})
    try:
        interval = int(data.get("intervalSec", 60))
    except Exception:
        interval = 60
    interval = max(15, min(3600, interval))
    return {"enabled": bool(data.get("enabled", False)), "intervalSec": interval}


def save_schedule(sched):
    atomic_write_json(SCHEDULE_PATH, sched)


def load_acks():
    data = load_json(ACKS_PATH, {})
    return data if isinstance(data, dict) else {}


def save_acks():
    with ACK_LOCK:
        snapshot = dict(ACKS)
    try:
        atomic_write_json(ACKS_PATH, snapshot)
    except Exception as e:
        print("[acks] save failed:", repr(e), flush=True)


def event_key(ts, task_id):
    try:
        t = int(float(ts))
    except Exception:
        t = 0
    return "%d|%s" % (t, str(task_id or ""))


def evt_key(evt):
    return event_key(evt.get("ts", 0), evt.get("taskId", ""))


def decorate_ack(evt):
    copy_evt = dict(evt)
    if copy_evt.get("evt") == "check":
        with ACK_LOCK:
            rec = ACKS.get(evt_key(copy_evt))
        if rec:
            copy_evt["acked"] = True
            copy_evt["disposition"] = rec.get("disposition", "")
            copy_evt["ackTs"] = rec.get("ackTs", 0)
        else:
            copy_evt["acked"] = False
    return copy_evt


def init_colors():
    global BG, CARD, BORDER, FG, SUBTEXT, ACCENT, SECOND, GREEN, AMBER, RED, MUTED, GRAY
    global LEVEL_MAP, VERDICT_MAP
    BG = image.Color.from_rgb(13, 18, 29)
    CARD = image.Color.from_rgb(24, 33, 48)
    BORDER = image.Color.from_rgb(45, 60, 80)
    FG = image.Color.from_rgb(244, 249, 255)
    SUBTEXT = image.Color.from_rgb(148, 163, 184)
    ACCENT = image.Color.from_rgb(41, 174, 152)
    SECOND = image.Color.from_rgb(43, 92, 148)
    GREEN = image.Color.from_rgb(46, 204, 113)
    AMBER = image.Color.from_rgb(245, 176, 65)
    RED = image.Color.from_rgb(225, 85, 95)
    MUTED = image.Color.from_rgb(65, 78, 96)
    GRAY = image.Color.from_rgb(105, 125, 152)
    LEVEL_MAP = {
        "normal": ("正常", GREEN),
        "review": ("待复核", AMBER),
        "alert": ("告警", RED),
    }
    VERDICT_MAP = {
        "match": ("核对一致", GREEN),
        "review": ("需关注", AMBER),
        "unknown": ("不确定", GRAY),
    }


# ---------------------------------------------------------------------------
# Checklist / prompts / rule layer
# ---------------------------------------------------------------------------

def default_prompt(task):
    rule = task.get("rule", "visual")
    obj = str(task.get("obj", "")).strip().lower()
    if rule == "label":
        return ("请识别并输出图片中设备铭牌、板卡丝印或界面标题上的文字，保持原有行序，"
                "不要解释，不要补全看不清的字。画面中没有相关文字时输出空字符串。")
    if rule == "board_profile":
        return ("请识别并输出图片中设备铭牌、板卡丝印、芯片型号和界面标题上的文字，"
                "保持原有行序，不要解释，不要补全看不清的字。只输出识别到的文字。")
    if rule == "lamp":
        return ("你是 DriveNexus 现场多模态巡检终端。请检查图片中清晰可见的设备指示灯、状态灯或圆形灯态指示。"
                "只输出一个JSON对象，不要Markdown，不要额外解释。格式："
                "{\"target_visible\":true或false,\"observed\":\"一句话描述看到的指示灯\","
                "\"lamps\":[{\"color\":\"green|red|amber|off|other\",\"state\":\"on|off|blinking|unknown\"}],"
                "\"abnormal_signs\":[\"异常迹象，没有就留空数组\"],\"confidence\":0.0到1.0}。"
                "画面中没有明确指示灯或灯态时target_visible设为false。不要臆造灯色。")
    if rule == "meter":
        return ("你是 DriveNexus 现场多模态巡检终端。请读取图片中仪表或设备显示屏上的数值，不要读取无关的聊天文字。"
                "只输出一个JSON对象，不要Markdown，不要额外解释。格式："
                "{\"target_visible\":true或false,\"observed\":\"一句话描述看到的仪表或屏幕\","
                "\"reading\":\"读数原文，没有就留空\",\"unit\":\"单位，没有就留空\","
                "\"ocr\":\"画面中的数字和文字\",\"abnormal_signs\":[],\"confidence\":0.0到1.0}。"
                "没有明确仪表/设备读数时target_visible设为false。不要臆造读数。")
    name = task.get("name", "目标检查")
    goal = task.get("goal", "检查画面中的目标设备外观与连接状态。")
    guard = ""
    if obj == "device":
        guard = ("只检查裸露的 PCB/开发板、控制板、驱动板或电子模块本体；整台笔记本电脑、显示器、手机或键盘不属于巡检目标，"
                 "看到这些整机时 target_visible 必须为 false，并在 observed 中写明看到的是整机而不是板卡。")
    elif obj == "port":
        guard = ("只检查裸露板卡或设备上的插头、端子、排针、排线、线束和连接器；整台笔记本电脑机身、键盘或屏幕不属于接口/线束目标，"
                 "画面中只有笔记本电脑时应将 target_visible 设为 false，不要把“电脑有接口”当作已看到目标。")
    return ("你是 DriveNexus 现场多模态巡检终端。当前任务：%s。%s%s "
            "只输出一个合法JSON对象，不要Markdown代码块，不要额外解释。格式："
            "{\"target_visible\":true或false,\"observed\":\"一句话描述实际看到的目标与状态\","
            "\"abnormal_signs\":[\"观察到的异常迹象，没有就留空数组\"],"
            "\"ocr\":\"画面中的设备文字，没有就留空\",\"confidence\":0.0到1.0}。"
            "只有烧焦、破损、松脱、缺失、异物等硬件物理异常才能写入abnormal_signs；"
            "光照过曝、反光、模糊、画面不清等拍摄质量问题不要写入abnormal_signs。"
            "只有画面中明确出现任务目标时才把target_visible设为true；不是目标或看不清时设为false。不要臆造。"
            % (name, goal, guard))


def normalize_task(raw):
    if not isinstance(raw, dict):
        return None
    tid = str(raw.get("id", "")).strip()
    name = str(raw.get("name", "")).strip()
    if not tid or not name:
        return None
    rule = str(raw.get("rule", "visual")).strip().lower() or "visual"
    if rule == "hmi":
        rule = "label"
    if rule not in ("visual", "label", "lamp", "meter", "board_profile"):
        rule = "visual"
    if raw.get("use_ocr") and rule == "visual":
        rule = "label"
    t = {
        "id": tid,
        "name": name,
        "obj": str(raw.get("obj", "")).strip() or "target",
        "goal": str(raw.get("goal", "")).strip() or ("检查" + name),
        "expected": str(raw.get("expected", "")).strip() or "无明显异常",
        "rule": rule,
    }
    if rule in ("label", "lamp", "meter", "board_profile"):
        t["use_ocr"] = (rule in ("label", "board_profile"))
    for key in ("expected_keywords", "target_terms", "not_target_terms"):
        kws = raw.get(key)
        if isinstance(kws, str):
            kws = [x.strip() for x in re.split(r"[,，;；\n]+", kws) if x.strip()]
        if isinstance(kws, list) and kws:
            t[key] = [str(x).strip() for x in kws if str(x).strip()]
    if t["obj"] in TARGET_GUARD_TERMS and "target_terms" not in t:
        t["target_terms"] = list(TARGET_GUARD_TERMS[t["obj"]])
    if t["obj"] in NOT_TARGET_GUARD_TERMS and "not_target_terms" not in t:
        t["not_target_terms"] = list(NOT_TARGET_GUARD_TERMS[t["obj"]])
    for key in ("min", "max"):
        val = raw.get(key)
        if val not in (None, ""):
            try:
                t[key] = float(val)
            except Exception:
                pass
    prompt = raw.get("prompt")
    t["prompt"] = str(prompt).strip() if isinstance(prompt, str) and prompt.strip() else default_prompt(t)
    return t


def load_checklist():
    global CHECKLIST, TASKS
    try:
        with open(CHECKLIST_PATH, encoding="utf-8") as f:
            data = json.load(f)
        if not isinstance(data, dict):
            raise ValueError("checklist not object")
        tasks = []
        seen = set()
        for raw in data.get("tasks", []):
            t = normalize_task(raw)
            if t and t["id"] not in seen:
                tasks.append(t)
                seen.add(t["id"])
        if not tasks:
            raise ValueError("checklist has no tasks")
        data["tasks"] = tasks
        data["checklist"] = str(data.get("checklist", "desk-v2"))
        data["name"] = str(data.get("name", "DriveNexus 巡检计划"))
        CHECKLIST = data
        TASKS = tasks
        print("[checklist] loaded", CHECKLIST.get("checklist"), "tasks=", len(TASKS), flush=True)
    except Exception as e:
        print("[checklist] load failed:", repr(e), flush=True)
        CHECKLIST = {"checklist": "desk-v2", "name": "DriveNexus 巡检计划",
                     "tasks": [normalize_task(x) for x in DEFAULT_TASKS]}
        TASKS = CHECKLIST["tasks"]


def save_checklist(data):
    global CHECKLIST, TASKS
    if not isinstance(data, dict):
        raise ValueError("checklist must be an object")
    raw_tasks = data.get("tasks")
    if not isinstance(raw_tasks, list):
        raise ValueError("tasks must be a list")
    tasks = []
    seen = set()
    for raw in raw_tasks[:12]:
        t = normalize_task(raw)
        if t and t["id"] not in seen:
            tasks.append(t)
            seen.add(t["id"])
    if not tasks:
        raise ValueError("checklist needs at least one task")
    clean = {
        "checklist": str(data.get("checklist", "custom-v1")).strip() or "custom-v1",
        "name": str(data.get("name", "上位机自定义巡检计划")).strip() or "上位机自定义巡检计划",
        "tasks": tasks,
    }
    atomic_write_json(CHECKLIST_PATH, clean)
    CHECKLIST = clean
    TASKS = tasks
    print("[checklist] saved", clean["checklist"], "tasks=", len(tasks), flush=True)
    return clean


def load_history():
    events = []
    try:
        with open(EVENTS_PATH, encoding="utf-8") as f:
            for line in f:
                line = line.strip()
                if not line:
                    continue
                try:
                    evt = json.loads(line)
                    if isinstance(evt, dict) and evt.get("evt") == "check":
                        events.append(evt)
                except Exception:
                    pass
    except FileNotFoundError:
        pass
    except Exception as e:
        print("[events] read failed:", repr(e), flush=True)
    return events[-500:]


def load_recent_records(limit=80):
    records = []
    try:
        with open(EVENTS_PATH, encoding="utf-8") as f:
            for line in f:
                line = line.strip()
                if not line:
                    continue
                try:
                    evt = json.loads(line)
                    if isinstance(evt, dict) and evt.get("evt") in ("check", "qa", "patrol"):
                        records.append(evt)
                except Exception:
                    pass
    except FileNotFoundError:
        pass
    except Exception as e:
        print("[events] read recent failed:", repr(e), flush=True)
    out = []
    for evt in records[-max(1, int(limit)):]:
        out.append(decorate_ack(evt) if evt.get("evt") == "check" else evt)
    return out


def append_history(evt):
    try:
        with open(EVENTS_PATH, "a", encoding="utf-8") as f:
            f.write(json.dumps(evt, ensure_ascii=False) + "\n")
    except Exception as e:
        print("[events] append failed:", repr(e), flush=True)


def count_pending_ack():
    events = load_history()
    with ACK_LOCK:
        ack_keys = set(ACKS.keys())
    return sum(1 for e in events if e.get("level") in ("review", "alert")
               and evt_key(e) not in ack_keys)


def refresh_pending_state():
    try:
        n = count_pending_ack()
    except Exception:
        n = 0
    update_state(pending_count=n)
    return n


def load_last_event():
    try:
        recent = load_recent_records(1)
        if not recent:
            return
        evt = recent[-1]
        ts = evt.get("ts", 0) or 0
        tstr = time.strftime("%H:%M:%S", time.localtime(ts / 1000.0)) if ts else ""
        update_state(last_evt=evt, last_source=evt.get("source", ""), last_time=tstr)
    except Exception as e:
        print("[events] load last failed:", repr(e), flush=True)


# ---------------------------------------------------------------------------
# Model calls / capture
# ---------------------------------------------------------------------------

def call_vlm(prompt, kind="vlm"):
    pb64 = base64.b64encode((prompt or "").encode("utf-8")).decode("ascii")
    args = [sys.executable, VLM, SHOT, pb64]
    if kind == "ocr":
        args.append("ocr")
    r = subprocess.run(args, capture_output=True, text=True, timeout=90)
    if r.returncode != 0:
        raise RuntimeError("vlm failed: " + ((r.stderr or r.stdout) or "")[-300:])
    lines = [x for x in r.stdout.splitlines() if x.strip()]
    data = json.loads(lines[-1])
    return str(data.get("ans", ""))


def take_photo():
    # 实时预览可能占着摄像头，正式拍照前先释放，避免两路 Camera 同时打开。
    close_preview_camera()
    cam = camera.Camera(CAPTURE_WIDTH, CAPTURE_HEIGHT)
    try:
        # 第一帧自动曝光尚未稳定，直接读取会得到过曝黄图；先丢弃若干帧再拍。
        if CAPTURE_WARMUP_FRAMES > 0 and hasattr(cam, "skip_frames"):
            cam.skip_frames(CAPTURE_WARMUP_FRAMES)
        img = cam.read()
    finally:
        cam.close()
    jpeg = img.to_jpeg(90).to_bytes()
    with open(SHOT, "wb") as f:
        f.write(jpeg)
    print("[1] photo", len(jpeg), "bytes ->", SHOT, flush=True)
    return jpeg


def load_board_profiles_cached():
    global BOARD_PROFILES
    if BOARD_PROFILES is not None:
        return BOARD_PROFILES
    if _board_profiles is None:
        print("[board] board_profiles module unavailable", flush=True)
        BOARD_PROFILES = {}
        return BOARD_PROFILES
    try:
        BOARD_PROFILES = _board_profiles.load_profiles(BOARD_PROFILES_PATH)
        print("[board] loaded profiles=%d path=%s" % (
            len(BOARD_PROFILES.get("boards", [])), BOARD_PROFILES_PATH), flush=True)
    except Exception as e:
        print("[board] load profiles failed:", repr(e), flush=True)
        BOARD_PROFILES = {}
    return BOARD_PROFILES


MODEL_JSON_KEYS = (
    "target_visible", "observed", "summary", "abnormal_signs", "ocr", "confidence",
    "reading", "unit", "lamps", "color", "state",
)


def _try_json_dict(s):
    for kwargs in ({}, {"strict": False}):
        try:
            v = json.loads(s, **kwargs)
            if isinstance(v, dict):
                return v
        except Exception:
            pass
    return None


def _escape_inner_quotes(txt):
    """Escape unescaped double quotes inside JSON string values.

    Models sometimes put raw quoted phrases inside observed/ocr strings, e.g.
    "observed": "OLED 显示 "Modbus Control"、按钮". A quote is treated as the
    closing quote only when what follows looks like JSON structure (end, '}',
    ']', ':', or a comma followed by the next quoted key/object end).
    """
    out = []
    i = 0
    n = len(txt)
    in_str = False
    while i < n:
        ch = txt[i]
        if not in_str:
            out.append(ch)
            if ch == '"':
                in_str = True
            i += 1
            continue
        if ch == "\\":
            out.append(ch)
            if i + 1 < n:
                out.append(txt[i + 1])
                i += 2
            else:
                i += 1
            continue
        if ch == '"':
            j = i + 1
            while j < n and txt[j] in " \t\r\n":
                j += 1
            nxt = txt[j] if j < n else ""
            closing = nxt in ("", "}", "]", ":")
            if nxt == ",":
                k = j + 1
                while k < n and txt[k] in " \t\r\n":
                    k += 1
                after_comma = txt[k] if k < n else ""
                closing = after_comma in ('"', "}", "]")
            if closing:
                out.append(ch)
                in_str = False
                i += 1
                continue
            out.append('\\"')
            i += 1
            continue
        out.append(ch)
        i += 1
    return "".join(out)


def _repair_model_json_text(s):
    txt = s.strip()
    if txt.startswith("```"):
        lines = txt.splitlines()
        if lines and lines[0].strip().startswith("```"):
            lines = lines[1:]
        if lines and lines[-1].strip().startswith("```"):
            lines = lines[:-1]
        txt = "\n".join(lines).strip()
    txt = re.sub(r",\s*([}\]])", r"\1", txt)
    keys = "|".join(MODEL_JSON_KEYS)
    # 模型偶尔把 key 的右侧引号写丢，例如 "abnormal_signs:[]；只修已知 key。
    txt = re.sub(r'"((?:%s))\s*:' % keys, r'"\1":', txt)
    # 少数输出把右引号错加到数组/标量值后面，例如 "abnormal_signs":[]"；去掉值后的多余引号。
    txt = re.sub(r'(:\s*(?:\[\s*\]|true|false|null|-?\d+(?:\.\d+)?))"(?=\s*[,}])', r'\1', txt)
    # 模型偶尔输出裸 key，例如 {observed:"..."}；只在对象/逗号后修已知 key。
    txt = re.sub(r'([,{]\s*)((?:%s))\s*:' % keys, r'\1"\2":', txt)
    # 值字符串里出现未转义的双引号；按 JSON 结构边界判断结束引号。
    txt = _escape_inner_quotes(txt)
    return txt


def _close_truncated_json(txt):
    """Best-effort close a JSON object truncated by the model output limit."""
    out = txt.rstrip()
    in_str = False
    escape = False
    stack = []
    for ch in out:
        if in_str:
            if escape:
                escape = False
            elif ch == "\\":
                escape = True
            elif ch == '"':
                in_str = False
            continue
        if ch == '"':
            in_str = True
        elif ch in "{[":
            stack.append("}" if ch == "{" else "]")
        elif ch in "}]":
            if stack:
                stack.pop()
    if in_str:
        if escape:
            out = out[:-1]
        out += '"'
    out = re.sub(r",\s*$", "", out)
    while stack:
        out += stack.pop()
    return out


def parse_model_json(text):
    if not isinstance(text, str):
        return None
    s = text.strip()
    if not s:
        return None
    candidates = [s]
    if s.startswith("```"):
        lines = s.splitlines()
        if lines and lines[0].strip().startswith("```"):
            lines = lines[1:]
        if lines and lines[-1].strip().startswith("```"):
            lines = lines[:-1]
        candidates.append("\n".join(lines).strip())
    i = s.find("{")
    j = s.rfind("}")
    if i >= 0 and j > i:
        candidates.append(s[i:j + 1])
    seen = set()
    for cand in candidates:
        if not cand or cand in seen:
            continue
        seen.add(cand)
        v = _try_json_dict(cand)
        if v is not None:
            return v
    for cand in list(seen):
        rep = _repair_model_json_text(cand)
        if not rep:
            continue
        if rep not in seen:
            seen.add(rep)
            v = _try_json_dict(rep)
            if v is not None:
                return v
            i2 = rep.find("{")
            j2 = rep.rfind("}")
            if i2 >= 0 and j2 > i2:
                v = _try_json_dict(rep[i2:j2 + 1])
                if v is not None:
                    return v
        # 模型输出过长被截断时，若关键判定字段已在文本中，闭合字符串/括号后再解析。
        if '"observed"' in rep and '"abnormal_signs"' in rep:
            i2 = rep.find("{")
            closed = _close_truncated_json(rep[i2:] if i2 >= 0 else rep)
            v = _try_json_dict(closed)
            if v is not None and isinstance(v.get("observed"), str):
                return v
    return None


def as_bool(v):
    if isinstance(v, bool):
        return v
    if v is None:
        return None
    if isinstance(v, str):
        s = v.strip().lower()
        if s in ("true", "1", "yes", "是", "有", "正常"):
            return True
        if s in ("false", "0", "no", "否", "无", "没有"):
            return False
        return None
    return bool(v)


def as_float(v):
    try:
        f = float(v)
    except Exception:
        return None
    if f != f:
        return None
    return max(0.0, min(1.0, f))


NO_SIGN_RE = re.compile(r"^(无|没有|未见|未发现|未观察到|正常|良好|完好|normal|none|n/a|ok)", re.I)
IMAGE_QUALITY_RE = re.compile(
    r"(光照|过曝|曝光|反光|逆光|模糊|失焦|虚焦|太暗|光线|亮度|阴影|拍摄距离|分辨率|细节不可见|看不清|清晰度)",
    re.I,
)
HARDWARE_DEFECT_RE = re.compile(
    r"(烧焦|烧毁|烧坏|焦黑|冒烟|冒火|破损|损坏|裂纹|断裂|断开|松脱|松动|脱落|变形|鼓起|漏液|"
    r"锈蚀|腐蚀|异物|污渍|短路|掉件|缺失|虚焊|断线|断针|歪斜|氧化|过热|异常发热)",
    re.I,
)
NO_READING_RE = re.compile(
    r"^(无|没有|未见|未识别|未读取|不可读|不可见|看不清|无法读取|无可见|无清晰|无明确|暂无|n/a|none|empty)",
    re.I,
)


def clean_signs(v):
    items = v if isinstance(v, list) else ([v] if v else [])
    out = []
    for it in items:
        if isinstance(it, dict):
            s = "；".join("%s=%s" % (k, val) for k, val in it.items())
        else:
            s = str(it)
        s = s.strip()
        if not s or s in ("[]", "{}"):
            continue
        if NO_SIGN_RE.search(s):
            continue
        if IMAGE_QUALITY_RE.search(s) and not HARDWARE_DEFECT_RE.search(s):
            continue
        out.append(s)
    return out


def has_alert_word(s):
    low = str(s).lower()
    return any(w.lower() in low for w in ALERT_WORDS)


def judge(task, parsed, raw_text, ocr_text=""):
    rule = task.get("rule", "visual")
    task_name = task.get("name", "")
    if parsed is None:
        return {
            "verdict": "unknown",
            "level": "review",
            "ocr": ocr_text[:800],
            "fields": {"raw_excerpt": one_line(raw_text, 240)},
            "note": "模型未返回合法结构化结果，需人工复核：" + one_line(raw_text, 220),
        }
    tvis = as_bool(parsed.get("target_visible")) if "target_visible" in parsed else None
    observed = one_line(parsed.get("observed") or parsed.get("summary") or "", 180)
    signs = clean_signs(parsed.get("abnormal_signs"))
    conf = as_float(parsed.get("confidence"))
    fields = {"observed": observed, "abnormal_signs": signs}
    if "target_visible" in parsed:
        fields["target_visible"] = tvis
    if conf is not None:
        fields["confidence"] = conf

    if rule == "board_profile":
        text = (ocr_text or str(parsed.get("ocr") or parsed.get("observed") or "")).strip()
        text = re.sub(r"!\[[^\]]*\]\([^)]*\)", "", text).strip()
        if text in ("[image]", "image"):
            text = ""
        fields["ocr_text"] = text[:1200]
        prof = load_board_profiles_cached()
        if not prof or not prof.get("boards") or _board_profiles is None:
            return {"verdict": "unknown", "level": "review", "ocr": text[:800],
                    "fields": fields, "note": "板卡参考档案未加载，无法确认板卡身份，需人工复核。"}
        if not text or not re.search(r"[\w\u4e00-\u9fff]", text):
            return {"verdict": "unknown", "level": "review", "ocr": "",
                    "fields": fields, "note": "未识别到有效的板卡丝印/型号文字，需人工复核。"}
        cands = _board_profiles.match_boards(text, prof)
        fields["candidates"] = [
            {"id": c.get("id"), "name": c.get("name", ""), "score": c.get("score"),
             "hits": c.get("hits", [])} for c in cands[:4]
        ]
        bid = _board_profiles.identify_board(text, prof)
        if not bid:
            if len(cands) > 1 and cands[0].get("score") == cands[1].get("score"):
                note = ("板卡身份存在多个同分候选（%s），需人工选择板卡。"
                        % "、".join(str(c.get("id")) for c in cands[:4]))
            else:
                note = ("OCR 文字未命中任何已装板卡身份基线，需人工核对："
                        + one_line(text, 100))
            return {"verdict": "review", "level": "review", "ocr": text[:800],
                    "fields": fields, "note": note}
        board = _board_profiles.get_board(bid, prof) or {}
        hits = cands[0].get("hits", []) if cands else []
        fields["boardId"] = bid
        fields["boardName"] = board.get("name", "")
        fields["identity_hits"] = hits
        note = ("板卡身份确认：%s（命中：%s）；只完成身份匹配，ROI 实拍核验尚未对齐。"
                % (board.get("name") or bid, "、".join(hits) or "-"))
        return {"verdict": "match", "level": "normal", "ocr": text[:800],
                "fields": fields, "note": note}

    if rule == "label":
        text = (ocr_text or str(parsed.get("ocr") or "")).strip()
        text = re.sub(r"!\[[^\]]*\]\([^)]*\)", "", text).strip()
        if text in ("[image]", "image"):
            text = ""
        fields["ocr_text"] = text[:1200]
        kws = [str(k) for k in (task.get("expected_keywords") or [])]
        fields["expected_keywords"] = kws
        if not text or not re.search(r"[\w\u4e00-\u9fff]", text):
            return {"verdict": "unknown", "level": "review", "ocr": "",
                    "fields": fields, "note": "未识别到有效的铭牌/丝印/界面文字，需人工复核。"}
        low = text.lower()
        if kws:
            hits = [k for k in kws if k.lower() in low]
            if hits:
                return {"verdict": "match", "level": "normal", "ocr": text[:800],
                        "fields": fields,
                        "note": "OCR 命中预期关键词（%s）：%s" % ("、".join(hits), one_line(text, 80))}
            return {"verdict": "review", "level": "review", "ocr": text[:800],
                    "fields": fields,
                    "note": "OCR 未命中预期关键词（%s）：%s" % ("、".join(kws), one_line(text, 80))}
        return {"verdict": "review", "level": "review", "ocr": text[:800],
                "fields": fields, "note": "已提取文字，未配置关键词基线，需人工复核：" + one_line(text, 80)}

    if rule == "lamp":
        lamps = parsed.get("lamps")
        if not isinstance(lamps, list):
            lamps = []
        fields["lamps"] = lamps
        if not lamps:
            if tvis is False:
                return {"verdict": "unknown", "level": "review", "ocr": "",
                        "fields": fields, "note": "未识别到目标对象：指示灯。" + (observed or "")}
            return {"verdict": "unknown", "level": "review", "ocr": "",
                    "fields": fields, "note": "未识别到明确的指示灯状态，需人工复核。" + (observed or "")}
        has_red = False
        has_amber = False
        has_green = False
        lit_green = False
        all_off = True
        for lamp in lamps:
            if isinstance(lamp, dict):
                color = str(lamp.get("color", "")).strip().lower()
                state = str(lamp.get("state", "")).strip().lower()
            else:
                color, state = str(lamp).strip().lower(), ""
            if "red" in color or "红" in color:
                has_red = True
            if "amber" in color or "yellow" in color or "黄" in color:
                has_amber = True
            is_green = ("green" in color) or ("绿" in color)
            is_lit = state in ("on", "lit", "steady", "常亮", "亮", "blinking", "闪烁")
            if is_green:
                has_green = True
                if is_lit:
                    lit_green = True
            is_off = (not state or state in ("off", "熄灭", "灭")) and (not color or color in ("off", "熄灭", "灭"))
            if state in ("on", "lit", "steady", "常亮", "亮", "blinking", "闪烁"):
                is_off = False
            if not is_off:
                all_off = False
        lamp_text = json.dumps(lamps, ensure_ascii=False).lower()
        if has_red:
            return {"verdict": "review", "level": "alert", "ocr": "",
                    "fields": fields, "note": "发现红色告警指示：" + one_line(observed or lamp_text, 100)}
        if has_amber:
            return {"verdict": "review", "level": "review", "ocr": "",
                    "fields": fields, "note": "发现黄色/琥珀色指示，需关注：" + one_line(observed or lamp_text, 100)}
        if lit_green:
            return {"verdict": "match", "level": "normal", "ocr": "",
                    "fields": fields, "note": "指示灯绿色状态正常：" + one_line(observed or lamp_text, 100)}
        if has_green:
            return {"verdict": "review", "level": "review", "ocr": "",
                    "fields": fields, "note": "指示灯为绿色但未确认点亮/常亮，需人工复核：" + one_line(observed or lamp_text, 100)}
        if all_off:
            return {"verdict": "review", "level": "review", "ocr": "",
                    "fields": fields, "note": "指示灯处于熄灭/无明确灯态，需人工复核：" + one_line(observed or lamp_text, 100)}
        return {"verdict": "review", "level": "review", "ocr": "",
                "fields": fields, "note": "指示灯状态不在预期范围：" + one_line(observed or lamp_text, 100)}

    if rule == "meter":
        reading = str(parsed.get("reading") or ocr_text or "").strip()
        fields["reading"] = reading
        if tvis is False:
            note = "未识别到目标对象：仪表/屏幕。"
            if observed:
                note += observed
            return {"verdict": "unknown", "level": "review", "ocr": ocr_text[:800],
                    "fields": fields, "note": note}
        if not reading or NO_READING_RE.search(reading):
            note = "未读取到明确仪表读数，需人工复核。"
            if observed:
                note += observed
            elif reading:
                note += one_line(reading, 80)
            return {"verdict": "unknown", "level": "review", "ocr": ocr_text[:800],
                    "fields": fields, "note": note}
        m = re.search(r"-?\d+(?:\.\d+)?", reading)
        num = float(m.group()) if m else None
        lo = task.get("min")
        hi = task.get("max")
        if num is not None and (lo is not None or hi is not None):
            if (lo is not None and num < float(lo)) or (hi is not None and num > float(hi)):
                return {"verdict": "review", "level": "alert", "ocr": ocr_text[:800],
                        "fields": fields, "note": "读数越界：%s（基线范围 %s ~ %s）" % (reading, lo, hi)}
            return {"verdict": "match", "level": "normal", "ocr": ocr_text[:800],
                    "fields": fields, "note": "读数在基线范围内：%s（%s ~ %s）" % (reading, lo, hi)}
        return {"verdict": "review", "level": "review", "ocr": ocr_text[:800],
                "fields": fields, "note": "已记录读数：%s（未配置阈值基线，需人工复核）" % one_line(reading, 80)}

    # default visual rules: board / port / custom
    if tvis is False:
        return {"verdict": "unknown", "level": "review", "ocr": "",
                "fields": fields, "note": "未识别到目标对象：%s。%s" % (task_name, observed or "")}
    if signs:
        alert = any(has_alert_word(s) for s in signs)
        return {"verdict": "review", "level": "alert" if alert else "review",
                "ocr": str(parsed.get("ocr") or "")[:800], "fields": fields,
                "note": "发现异常迹象：" + "；".join(signs[:3]) + (("。" + observed) if observed else "")}
    if tvis is True:
        obs_low = observed.lower()
        neg_terms = [str(x) for x in (task.get("not_target_terms") or []) if str(x).strip()]
        pos_terms = [str(x) for x in (task.get("target_terms") or []) if str(x).strip()]
        if observed and neg_terms and pos_terms:
            hit_neg = [x for x in neg_terms if x.lower() in obs_low]
            hit_pos = [x for x in pos_terms if x.lower() in obs_low]
            if hit_neg and not hit_pos:
                return {"verdict": "unknown", "level": "review",
                        "ocr": str(parsed.get("ocr") or "")[:800], "fields": fields,
                        "note": "画面更像非目标对象（%s），未确认任务目标：%s"
                                % ("、".join(hit_neg[:2]), observed)}
        if conf is not None and conf < 0.35:
            return {"verdict": "unknown", "level": "review",
                    "ocr": str(parsed.get("ocr") or "")[:800], "fields": fields,
                    "note": "目标识别置信度过低（%.2f），需人工复核：%s"
                            % (conf, observed or task_name)}
        return {"verdict": "match", "level": "normal",
                "ocr": str(parsed.get("ocr") or "")[:800], "fields": fields,
                "note": (observed + "；未见明显异常。") if observed else "未见明显异常。"}
    return {"verdict": "unknown", "level": "review",
            "ocr": str(parsed.get("ocr") or "")[:800], "fields": fields,
            "note": "未能确认目标对象状态，需人工复核：" + (observed or one_line(raw_text, 120))}


def scan_once(task, session_id=""):
    started = time.time()
    task = dict(task)
    jpeg = take_photo()
    kind = "ocr" if task.get("rule") in ("label", "board_profile") else "vlm"
    raw = call_vlm(task.get("prompt", ""), kind=kind)
    if kind == "ocr":
        ocr_text = re.sub(r"!\[[^\]]*\]\([^)]*\)", "", raw).strip()
        print("[2] ocr:", ocr_text[:160].replace("\n", " "), flush=True)
        if not re.search(r"[\w\u4e00-\u9fff]", ocr_text):
            # OCR 模型漏识别或只回占位图时，用 VLM 做一次文字兜底，避免板卡丝印明明可见却直接空结果。
            vraw = call_vlm(task.get("prompt", ""), kind="vlm")
            print("[2] ocr empty -> vlm raw:", one_line(vraw, 220), flush=True)
            parsed_v = parse_model_json(vraw)
            if parsed_v is not None:
                ocr_text = str(parsed_v.get("ocr") or parsed_v.get("observed") or "").strip()
            else:
                ocr_text = vraw.strip().strip('"').strip()
        parsed = {
            "target_visible": bool(ocr_text),
            "observed": "OCR 提取文字",
            "abnormal_signs": [],
            "ocr": ocr_text,
        }
    else:
        ocr_text = ""
        parsed = parse_model_json(raw)
        print("[2] vlm raw:", one_line(raw, 800), flush=True)
    res = judge(task, parsed, raw, ocr_text)
    return {
        "evt": "check",
        "deviceId": DEVID,
        "firmware": FW_VERSION,
        "checklist": CHECKLIST.get("checklist", ""),
        "taskId": task.get("id", ""),
        "taskName": task.get("name", ""),
        "obj": task.get("obj", ""),
        "level": res["level"],
        "verdict": res["verdict"],
        "ocr": res.get("ocr", ""),
        "fields": res.get("fields", {}),
        "expected": task.get("expected", ""),
        "note": res["note"],
        "model_kind": kind,
        "sessionId": session_id,
        "duration_ms": int((time.time() - started) * 1000),
        "ts": now_ms(),
    }


# ---------------------------------------------------------------------------
# MQTT / outbox / event publishing
# ---------------------------------------------------------------------------

try:
    client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2)
except AttributeError:
    client = mqtt.Client()


def append_outbox(evt):
    try:
        with OUTBOX_LOCK:
            with open(OUTBOX_PATH, "a", encoding="utf-8") as f:
                f.write(json.dumps(evt, ensure_ascii=False) + "\n")
    except Exception as e:
        print("[outbox] append failed:", repr(e), flush=True)


def publish_event(evt):
    try:
        if not STATE.get("connected"):
            return "mqtt offline"
        info = client.publish(TOPIC_UP, json.dumps(evt, ensure_ascii=False), qos=1)
        info.wait_for_publish(timeout=8)
        print("[4] published ->", TOPIC_UP, "evt=", evt.get("evt"),
              "task=", evt.get("taskId", ""), "source=", evt.get("source", ""), flush=True)
        return ""
    except Exception as e:
        print("publish failed:", repr(e), flush=True)
        return str(e)[:80]


def publish_and_store(evt):
    err = publish_event(evt)
    if err:
        append_outbox(evt)
    return err


def publish_fast(evt):
    try:
        if not STATE.get("connected"):
            return
        client.publish(TOPIC_UP, json.dumps(evt, ensure_ascii=False), qos=0)
    except Exception as e:
        print("[fast publish] failed:", repr(e), flush=True)


def flush_outbox():
    global LAST_OUTBOX_TRY
    if not STATE.get("connected"):
        return
    if not os.path.exists(OUTBOX_PATH):
        return
    with OUTBOX_LOCK:
        try:
            with open(OUTBOX_PATH, encoding="utf-8") as f:
                lines = [ln.strip() for ln in f if ln.strip()]
        except Exception:
            return
        if not lines:
            try:
                os.remove(OUTBOX_PATH)
            except Exception:
                pass
            return
        remaining = []
        sent = 0
        for i, line in enumerate(lines):
            try:
                evt = json.loads(line)
                info = client.publish(TOPIC_UP, json.dumps(evt, ensure_ascii=False), qos=1)
                info.wait_for_publish(timeout=5)
                sent += 1
            except Exception as e:
                remaining.append(line)
                remaining.extend(lines[i + 1:])
                print("[outbox] flush stop:", repr(e), flush=True)
                break
        try:
            if remaining:
                with open(OUTBOX_PATH, "w", encoding="utf-8") as f:
                    for ln in remaining:
                        f.write(ln + "\n")
            else:
                os.remove(OUTBOX_PATH)
        except Exception:
            pass
    LAST_OUTBOX_TRY = time.time()
    if sent:
        print("[outbox] flushed", sent, "events", flush=True)


def build_heartbeat():
    with STATE_LOCK:
        busy = STATE["busy"]
        pending = STATE["pending_count"]
        voice = STATE["voice_enabled"]
    with SCHED_LOCK:
        sched = dict(SCHEDULE)
    return {
        "evt": "heartbeat",
        "deviceId": DEVID,
        "firmware": FW_VERSION,
        "uptimeSec": int(time.time() - START_TIME),
        "busy": busy,
        "checklist": CHECKLIST.get("checklist", ""),
        "taskCount": len(TASKS),
        "schedule": sched,
        "voiceEnabled": voice,
        "pendingAck": pending,
        "ts": now_ms(),
    }


def publish_state():
    with STATE_LOCK:
        last_evt = copy.deepcopy(STATE.get("last_evt"))
        voice = STATE["voice_enabled"]
        pending = STATE["pending_count"]
    with SCHED_LOCK:
        sched = dict(SCHEDULE)
    evt = {
        "evt": "state",
        "deviceId": DEVID,
        "firmware": FW_VERSION,
        "checklist": CHECKLIST.get("checklist", ""),
        "name": CHECKLIST.get("name", ""),
        "tasks": copy.deepcopy(TASKS),
        "schedule": sched,
        "voiceEnabled": voice,
        "pendingAck": pending,
        "lastEvent": last_evt,
        "ts": now_ms(),
    }
    err = publish_and_store(evt)
    if err:
        print("[state] publish failed:", err, flush=True)


def publish_history(limit=80):
    limit = max(1, min(200, int(limit)))
    events = load_recent_records(limit)
    evt = {
        "evt": "history",
        "deviceId": DEVID,
        "firmware": FW_VERSION,
        "count": len(events),
        "events": events,
        "ts": now_ms(),
    }
    err = publish_and_store(evt)
    print("[history] sent", len(events), "records", "err=", err, flush=True)


def publish_checklist_event():
    evt = {
        "evt": "checklist",
        "deviceId": DEVID,
        "firmware": FW_VERSION,
        "checklist": CHECKLIST.get("checklist", ""),
        "name": CHECKLIST.get("name", ""),
        "taskCount": len(TASKS),
        "tasks": copy.deepcopy(TASKS),
        "ts": now_ms(),
    }
    publish_and_store(evt)


def publish_schedule_event():
    with SCHED_LOCK:
        sched = dict(SCHEDULE)
    evt = {
        "evt": "schedule",
        "deviceId": DEVID,
        "firmware": FW_VERSION,
        "enabled": bool(sched["enabled"]),
        "intervalSec": int(sched["intervalSec"]),
        "ts": now_ms(),
    }
    publish_and_store(evt)


def publish_config_event():
    evt = {
        "evt": "config",
        "deviceId": DEVID,
        "firmware": FW_VERSION,
        "voiceEnabled": bool(STATE.get("voice_enabled", True)),
        "ts": now_ms(),
    }
    publish_and_store(evt)


# ---------------------------------------------------------------------------
# TTS voice feedback
# ---------------------------------------------------------------------------

def request_speech(text):
    global SPEECH_PENDING
    if not STATE.get("voice_enabled", True):
        return
    text = one_line(text, 140)
    if not text:
        return
    with SPEECH_LOCK:
        SPEECH_PENDING = text
    SPEECH_EVENT.set()


def speech_thread():
    global SPEECH_PENDING
    while not STOP.is_set():
        if not SPEECH_EVENT.wait(0.5):
            continue
        SPEECH_EVENT.clear()
        with SPEECH_LOCK:
            text = SPEECH_PENDING
            SPEECH_PENDING = None
        if not text:
            continue
        try:
            if MAP_APP not in sys.path:
                sys.path.insert(0, MAP_APP)
            from map_demos.config import credentials
            from map_demos.speech import synthesize_wav
            cred = credentials()
            synthesize_wav(cred.api_key, text, TTS_PATH, signer=cred.signer)
            subprocess.run(["aplay", "-q", "-D", "plughw:0,1", TTS_PATH],
                           timeout=35, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            print("[tts] played:", text[:80], flush=True)
        except Exception as e:
            print("[tts] failed:", repr(e)[:200], flush=True)


def check_voice_text(evt):
    name = evt.get("taskName") or evt.get("taskId") or "巡检"
    level = evt.get("level")
    if level == "normal":
        return "%s，正常。" % name
    if level == "alert":
        return "告警。%s，%s" % (name, one_line(evt.get("note", ""), 50))
    return "%s，待复核。" % name


# ---------------------------------------------------------------------------
# Workers
# ---------------------------------------------------------------------------

def inspect_worker(source, task, speak=True, session_id=""):
    try:
        evt = scan_once(task, session_id=session_id)
    except Exception as e:
        print("inspect failed:", repr(e), flush=True)
        update_state(busy=False, busy_label="", progress="",
                     last_error="巡检失败: " + str(e)[:90],
                     last_time=time.strftime("%H:%M:%S"))
        return
    evt["source"] = source
    pub_err = publish_and_store(evt)
    append_history(evt)
    pending = count_pending_ack()
    update_state(busy=False, busy_label="", progress="", last_evt=evt,
                 last_source=source, last_error="", last_time=time.strftime("%H:%M:%S"),
                 publish_error=pub_err, pending_count=pending)
    print("[3] result:", evt["verdict"], evt["level"], evt["note"], flush=True)
    if speak:
        request_speech(check_voice_text(evt))


def inspect_all_worker(source, session_id):
    tasks = list(TASKS)
    total = 0
    counts = {"normal": 0, "review": 0, "alert": 0, "unknown": 0}
    started = time.time()
    for idx, task in enumerate(tasks):
        if STOP.is_set():
            break
        with STATE_LOCK:
            STATE["busy_label"] = "全检 %d/%d · %s" % (idx + 1, len(tasks), task.get("name", ""))
            STATE["progress"] = "%d/%d" % (idx + 1, len(tasks))
            STATE["version"] += 1
        try:
            evt = scan_once(task, session_id=session_id)
        except Exception as e:
            evt = {
                "evt": "check", "deviceId": DEVID, "firmware": FW_VERSION,
                "checklist": CHECKLIST.get("checklist", ""),
                "taskId": task.get("id", ""), "taskName": task.get("name", ""),
                "obj": task.get("obj", ""), "level": "review", "verdict": "unknown",
                "ocr": "", "fields": {}, "expected": task.get("expected", ""),
                "note": "执行异常：" + one_line(str(e), 120), "model_kind": "error",
                "sessionId": session_id, "duration_ms": 0, "ts": now_ms(),
            }
        evt["source"] = source
        pub_err = publish_and_store(evt)
        append_history(evt)
        total += 1
        lv = evt.get("level", "review")
        if lv in counts:
            counts[lv] += 1
        if evt.get("verdict") == "unknown":
            counts["unknown"] += 1
        update_state(last_evt=evt, last_source=source, last_time=time.strftime("%H:%M:%S"),
                     publish_error=pub_err, pending_count=count_pending_ack())
        print("[patrol] %d/%d %s -> %s/%s" % (idx + 1, len(tasks), task.get("id"),
                                              evt.get("verdict"), evt.get("level")), flush=True)
    duration = int((time.time() - started) * 1000)
    note = ("全检完成：共 %d 项，正常 %d，待复核 %d，告警 %d，不确定 %d，耗时 %.1f 秒。"
            % (total, counts["normal"], counts["review"], counts["alert"], counts["unknown"],
               duration / 1000.0))
    patrol = {
        "evt": "patrol", "deviceId": DEVID, "firmware": FW_VERSION,
        "sessionId": session_id, "checklist": CHECKLIST.get("checklist", ""),
        "total": total, "normal": counts["normal"], "review": counts["review"],
        "alert": counts["alert"], "unknown": counts["unknown"],
        "duration_ms": duration, "note": note, "ts": now_ms(), "source": source,
    }
    pub_err = publish_and_store(patrol)
    append_history(patrol)
    update_state(busy=False, busy_label="", progress="", last_evt=patrol,
                 last_source=source, last_error="", last_time=time.strftime("%H:%M:%S"),
                 publish_error=pub_err, pending_count=count_pending_ack())
    request_speech("全检完成。共%d项，正常%d项，待复核%d项，告警%d项。"
                   % (total, counts["normal"], counts["review"], counts["alert"]))


def ask_worker(source, question):
    started = time.time()
    try:
        take_photo()
        prompt = ("你是 DriveNexus 现场多模态助手。请根据图片，用简洁中文回答用户问题。"
                  "看不清或图片中没有依据时如实说明，不要臆造。\n用户问题：" + question +
                  "\n只输出回答正文，不要Markdown，不要额外解释。")
        answer = call_vlm(prompt, kind="vlm").strip()
        if not answer:
            raise RuntimeError("empty answer")
        evt = {
            "evt": "qa", "deviceId": DEVID, "firmware": FW_VERSION,
            "question": question, "answer": answer, "source": source,
            "duration_ms": int((time.time() - started) * 1000), "ts": now_ms(),
        }
        pub_err = publish_and_store(evt)
        append_history(evt)
        update_state(busy=False, busy_label="", progress="", last_evt=evt,
                     last_source=source, last_error="", last_time=time.strftime("%H:%M:%S"),
                     publish_error=pub_err)
        print("[qa] answer:", one_line(answer, 160), flush=True)
    except Exception as e:
        print("ask failed:", repr(e), flush=True)
        update_state(busy=False, busy_label="", progress="",
                     last_error="拍照问答失败: " + str(e)[:90],
                     last_time=time.strftime("%H:%M:%S"))


def make_summary():
    events = load_history()
    total = len(events)
    n = sum(1 for e in events if e.get("level") == "normal")
    a = sum(1 for e in events if e.get("level") == "alert")
    r = sum(1 for e in events if e.get("level") == "review")
    u = sum(1 for e in events if e.get("verdict") == "unknown")
    pending = count_pending_ack()
    if total == 0:
        note = "本班次尚无巡检记录。"
    else:
        last = events[-1]
        note = ("共巡检 %d 项：正常 %d，待复核 %d，告警 %d，不确定 %d；待处置 %d 项。最近一次：%s / %s / %s。"
                % (total, n, r, a, u, pending,
                   last.get("taskName", "-"),
                   last.get("verdict", "-"),
                   one_line(last.get("note", ""), 60)))
    return {
        "evt": "summary", "deviceId": DEVID, "firmware": FW_VERSION,
        "checklist": CHECKLIST.get("checklist", ""),
        "total": total, "normal": n, "review": r, "alert": a, "unknown": u,
        "pendingAck": pending, "note": note, "summary": note, "ts": now_ms(),
    }


def summary_worker(source):
    try:
        evt = make_summary()
    except Exception as e:
        print("summary failed:", repr(e), flush=True)
        update_state(busy=False, busy_label="", last_error="小结失败: " + str(e)[:90],
                     last_time=time.strftime("%H:%M:%S"))
        return
    evt["source"] = source
    pub_err = publish_and_store(evt)
    update_state(busy=False, busy_label="", progress="", last_evt=evt,
                 last_source=source, last_error="", last_time=time.strftime("%H:%M:%S"),
                 publish_error=pub_err)
    if evt.get("total", 0) > 0:
        request_speech("班次小结。共%d项，正常%d项，待复核%d项，告警%d项。"
                       % (evt["total"], evt["normal"], evt["review"], evt["alert"]))


def trigger_inspect(source, task):
    with STATE_LOCK:
        if STATE["busy"]:
            print("[ui] busy, ignore trigger from", source, flush=True)
            return False
        STATE["busy"] = True
        STATE["busy_label"] = task.get("name", "")
        STATE["progress"] = ""
        STATE["last_error"] = ""
        STATE["publish_error"] = ""
        STATE["version"] += 1
    print("[trigger]", source, task.get("id"), task.get("name"), flush=True)
    threading.Thread(target=inspect_worker,
                     args=(source, dict(task), True, "S%d" % int(time.time())),
                     daemon=True).start()
    return True


def trigger_inspect_all(source):
    with STATE_LOCK:
        if STATE["busy"]:
            print("[ui] busy, ignore inspectAll from", source, flush=True)
            return False
        STATE["busy"] = True
        STATE["busy_label"] = "全检准备"
        STATE["progress"] = "0/%d" % len(TASKS)
        STATE["last_error"] = ""
        STATE["publish_error"] = ""
        STATE["version"] += 1
    print("[trigger]", source, "inspectAll", flush=True)
    threading.Thread(target=inspect_all_worker,
                     args=(source, "S%d" % int(time.time())), daemon=True).start()
    return True


def trigger_ask(source, question):
    question = one_line(question, 200)
    if not question:
        return False
    with STATE_LOCK:
        if STATE["busy"]:
            print("[ui] busy, ignore ask from", source, flush=True)
            return False
        STATE["busy"] = True
        STATE["busy_label"] = "拍照问答"
        STATE["progress"] = ""
        STATE["last_error"] = ""
        STATE["publish_error"] = ""
        STATE["version"] += 1
    print("[trigger]", source, "ask:", question, flush=True)
    threading.Thread(target=ask_worker, args=(source, question), daemon=True).start()
    return True


def trigger_summary(source):
    with STATE_LOCK:
        if STATE["busy"]:
            print("[ui] busy, ignore summary from", source, flush=True)
            return False
        STATE["busy"] = True
        STATE["busy_label"] = "班次巡检小结"
        STATE["progress"] = ""
        STATE["last_error"] = ""
        STATE["publish_error"] = ""
        STATE["version"] += 1
    print("[trigger]", source, "summary", flush=True)
    threading.Thread(target=summary_worker, args=(source,), daemon=True).start()
    return True


# ---------------------------------------------------------------------------
# Downlink command handlers (main thread)
# ---------------------------------------------------------------------------

def handle_set_checklist(cmd):
    try:
        clean = save_checklist(cmd.get("setChecklist"))
        with STATE_LOCK:
            STATE["task_idx"] = 0
            STATE["last_error"] = ""
            STATE["version"] += 1
        publish_checklist_event()
        print("[downlink] setChecklist ok:", clean["checklist"], len(clean["tasks"]), flush=True)
    except Exception as e:
        print("[downlink] setChecklist failed:", repr(e), flush=True)
        update_state(last_error="下发清单失败: " + str(e)[:80])


def handle_set_schedule(cmd):
    global NEXT_PATROL_AT
    payload = cmd.get("setSchedule")
    if not isinstance(payload, dict):
        payload = {}
    with SCHED_LOCK:
        if "enabled" in payload:
            SCHEDULE["enabled"] = bool(payload.get("enabled"))
        if "intervalSec" in payload:
            try:
                SCHEDULE["intervalSec"] = max(15, min(3600, int(payload.get("intervalSec"))))
            except Exception:
                pass
        save_schedule(dict(SCHEDULE))
        sched = dict(SCHEDULE)
    NEXT_PATROL_AT = (time.time() + sched["intervalSec"]) if sched["enabled"] else 0.0
    update_state(schedule_enabled=sched["enabled"], schedule_interval=sched["intervalSec"])
    publish_schedule_event()
    print("[downlink] setSchedule", sched, flush=True)


def handle_set_voice(cmd):
    payload = cmd.get("setVoice")
    enabled = bool(payload.get("enabled")) if isinstance(payload, dict) else bool(payload)
    cfg = {"voice": enabled}
    save_config(cfg)
    update_state(voice_enabled=enabled)
    publish_config_event()
    print("[downlink] setVoice", enabled, flush=True)


def handle_ack(cmd):
    try:
        event_ts = int(float(cmd.get("eventTs", 0)))
    except Exception:
        event_ts = 0
    task_id = str(cmd.get("taskId", ""))
    if event_ts <= 0 or not task_id:
        print("[downlink] bad ack", cmd, flush=True)
        return
    disposition = one_line(cmd.get("disposition", "") or "已确认处置", 160)
    operator = one_line(cmd.get("operator", "") or "Qt 上位机", 60)
    key = event_key(event_ts, task_id)
    ack_rec = {
        "evt": "ack", "deviceId": DEVID, "firmware": FW_VERSION,
        "taskId": task_id, "eventTs": event_ts, "disposition": disposition,
        "operator": operator, "ts": now_ms(),
    }
    with ACK_LOCK:
        ACKS[key] = {"disposition": disposition, "operator": operator,
                     "ackTs": ack_rec["ts"], "eventTs": event_ts, "taskId": task_id}
        snapshot = dict(ACKS)
    try:
        atomic_write_json(ACKS_PATH, snapshot)
    except Exception as e:
        print("[acks] save failed:", repr(e), flush=True)
    append_history(ack_rec)
    pending = count_pending_ack()
    ack_rec["pendingAck"] = pending
    err = publish_and_store(ack_rec)
    update_state(pending_count=pending, publish_error=err)
    print("[downlink] ack", key, disposition, "pending=", pending, flush=True)
    request_speech("已确认处置。")


def on_connect(c, userdata, flags, rc, *args):
    print("[mqtt] connected rc=", rc, flush=True)
    ok = (str(rc).lower() == "success") or (rc == 0)
    if ok:
        c.subscribe(TOPIC_DOWN, qos=1)
        print("[mqtt] subscribed", TOPIC_DOWN, flush=True)
        update_state(connected=True)
    else:
        update_state(connected=False)


def on_disconnect(c, userdata, *args):
    print("[mqtt] disconnected", flush=True)
    update_state(connected=False)


def on_message(c, userdata, msg):
    DOWN_Q.put((msg.topic, msg.payload))


client.on_connect = on_connect
client.on_disconnect = on_disconnect
client.on_message = on_message


# ---------------------------------------------------------------------------
# Touchscreen UI
# ---------------------------------------------------------------------------

def init_ui():
    global screen, touch, canvas, W, H, BTN_Y, BTN_H
    init_colors()
    image.load_font("zh", FONT, size=22)
    image.set_default_font("zh")
    last = None
    for attempt in range(8):
        try:
            screen = display.Display()
            break
        except RuntimeError as e:
            last = e
            time.sleep(0.8)
    if screen is None:
        raise last or RuntimeError("display init failed")
    touch = touchscreen.TouchScreen()
    W, H = screen.width(), screen.height()
    BTN_H = 88
    BTN_Y = H - 118
    canvas = image.Image(W, H, bg=BG)
    print("[ui] display ready", W, "x", H, flush=True)


def text_w(text, scale):
    try:
        return int(image.string_size(text, scale=scale).width())
    except Exception:
        return int(len(text) * 14 * scale)


def fit_text(text, max_width, scale):
    s = one_line(text, 400)
    if text_w(s, scale) <= max_width:
        return s
    while len(s) > 1 and text_w(s + "…", scale) > max_width:
        s = s[:-1]
    return s + "…"


def draw_centered(c, text, y, color, scale):
    w = text_w(text, scale)
    c.draw_string(max(8, (W - w) // 2), y, text, color, scale=scale)


WRAP_CACHE = {}


def wrap_text(text, max_width, scale, max_lines=4):
    key = (text, max_width, scale, max_lines)
    if key in WRAP_CACHE:
        return WRAP_CACHE[key]
    lines = []
    cur = ""
    for ch in str(text).replace("\r", " ").replace("\n", " "):
        trial = cur + ch
        if text_w(trial, scale) > max_width and cur:
            lines.append(cur)
            cur = ch
        else:
            cur = trial
    if cur:
        lines.append(cur)
    if len(lines) > max_lines:
        lines = lines[:max_lines]
        lines[-1] = lines[-1][:-1] + "…"
    WRAP_CACHE[key] = lines
    return lines


def draw_badge(c, x, y, text, color, w=92, h=30, scale=0.54):
    c.draw_rect(x, y, w, h, color, thickness=-1)
    tw = text_w(text, scale)
    c.draw_string(x + max(2, (w - tw) // 2), y + 5, text, BG, scale=scale)


def close_preview_camera():
    global PREVIEW_CAM
    with PREVIEW_LOCK:
        cam = PREVIEW_CAM
        PREVIEW_CAM = None
    if cam is not None:
        try:
            cam.close()
        except Exception as e:
            print("[ui] preview close failed:", repr(e), flush=True)


def draw_preview_overlay(c, task_idx, connected):
    """Draw title bar and bottom buttons on a live camera frame or canvas."""
    task_idx = max(0, min(task_idx, len(TASKS) - 1))
    task = TASKS[task_idx] if TASKS else {}
    # top bar
    c.draw_rect(0, 0, W, 40, BG, thickness=-1)
    c.draw_rect(0, 40, W, 1, ACCENT, thickness=-1)
    title = "实时画面 · [%d/%d] %s" % (
        task_idx + 1, len(TASKS), task.get("name", ""))
    c.draw_string(12, 6, fit_text(title, W - 120, 0.52), FG, scale=0.52)
    status_txt = "在线" if connected else "离线"
    tw = text_w(status_txt, 0.40)
    c.draw_circle(W - 18 - tw - 10, 12, 4, GREEN if connected else AMBER, thickness=-1)
    c.draw_string(W - 14 - tw, 5, status_txt, SUBTEXT, scale=0.40)
    # bottom bar
    c.draw_rect(0, H - 74, W, 74, BG, thickness=-1)
    c.draw_rect(0, H - 74, W, 1, ACCENT, thickness=-1)
    btn_y = H - 66
    btn_h = 58
    btn_w = 197
    for bx, label, col in (
        (16, "返回任务", SECOND),
        (221, "切换任务", MUTED),
        (426, "拍照巡检", ACCENT),
    ):
        c.draw_rect(bx, btn_y, btn_w, btn_h, col, thickness=-1)
        tw = text_w(label, 0.82)
        c.draw_string(bx + (btn_w - tw) // 2, btn_y + 12, label, FG, scale=0.82)


def paint_preview_error(err, task_idx, connected):
    if screen is None:
        return
    c = canvas
    c.draw_rect(0, 0, W, H, BG, thickness=-1)
    draw_preview_overlay(c, task_idx, connected)
    draw_centered(c, "摄像头预览不可用", H // 2 - 36, RED, 0.86)
    lines = wrap_text(err, W - 80, 0.54, 3)
    y = H // 2 + 8
    for line in lines:
        draw_centered(c, line, y, SUBTEXT, 0.54)
        y += 24
    screen.show(c)


def show_live_preview(task_idx, connected):
    global PREVIEW_CAM
    try:
        with PREVIEW_LOCK:
            if PREVIEW_CAM is None:
                cam = camera.Camera(PREVIEW_WIDTH, PREVIEW_HEIGHT)
                if PREVIEW_WARMUP_FRAMES > 0 and hasattr(cam, "skip_frames"):
                    cam.skip_frames(PREVIEW_WARMUP_FRAMES)
                PREVIEW_CAM = cam
                print("[ui] preview camera opened %dx%d" % (PREVIEW_WIDTH, PREVIEW_HEIGHT), flush=True)
            img = PREVIEW_CAM.read()
    except Exception as e:
        close_preview_camera()
        print("[ui] preview failed:", repr(e), flush=True)
        return False, str(e)
    draw_preview_overlay(img, task_idx, connected)
    screen.show(img)
    return True, ""


def paint(snap):
    if screen is None or not TASKS:
        return
    (_, connected, busy, busy_label, task_idx, evt, source, err, last_time,
     pub_err, pending_count, progress, voice_enabled, sched_enabled,
     sched_interval) = snap
    task_idx = max(0, min(task_idx, len(TASKS) - 1))
    task = TASKS[task_idx]
    c = canvas
    c.draw_rect(0, 0, W, H, BG, thickness=-1)

    # header
    c.draw_string(16, 6, "PineCAM 现场终端 v2", FG, scale=0.74)
    status_text = "MQTT 在线" if connected else "MQTT 连接中"
    stw = text_w(status_text, 0.46)
    sx = W - 16 - stw
    c.draw_circle(max(11, sx - 12), 21, 5, GREEN if connected else AMBER, thickness=-1)
    c.draw_string(sx, 10, status_text, FG if connected else SUBTEXT, scale=0.46)

    sub_left = "清单 %s · 待处置 %d" % (CHECKLIST.get("checklist", "-"), pending_count)
    c.draw_string(16, 30, fit_text(sub_left, 310, 0.42), RED if pending_count > 0 else SUBTEXT, scale=0.42)
    sched_txt = ("定时 %ds" % sched_interval) if sched_enabled else "手动"
    sub_right = "%s · 语音%s" % (sched_txt, "开" if voice_enabled else "关")
    srw = text_w(sub_right, 0.42)
    c.draw_string(W - 16 - srw, 30, sub_right, SUBTEXT, scale=0.42)
    c.draw_rect(16, 44, W - 32, 1, BORDER, thickness=-1)

    # task selector with arrows
    c.draw_rect(16, 48, W - 32, 56, CARD, thickness=-1)
    c.draw_rect(16, 48, W - 32, 56, BORDER if busy else ACCENT, thickness=1)
    for ax, mark in ((16, "<"), (W - 64, ">")):
        c.draw_rect(ax, 48, 48, 56, MUTED if busy else BORDER, thickness=-1)
        mw = text_w(mark, 0.92)
        c.draw_string(ax + (48 - mw) // 2, 59, mark, FG if not busy else SUBTEXT, scale=0.92)
    c.draw_string(72, 52, "巡检任务 [%d/%d] · 点按箭头切换" % (task_idx + 1, len(TASKS)),
                  SUBTEXT, scale=0.40)
    c.draw_string(72, 70, fit_text(task.get("name", ""), W - 220, 0.66), FG, scale=0.66)
    objtxt = str(task.get("obj", ""))
    ow = text_w(objtxt, 0.42)
    c.draw_string(W - 72 - ow, 76, objtxt, SUBTEXT, scale=0.42)

    # result card
    card_y = 110
    card_h = BTN_Y - 12 - card_y
    border = RED if (pending_count > 0 and not busy) else (ACCENT if busy else BORDER)
    c.draw_rect(16, card_y, W - 32, card_h, CARD, thickness=-1)
    c.draw_rect(16, card_y, W - 32, card_h, border, thickness=1)

    evt_type = str(evt.get("evt", "")) if isinstance(evt, dict) else ""
    evt_is_check = evt_type == "check"
    evt_is_summary = evt_type == "summary" or evt_type == "patrol"
    evt_is_qa = evt_type == "qa"

    if busy:
        header = "正在执行 · " + busy_label
    elif evt_is_summary:
        header = ("全检完成" if evt_type == "patrol" else "班次巡检小结") + \
                 " · 清单 %s" % evt.get("checklist", CHECKLIST.get("checklist", "-"))
    elif evt_is_check:
        if evt.get("taskId") == task.get("id"):
            header = "最近巡检结果 · %s %s" % (source, last_time)
        else:
            header = "任务待检 · 最近结果属于 %s" % evt.get("taskName", "其他任务")
    elif evt_is_qa:
        header = "拍照问答 · 来源 %s %s" % (source, last_time)
    else:
        header = "待检要求 · 清单 %s" % CHECKLIST.get("checklist", "-")
    c.draw_string(28, card_y + 8, fit_text(header, W - 170, 0.48), SUBTEXT, scale=0.48)
    if pending_count > 0:
        ptext = "待处置 %d" % pending_count
        pw = max(70, text_w(ptext, 0.44) + 16)
        c.draw_rect(W - 28 - pw, card_y + 6, pw, 24, RED, thickness=-1)
        c.draw_string(W - 28 - pw + 8, card_y + 10, ptext, BG, scale=0.44)
    elif not connected:
        c.draw_string(W - 112, card_y + 10, "连接中", AMBER, scale=0.44)
    else:
        c.draw_string(W - 92, card_y + 10, "在线", GREEN, scale=0.44)

    if busy:
        draw_centered(c, "正在拍照并调用模型…", card_y + 62, ACCENT, 0.9)
        draw_centered(c, busy_label, card_y + 118, FG, 0.66)
        if progress:
            draw_centered(c, "进度 " + progress, card_y + 166, SUBTEXT, 0.62)
    elif evt_is_summary:
        total = int(evt.get("total") or 0)
        n = int(evt.get("normal") or 0)
        r = int(evt.get("review") or 0)
        a = int(evt.get("alert") or 0)
        parts = [("总计", total, FG), ("正常", n, GREEN), ("待复核", r, AMBER), ("告警", a, RED)]
        x = 28
        for label, val, col in parts:
            c.draw_rect(x, card_y + 40, 132, 32, MUTED, thickness=-1)
            txt = "%s %s" % (label, val)
            c.draw_string(x + (132 - text_w(txt, 0.53)) // 2, card_y + 46, txt, col, scale=0.53)
            x += 140
        lines = wrap_text(evt.get("note") or evt.get("summary") or "", W - 60, 0.64, 4)
        y = card_y + 86
        for line in lines:
            c.draw_string(28, y, line, FG, scale=0.64)
            y += 28
    elif evt_is_check and evt.get("taskId") == task.get("id"):
        level = str(evt.get("level", "review")).lower()
        label, color = LEVEL_MAP.get(level, ("待复核", AMBER))
        draw_badge(c, 28, card_y + 42, label, color, 92, 30, 0.54)
        verdict = str(evt.get("verdict", "review")).lower()
        vlabel, vcolor = VERDICT_MAP.get(verdict, ("需关注", AMBER))
        draw_badge(c, 128, card_y + 42, vlabel, vcolor, 96, 30, 0.52)
        ts = evt.get("ts", 0) or 0
        tstr = time.strftime("%H:%M:%S", time.localtime(ts / 1000.0)) if ts else ""
        if tstr:
            tw = text_w(tstr, 0.46)
            c.draw_string(W - 28 - tw, card_y + 48, tstr, SUBTEXT, scale=0.46)
        ack_note = "已处置" if evt.get("acked") else "待处置"
        c.draw_string(238, card_y + 49, ack_note, GREEN if evt.get("acked") else AMBER, scale=0.44)
        lines = wrap_text(evt.get("note") or "", W - 60, 0.66, 3)
        y = card_y + 86
        for line in lines:
            c.draw_string(28, y, line, FG, scale=0.66)
            y += 28
        extra = ""
        if evt.get("ocr"):
            extra = "OCR: " + evt.get("ocr")
        elif evt.get("fields", {}).get("observed"):
            extra = "观察: " + str(evt["fields"]["observed"])
        if extra:
            c.draw_string(28, card_y + card_h - 28, fit_text(extra, W - 56, 0.44), SUBTEXT, scale=0.44)
        if pub_err:
            c.draw_string(28, card_y + card_h - 52, fit_text("MQTT 上报失败，已入待发队列", W - 56, 0.42),
                          RED, scale=0.42)
    elif evt_is_qa:
        q = "问：" + str(evt.get("question", ""))
        c.draw_string(28, card_y + 44, fit_text(q, W - 56, 0.58), ACCENT, scale=0.58)
        lines = wrap_text(evt.get("answer", ""), W - 60, 0.62, 5)
        y = card_y + 82
        for line in lines:
            c.draw_string(28, y, line, FG, scale=0.62)
            y += 27
    else:
        if err:
            draw_centered(c, "执行失败", card_y + 36, RED, 0.86)
            lines = wrap_text(err, W - 70, 0.6, 4)
            y = card_y + 84
            for line in lines:
                draw_centered(c, line, y, SUBTEXT, 0.6)
                y += 26
        else:
            goal = task.get("goal", "")
            if evt_is_check:
                goal = "%s\n%s" % (task.get("goal", ""), "上次「%s」结果为 %s / %s，可重新巡检。"
                                   % (evt.get("taskName", "-"), evt.get("verdict", "-"), evt.get("level", "-")))
            lines = wrap_text(goal, W - 60, 0.66, 5)
            y = card_y + 44
            for line in lines:
                c.draw_string(28, y, line, FG, scale=0.66)
                y += 28
            exp = task.get("expected", "")
            if exp:
                c.draw_string(28, card_y + card_h - 28, fit_text("基线: " + exp, W - 56, 0.44),
                              SUBTEXT, scale=0.44)

    # bottom buttons: single inspect / inspect all / live preview / return to launcher
    btn_w = 146
    btn_h = BTN_H
    left_color = MUTED if busy else ACCENT
    right_color = MUTED if busy else SECOND
    preview_color = MUTED if busy else SECOND
    for bx, col in ((16, left_color), (170, right_color),
                    (324, preview_color), (478, SECOND)):
        c.draw_rect(bx, BTN_Y, btn_w, btn_h, col, thickness=-1)
    ltxt = "单项巡检" if not busy else "巡检中…"
    rtxt = "全检全部" if not busy else "请稍候…"
    ptxt = "实时预览"
    ttxt = "返回主页"
    c.draw_string(16 + (btn_w - text_w(ltxt, 0.82)) // 2, BTN_Y + 28, ltxt, FG, scale=0.82)
    c.draw_string(170 + (btn_w - text_w(rtxt, 0.82)) // 2, BTN_Y + 28, rtxt, FG, scale=0.82)
    c.draw_string(324 + (btn_w - text_w(ptxt, 0.82)) // 2, BTN_Y + 28, ptxt, FG, scale=0.82)
    c.draw_string(478 + (btn_w - text_w(ttxt, 0.82)) // 2, BTN_Y + 28, ttxt, FG, scale=0.82)
    screen.show(c)


# ---------------------------------------------------------------------------
# Main loop
# ---------------------------------------------------------------------------

SIM_TAP = "--simulate-tap" in sys.argv
START_TIME = time.time()


def main():
    global screen, touch, task_idx, NEXT_PATROL_AT
    load_checklist()
    cfg = load_config()
    with STATE_LOCK:
        STATE["voice_enabled"] = cfg["voice"]
    with SCHED_LOCK:
        SCHEDULE.update(load_schedule())
        sched = dict(SCHEDULE)
    with STATE_LOCK:
        STATE["schedule_enabled"] = bool(sched["enabled"])
        STATE["schedule_interval"] = int(sched["intervalSec"])
    global ACKS
    ACKS = load_acks()
    update_state(pending_count=count_pending_ack())
    task_idx = 0
    update_state(task_idx=0)
    load_last_event()

    try:
        init_ui()
    except Exception as e:
        print("[ui] display unavailable, headless mode:", repr(e), flush=True)
        if screen is not None:
            try:
                screen.close()
            except Exception:
                pass
        screen = None
        touch = None

    threading.Thread(target=speech_thread, daemon=True).start()

    if sched["enabled"]:
        NEXT_PATROL_AT = time.time() + max(5, min(int(sched["intervalSec"]), 15))

    client.reconnect_delay_set(min_delay=1, max_delay=5)
    client.connect_async(BROKER, PORT, 60)
    client.loop_start()
    print("[mqtt] waiting for commands on", TOPIC_DOWN, "fw", FW_VERSION, flush=True)

    last_snap = None
    preview_mode = True
    preview_err = ""
    preview_retry_at = 0.0
    last_preview_sig = None
    was_pressed = False
    sim_done = False
    start_t = time.time()
    was_connected = False
    last_hb = 0.0
    try:
        while not STOP.is_set():
            try:
                while True:
                    topic, payload = DOWN_Q.get_nowait()
                    print("[5] downlink:", topic, payload.decode("utf-8", "replace"), flush=True)
                    try:
                        cmd = json.loads(payload.decode())
                    except Exception as e:
                        print("bad json:", e, flush=True)
                        continue
                    if not isinstance(cmd, dict):
                        continue
                    if cmd.get("ack") or cmd.get("ackAlert"):
                        handle_ack(cmd)
                        continue
                    if cmd.get("setChecklist") is not None:
                        handle_set_checklist(cmd)
                        continue
                    if cmd.get("setSchedule") is not None:
                        handle_set_schedule(cmd)
                        continue
                    if cmd.get("setVoice") is not None:
                        handle_set_voice(cmd)
                        continue
                    if cmd.get("getState"):
                        publish_state()
                        continue
                    if cmd.get("syncHistory"):
                        publish_history(cmd.get("limit", 80))
                        continue
                    if cmd.get("inspectAll"):
                        trigger_inspect_all("Qt 上位机")
                        continue
                    if cmd.get("ask") is not None:
                        trigger_ask("Qt 上位机", str(cmd.get("ask", "")))
                        continue
                    if cmd.get("summary"):
                        trigger_summary("Qt 上位机")
                        continue
                    tid = cmd.get("setTask") or cmd.get("taskId") or cmd.get("obj")
                    if tid and not cmd.get("captureNow"):
                        idx = None
                        for i, t in enumerate(TASKS):
                            if t.get("id") == str(tid):
                                idx = i
                                break
                        if idx is not None:
                            task_idx = idx
                            update_state(task_idx=task_idx)
                            print("[downlink] set task", tid, flush=True)
                        else:
                            print("[downlink] unknown task", tid, flush=True)
                        continue
                    if cmd.get("captureNow"):
                        if tid:
                            idx = None
                            for i, t in enumerate(TASKS):
                                if t.get("id") == str(tid):
                                    idx = i
                                    break
                            if idx is not None:
                                task_idx = idx
                                update_state(task_idx=task_idx)
                            else:
                                print("[downlink] unknown taskId", tid, "use current",
                                      TASKS[task_idx].get("id"), flush=True)
                        trigger_inspect("Qt 上位机", TASKS[task_idx])
            except queue.Empty:
                pass

            # MQTT connection transitions / heartbeat / outbox
            with STATE_LOCK:
                connected = bool(STATE["connected"])
            if connected and not was_connected:
                was_connected = True
                print("[mqtt] online -> publish state + flush outbox", flush=True)
                publish_state()
                flush_outbox()
                last_hb = time.time()
            elif not connected:
                was_connected = False
            if connected and time.time() - last_hb >= 10.0:
                publish_fast(build_heartbeat())
                last_hb = time.time()
                if time.time() - LAST_OUTBOX_TRY >= 5.0 and os.path.exists(OUTBOX_PATH):
                    flush_outbox()

            # scheduled patrol
            with SCHED_LOCK:
                sched_enabled = bool(SCHEDULE["enabled"])
                sched_interval = int(SCHEDULE["intervalSec"])
            if sched_enabled and time.time() >= NEXT_PATROL_AT:
                NEXT_PATROL_AT = time.time() + max(15, sched_interval)
                with STATE_LOCK:
                    busy_now = STATE["busy"]
                if not busy_now:
                    print("[schedule] trigger full patrol", flush=True)
                    trigger_inspect_all("定时巡检")

            if touch is not None:
                try:
                    x, y, pressed = touch.read()
                except Exception as e:
                    print("[ui] touch read failed:", repr(e), flush=True)
                    x, y, pressed = 0, 0, 0
                if pressed and not was_pressed:
                    print("[ui] tap x=%s y=%s" % (x, y), flush=True)
                    with STATE_LOCK:
                        bz = STATE["busy"]
                    if preview_mode:
                        if 414 <= y <= 472 and 16 <= x <= 213:
                            preview_mode = False
                            close_preview_camera()
                            last_snap = None
                            print("[ui] preview -> task ui", flush=True)
                        elif 414 <= y <= 472 and 221 <= x <= 418:
                            if not bz:
                                task_idx = (task_idx + 1) % len(TASKS)
                                update_state(task_idx=task_idx, last_error="", publish_error="")
                                print("[ui] preview task ->", TASKS[task_idx].get("id"), flush=True)
                        elif 414 <= y <= 472 and 426 <= x <= 623:
                            if not bz:
                                preview_mode = False
                                close_preview_camera()
                                last_snap = None
                                print("[ui] preview capture ->", TASKS[task_idx].get("id"), flush=True)
                                trigger_inspect("屏幕触摸", TASKS[task_idx])
                    elif 48 <= y <= 104 and 16 <= x <= 64:
                        if not bz:
                            task_idx = (task_idx - 1) % len(TASKS)
                            update_state(task_idx=task_idx, last_error="", publish_error="")
                            print("[ui] task ->", TASKS[task_idx].get("id"), flush=True)
                    elif 48 <= y <= 104 and W - 64 <= x <= W - 16:
                        if not bz:
                            task_idx = (task_idx + 1) % len(TASKS)
                            update_state(task_idx=task_idx, last_error="", publish_error="")
                            print("[ui] task ->", TASKS[task_idx].get("id"), flush=True)
                    elif BTN_Y <= y <= BTN_Y + BTN_H and 16 <= x <= 162:
                        trigger_inspect("屏幕触摸", TASKS[task_idx])
                    elif BTN_Y <= y <= BTN_Y + BTN_H and 170 <= x <= 316:
                        trigger_inspect_all("屏幕触摸")
                    elif BTN_Y <= y <= BTN_Y + BTN_H and 324 <= x <= 470:
                        if not bz:
                            preview_mode = True
                            preview_err = ""
                            preview_retry_at = 0.0
                            last_snap = None
                            print("[ui] preview mode on", flush=True)
                    elif BTN_Y <= y <= BTN_Y + BTN_H and 478 <= x <= 624:
                        print("[ui] return to launcher", flush=True)
                        STOP.set()
                    was_pressed = True
                elif not pressed:
                    was_pressed = False

            if SIM_TAP and not sim_done and time.time() - start_t > 2.5:
                sim_done = True
                print("[ui] simulate tap", flush=True)
                trigger_inspect_all("屏幕触摸")

            with STATE_LOCK:
                snap = (
                    STATE["version"], STATE["connected"], STATE["busy"],
                    STATE["busy_label"], STATE["task_idx"], STATE["last_evt"],
                    STATE["last_source"], STATE["last_error"], STATE["last_time"],
                    STATE["publish_error"], STATE["pending_count"], STATE["progress"],
                    STATE["voice_enabled"], STATE["schedule_enabled"],
                    STATE["schedule_interval"],
                )
                busy_snap = bool(STATE["busy"])
            if preview_mode and busy_snap:
                preview_mode = False
                close_preview_camera()
                last_snap = None
                print("[ui] preview off while busy", flush=True)
            if screen is not None and preview_mode and not busy_snap:
                now = time.time()
                if now >= preview_retry_at:
                    ok, perr = show_live_preview(task_idx, connected)
                    if ok:
                        preview_err = ""
                    else:
                        preview_err = perr
                        preview_retry_at = now + 2.0
                if preview_err:
                    sig = (task_idx, connected, preview_err)
                    if sig != last_preview_sig:
                        try:
                            paint_preview_error(preview_err, task_idx, connected)
                        except Exception as e:
                            print("[ui] preview error paint failed:", repr(e), flush=True)
                        last_preview_sig = sig
                else:
                    last_preview_sig = None
                last_snap = None
            elif screen is not None and snap != last_snap:
                try:
                    paint(snap)
                except Exception as e:
                    print("[ui] paint failed:", repr(e), flush=True)
                last_snap = snap
            time.sleep(0.04)
    finally:
        STOP.set()
        close_preview_camera()
        try:
            client.loop_stop()
            client.disconnect()
        except Exception:
            pass
        if touch is not None:
            try:
                touch.close()
            except Exception:
                pass
        if screen is not None:
            try:
                screen.close()
            except Exception:
                pass
        print("[ui] exited", flush=True)


if __name__ == "__main__":
    main()