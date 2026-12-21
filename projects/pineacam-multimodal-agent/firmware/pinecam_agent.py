#!/usr/bin/env python3
"""PineCAM field inspection agent: checklist-driven inspection + MQTT + touchscreen UI."""

import base64
import json
import queue
import re
import signal
import subprocess
import sys
import threading
import time

from maix import camera, display, image, touchscreen
import paho.mqtt.client as mqtt

BROKER = "broker.emqx.io"
PORT = 1883
DEVID = "maixcam2-943c"
TOPIC_UP = "PINECAM/UPLoad/" + DEVID
TOPIC_DOWN = "PINECAM/DownLoad/" + DEVID
SHOT = "/root/shot.jpg"
VLM = "/root/pinecam_vlm.py"
CHECKLIST_PATH = "/root/pinecam_checklist.json"
EVENTS_PATH = "/root/pinecam_events.jsonl"
FONT = "/maixapp/share/font/SourceHanSansCN-Regular.otf"

DOWN_Q = queue.Queue()
STOP = threading.Event()
STATE_LOCK = threading.Lock()
TASKS = []
CHECKLIST = {}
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
}

screen = None
touch = None
canvas = None
W, H = 640, 480
BTN_Y = 372

BG = None
CARD = None
BORDER = None
FG = None
SUBTEXT = None
ACCENT = None
GREEN = None
AMBER = None
RED = None
MUTED = None
GRAY = None
LEVEL_MAP = {}
VERDICT_MAP = {}

ALERT_WORDS = [
    "冒烟", "烧焦", "烧毁", "焦糊", "起火", "火花", "漏电", "裸露", "破损",
    "断裂", "脱落", "松脱", "故障", "报警", "smoke", "burn", "spark", "damage",
    "broken", "loose", "leak",
]


def handle_signal(signum, frame):
    STOP.set()


signal.signal(signal.SIGTERM, handle_signal)
signal.signal(signal.SIGINT, handle_signal)


def update_state(**kw):
    with STATE_LOCK:
        STATE.update(kw)
        STATE["version"] += 1


def init_colors():
    global BG, CARD, BORDER, FG, SUBTEXT, ACCENT, GREEN, AMBER, RED, MUTED, GRAY
    global LEVEL_MAP, VERDICT_MAP
    BG = image.Color.from_rgb(13, 18, 29)
    CARD = image.Color.from_rgb(24, 33, 48)
    BORDER = image.Color.from_rgb(45, 60, 80)
    FG = image.Color.from_rgb(244, 249, 255)
    SUBTEXT = image.Color.from_rgb(148, 163, 184)
    ACCENT = image.Color.from_rgb(41, 174, 152)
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


def load_checklist():
    global CHECKLIST, TASKS
    try:
        with open(CHECKLIST_PATH, encoding="utf-8") as f:
            data = json.load(f)
        tasks = [t for t in data.get("tasks", [])
                 if isinstance(t, dict) and t.get("id") and t.get("name")]
        if not tasks:
            raise ValueError("checklist has no tasks")
        CHECKLIST = data
        TASKS = tasks
        print("[checklist] loaded", CHECKLIST.get("checklist"), "tasks=", len(TASKS), flush=True)
    except Exception as e:
        print("[checklist] load failed:", repr(e), flush=True)
        CHECKLIST = {"checklist": "bench-v1", "name": "DriveNexus 台架现场巡检清单"}
        TASKS = [{
            "id": "panel",
            "name": "电控面板检查",
            "obj": "panel",
            "goal": "检查电控面板外观、指示灯与接线状态。",
            "expected": "未见明显异常",
            "rule": "panel",
            "prompt": "请观察图片中的电控面板，只输出JSON：{\"target_visible\":true或false,\"observed\":\"\",\"abnormal_signs\":[],\"ocr\":\"\"}。",
        }]


def load_last_event():
    try:
        with open(EVENTS_PATH, encoding="utf-8") as f:
            lines = [ln for ln in f if ln.strip()]
        if not lines:
            return
        evt = json.loads(lines[-1])
        if isinstance(evt, dict):
            ts = evt.get("ts", 0) or 0
            tstr = time.strftime("%H:%M:%S", time.localtime(ts / 1000.0)) if ts else ""
            update_state(last_evt=evt, last_source=evt.get("source", ""), last_time=tstr)
    except FileNotFoundError:
        pass
    except Exception as e:
        print("[events] load last failed:", repr(e), flush=True)


def append_history(evt):
    try:
        with open(EVENTS_PATH, "a", encoding="utf-8") as f:
            f.write(json.dumps(evt, ensure_ascii=False) + "\n")
    except Exception as e:
        print("[events] append failed:", repr(e), flush=True)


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
    cam = camera.Camera(640, 480)
    img = cam.read()
    cam.close()
    jpeg = img.to_jpeg(90).to_bytes()
    with open(SHOT, "wb") as f:
        f.write(jpeg)
    print("[1] photo", len(jpeg), "bytes ->", SHOT, flush=True)
    return jpeg


def parse_model_json(text):
    if not isinstance(text, str):
        return None
    s = text.strip()
    if s.startswith("```"):
        lines = s.splitlines()
        if lines and lines[0].strip().startswith("```"):
            lines = lines[1:]
        if lines and lines[-1].strip().startswith("```"):
            lines = lines[:-1]
        s = "\n".join(lines).strip()
    try:
        v = json.loads(s)
        if isinstance(v, dict):
            return v
    except Exception:
        pass
    i = s.find("{")
    j = s.rfind("}")
    if i >= 0 and j > i:
        try:
            v = json.loads(s[i:j + 1])
            if isinstance(v, dict):
                return v
        except Exception:
            pass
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


NO_SIGN_RE = re.compile(r"^(无|没有|未见|未发现|未观察到|normal|none|n/a)", re.I)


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
        out.append(s)
    return out


def has_alert_word(s):
    low = str(s).lower()
    return any(w.lower() in low for w in ALERT_WORDS)


def one_line(s, limit=140):
    return re.sub(r"\s+", " ", str(s or "")).strip()[:limit]


def judge(task, parsed, raw_text, ocr_text=""):
    rule = task.get("rule", "panel")
    task_name = task.get("name", "")
    if parsed is None:
        return {
            "verdict": "unknown",
            "level": "review",
            "ocr": ocr_text[:800],
            "fields": {},
            "note": "模型未返回结构化结果，需人工复核：" + one_line(raw_text, 160),
        }
    tvis = as_bool(parsed.get("target_visible")) if "target_visible" in parsed else None
    observed = one_line(parsed.get("observed") or parsed.get("summary") or "", 180)
    signs = clean_signs(parsed.get("abnormal_signs"))
    fields = {"observed": observed, "abnormal_signs": signs}

    if rule == "label":
        text = (ocr_text or str(parsed.get("ocr") or "")).strip()
        text = re.sub(r"!\[[^\]]*\]\([^)]*\)", "", text).strip()
        if text in ("[image]", "image"):
            text = ""
        fields["ocr_text"] = text[:1200]
        kws = [str(k) for k in (task.get("expected_keywords") or [])]
        fields["expected_keywords"] = kws
        if not text:
            return {"verdict": "unknown", "level": "review", "ocr": "",
                    "fields": fields, "note": "未识别到铭牌或丝印文字，需人工复核。"}
        low = text.lower()
        if kws:
            hits = [k for k in kws if k.lower() in low]
            if hits:
                return {"verdict": "match", "level": "normal", "ocr": text[:800],
                        "fields": fields,
                        "note": "铭牌/丝印 OCR 命中清单关键词（%s）：%s" % ("、".join(hits), one_line(text, 80))}
            return {"verdict": "review", "level": "review", "ocr": text[:800],
                    "fields": fields,
                    "note": "铭牌/丝印 OCR 未命中清单关键词（%s）：%s" % ("、".join(kws), one_line(text, 80))}
        return {"verdict": "review", "level": "review", "ocr": text[:800],
                "fields": fields, "note": "已提取铭牌文字，未配置关键词基线，需人工复核：" + one_line(text, 80)}

    if rule == "lamp":
        lamps = parsed.get("lamps")
        if not isinstance(lamps, list):
            lamps = []
        fields["lamps"] = lamps
        if tvis is False:
            return {"verdict": "unknown", "level": "review", "ocr": "",
                    "fields": fields, "note": "未识别到目标对象：指示灯。" + (observed or "")}
        if not lamps:
            return {"verdict": "unknown", "level": "review", "ocr": "",
                    "fields": fields, "note": "未识别到明确的指示灯状态，需人工复核。" + (observed or "")}
        lamp_text = json.dumps(lamps, ensure_ascii=False).lower()
        if ("red" in lamp_text) or ("红" in lamp_text):
            return {"verdict": "review", "level": "alert", "ocr": "",
                    "fields": fields, "note": "发现红色告警指示：" + one_line(observed or lamp_text, 100)}
        if ("amber" in lamp_text) or ("yellow" in lamp_text) or ("黄" in lamp_text):
            return {"verdict": "review", "level": "review", "ocr": "",
                    "fields": fields, "note": "发现黄色/琥珀色指示，需关注：" + one_line(observed or lamp_text, 100)}
        if ("green" in lamp_text) or ("绿" in lamp_text):
            return {"verdict": "match", "level": "normal", "ocr": "",
                    "fields": fields, "note": "指示灯绿色状态正常：" + one_line(observed or lamp_text, 100)}
        return {"verdict": "review", "level": "review", "ocr": "",
                "fields": fields, "note": "指示灯状态不在预期范围：" + one_line(observed or lamp_text, 100)}

    if rule == "meter":
        reading = str(parsed.get("reading") or ocr_text or "").strip()
        fields["reading"] = reading
        if not reading:
            return {"verdict": "unknown", "level": "review", "ocr": ocr_text[:800],
                    "fields": fields, "note": "未读取到明确仪表读数，需人工复核。"}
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

    # default: panel / wire / joint
    if tvis is False:
        return {"verdict": "unknown", "level": "review", "ocr": "",
                "fields": fields, "note": "未识别到目标对象：%s。%s" % (task_name, observed or "")}
    if signs:
        alert = any(has_alert_word(s) for s in signs)
        return {"verdict": "review", "level": "alert" if alert else "review",
                "ocr": str(parsed.get("ocr") or "")[:800], "fields": fields,
                "note": "发现异常迹象：" + "；".join(signs[:3]) + (("。" + observed) if observed else "")}
    if tvis is True:
        return {"verdict": "match", "level": "normal",
                "ocr": str(parsed.get("ocr") or "")[:800], "fields": fields,
                "note": (observed + "；未见明显异常。") if observed else "未见明显异常。"}
    return {"verdict": "unknown", "level": "review",
            "ocr": str(parsed.get("ocr") or "")[:800], "fields": fields,
            "note": "未能确认目标对象状态，需人工复核：" + (observed or one_line(raw_text, 120))}


def inspect(task):
    jpeg = take_photo()
    kind = "ocr" if task.get("use_ocr") else "vlm"
    raw = call_vlm(task.get("prompt", ""), kind=kind)
    if kind == "ocr":
        ocr_text = raw.strip()
        print("[2] ocr:", ocr_text[:160].replace("\n", " "), flush=True)
        parsed = {
            "target_visible": bool(ocr_text),
            "observed": "OCR 提取文字",
            "abnormal_signs": [],
            "ocr": ocr_text,
        }
    else:
        ocr_text = ""
        parsed = parse_model_json(raw)
        print("[2] vlm raw:", one_line(raw, 220), flush=True)
    res = judge(task, parsed, raw, ocr_text)
    evt = {
        "evt": "check",
        "deviceId": DEVID,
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
        "ts": int(time.time() * 1000),
    }
    print("[3] result:", evt["verdict"], evt["level"], evt["note"], flush=True)
    return evt


try:
    client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2)
except AttributeError:
    client = mqtt.Client()


def publish_event(evt):
    try:
        info = client.publish(TOPIC_UP, json.dumps(evt, ensure_ascii=False), qos=1)
        info.wait_for_publish(timeout=10)
        print("[4] published ->", TOPIC_UP, "evt=", evt.get("evt"),
              "task=", evt.get("taskId", ""), "source=", evt.get("source", ""), flush=True)
        print(json.dumps(evt, ensure_ascii=False), flush=True)
        return ""
    except Exception as e:
        print("publish failed:", repr(e), flush=True)
        return str(e)[:80]


def inspect_worker(source, task):
    try:
        evt = inspect(task)
    except Exception as e:
        print("inspect failed:", repr(e), flush=True)
        update_state(busy=False, busy_label="", last_error="巡检失败: " + str(e)[:90],
                     last_time=time.strftime("%H:%M:%S"))
        return
    evt["source"] = source
    pub_err = publish_event(evt)
    append_history(evt)
    update_state(busy=False, busy_label="", last_evt=evt, last_source=source,
                 last_error="", last_time=time.strftime("%H:%M:%S"),
                 publish_error=pub_err)


def make_summary():
    events = load_history()
    total = len(events)
    n = sum(1 for e in events if e.get("level") == "normal")
    a = sum(1 for e in events if e.get("level") == "alert")
    r = sum(1 for e in events if e.get("level") == "review")
    u = sum(1 for e in events if e.get("verdict") == "unknown")
    if total == 0:
        note = "本班次尚无巡检记录。"
    else:
        last = events[-1]
        note = ("共巡检 %d 项：正常 %d，待复核 %d，告警 %d，不确定 %d。最近一次：%s / %s / %s。"
                % (total, n, r, a, u,
                   last.get("taskName", "-"),
                   last.get("verdict", "-"),
                   one_line(last.get("note", ""), 60)))
    return {
        "evt": "summary",
        "deviceId": DEVID,
        "checklist": CHECKLIST.get("checklist", ""),
        "total": total,
        "normal": n,
        "review": r,
        "alert": a,
        "unknown": u,
        "note": note,
        "summary": note,
        "ts": int(time.time() * 1000),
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
    pub_err = publish_event(evt)
    update_state(busy=False, busy_label="", last_evt=evt, last_source=source,
                 last_error="", last_time=time.strftime("%H:%M:%S"),
                 publish_error=pub_err)


def trigger_inspect(source, task):
    with STATE_LOCK:
        if STATE["busy"]:
            print("[ui] busy, ignore trigger from", source, flush=True)
            return False
        STATE["busy"] = True
        STATE["busy_label"] = task.get("name", "")
        STATE["last_error"] = ""
        STATE["publish_error"] = ""
        STATE["version"] += 1
    print("[trigger]", source, task.get("id"), task.get("name"), flush=True)
    threading.Thread(target=inspect_worker, args=(source, task), daemon=True).start()
    return True


def trigger_summary(source):
    with STATE_LOCK:
        if STATE["busy"]:
            print("[ui] busy, ignore summary from", source, flush=True)
            return False
        STATE["busy"] = True
        STATE["busy_label"] = "班次巡检小结"
        STATE["last_error"] = ""
        STATE["publish_error"] = ""
        STATE["version"] += 1
    print("[trigger]", source, "summary", flush=True)
    threading.Thread(target=summary_worker, args=(source,), daemon=True).start()
    return True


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


def init_ui():
    global screen, touch, canvas, W, H, BTN_Y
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
    BTN_Y = H - 108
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


def paint(snap):
    if screen is None:
        return
    _, connected, busy, busy_label, task_idx, evt, source, err, last_time, pub_err = snap
    if not TASKS:
        return
    task = TASKS[task_idx] if 0 <= task_idx < len(TASKS) else TASKS[0]
    c = canvas
    c.draw_rect(0, 0, W, H, BG, thickness=-1)

    c.draw_string(18, 8, "PineCAM 现场巡检", FG, scale=0.78)
    status_text = "MQTT 已连接" if connected else "MQTT 连接中"
    stw = text_w(status_text, 0.5)
    sx = W - 18 - stw
    c.draw_circle(max(12, sx - 13), 24, 5, GREEN if connected else AMBER, thickness=-1)
    c.draw_string(sx, 12, status_text, FG if connected else SUBTEXT, scale=0.5)
    c.draw_rect(16, 42, W - 32, 2, BORDER, thickness=-1)

    # task selector bar (touch to cycle task)
    c.draw_rect(16, 48, W - 32, 56, CARD, thickness=-1)
    c.draw_rect(16, 48, W - 32, 56, BORDER if busy else ACCENT, thickness=1)
    c.draw_string(28, 53, "巡检任务 [%d/%d] · 点按切换" % (task_idx + 1, len(TASKS)), SUBTEXT, scale=0.43)
    c.draw_string(28, 70, task.get("name", ""), FG, scale=0.7)
    objtxt = task.get("obj", "")
    ow = text_w(objtxt, 0.46)
    c.draw_string(W - 28 - ow, 76, objtxt, SUBTEXT, scale=0.46)

    card_y = 110
    card_h = BTN_Y - 14 - card_y
    c.draw_rect(16, card_y, W - 32, card_h, CARD, thickness=-1)
    c.draw_rect(16, card_y, W - 32, card_h, ACCENT if busy else BORDER, thickness=1)

    evt_is_summary = bool(evt and evt.get("evt") == "summary")
    evt_is_check = bool(evt and evt.get("evt") == "check" and evt.get("taskId") == task.get("id"))

    if busy:
        header = "正在执行巡检 · " + busy_label
    elif evt_is_summary:
        header = "班次巡检小结 · 清单 %s" % evt.get("checklist", CHECKLIST.get("checklist", "-"))
    elif evt_is_check:
        header = "最近巡检结果 · 来源 %s %s" % (source, last_time)
    else:
        header = "待检要求 · 清单 %s" % CHECKLIST.get("checklist", "-")
    c.draw_string(28, card_y + 10, fit_text(header, W - 56, 0.5), SUBTEXT, scale=0.5)

    if busy:
        draw_centered(c, "正在拍照并调用模型…", 168, ACCENT, 1.0)
        draw_centered(c, busy_label, 226, SUBTEXT, 0.72)
    elif evt_is_summary:
        total = int(evt.get("total") or 0)
        n = int(evt.get("normal") or 0)
        r = int(evt.get("review") or 0)
        a = int(evt.get("alert") or 0)
        parts = [("总计", total, FG), ("正常", n, GREEN), ("待复核", r, AMBER), ("告警", a, RED)]
        x = 28
        for label, val, col in parts:
            c.draw_rect(x, 150, 132, 34, MUTED, thickness=-1)
            txt = "%s %s" % (label, val)
            c.draw_string(x + (132 - text_w(txt, 0.55)) // 2, 157, txt, col, scale=0.55)
            x += 140
        lines = wrap_text(evt.get("note") or evt.get("summary") or "", W - 60, 0.72, 4)
        y = 202
        for line in lines:
            c.draw_string(28, y, line, FG, scale=0.72)
            y += 31
    elif evt_is_check:
        level = str(evt.get("level", "review")).lower()
        label, color = LEVEL_MAP.get(level, ("待复核", AMBER))
        c.draw_rect(28, 150, 88, 34, color, thickness=-1)
        lw = text_w(label, 0.56)
        c.draw_string(28 + (88 - lw) // 2, 157, label, BG, scale=0.56)
        verdict = str(evt.get("verdict", "review")).lower()
        vlabel, vcolor = VERDICT_MAP.get(verdict, ("需关注", AMBER))
        c.draw_rect(126, 150, 100, 34, vcolor, thickness=-1)
        vw = text_w(vlabel, 0.54)
        c.draw_string(126 + (100 - vw) // 2, 157, vlabel, BG, scale=0.54)
        ts = evt.get("ts", 0) or 0
        tstr = time.strftime("%H:%M:%S", time.localtime(ts / 1000.0)) if ts else ""
        if tstr:
            tw = text_w(tstr, 0.5)
            c.draw_string(W - 28 - tw, 158, tstr, SUBTEXT, scale=0.5)
        lines = wrap_text(evt.get("note") or "", W - 60, 0.74, 4)
        y = 200
        for line in lines:
            c.draw_string(28, y, line, FG, scale=0.74)
            y += 31
        extra = ""
        if evt.get("ocr"):
            extra = "OCR: " + evt.get("ocr")
        elif evt.get("fields", {}).get("observed"):
            extra = "观察: " + str(evt["fields"]["observed"])
        if extra:
            c.draw_string(28, card_y + card_h - 25, fit_text(extra, W - 56, 0.47), SUBTEXT, scale=0.47)
        if pub_err:
            c.draw_string(28, card_y + card_h - 26, fit_text("MQTT 回报失败: " + pub_err, W - 56, 0.47), RED, scale=0.47)
    else:
        if err:
            draw_centered(c, "巡检失败", 146, RED, 0.9)
            lines = wrap_text(err, W - 70, 0.62, 4)
            y = 194
            for line in lines:
                draw_centered(c, line, y, SUBTEXT, 0.62)
                y += 27
        else:
            lines = wrap_text(task.get("goal", ""), W - 60, 0.72, 4)
            y = 152
            for line in lines:
                c.draw_string(28, y, line, FG, scale=0.72)
                y += 31
            exp = task.get("expected", "")
            if exp:
                c.draw_string(28, card_y + card_h - 27,
                              fit_text("基线: " + exp, W - 56, 0.47), SUBTEXT, scale=0.47)

    btn_color = MUTED if busy else ACCENT
    c.draw_rect(20, BTN_Y, W - 40, 80, btn_color, thickness=-1)
    btn_label = "巡检中…" if busy else "立即巡检"
    bw = text_w(btn_label, 1.05)
    c.draw_string(max(0, (W - bw) // 2), BTN_Y + 23, btn_label, FG, scale=1.05)
    screen.show(c)


SIM_TAP = "--simulate-tap" in sys.argv


def main():
    global screen, touch
    load_checklist()
    default_idx = 0
    for i, t in enumerate(TASKS):
        if t.get("id") == "panel":
            default_idx = i
            break
    task_idx = default_idx
    update_state(task_idx=task_idx)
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

    client.reconnect_delay_set(min_delay=1, max_delay=5)
    client.connect_async(BROKER, PORT, 60)
    client.loop_start()
    print("[mqtt] waiting for captureNow on", TOPIC_DOWN, flush=True)

    last_snap = None
    was_pressed = False
    sim_done = False
    start_t = time.time()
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
                                print("[downlink] unknown taskId", tid, "use current", TASKS[task_idx].get("id"), flush=True)
                        trigger_inspect("Qt 上位机", TASKS[task_idx])
            except queue.Empty:
                pass

            if touch is not None:
                try:
                    x, y, pressed = touch.read()
                except Exception as e:
                    print("[ui] touch read failed:", repr(e), flush=True)
                    x, y, pressed = 0, 0, 0
                if pressed and not was_pressed:
                    print("[ui] tap x=%s y=%s" % (x, y), flush=True)
                    if 16 <= x <= W - 16 and 48 <= y <= 104:
                        with STATE_LOCK:
                            bz = STATE["busy"]
                        if bz:
                            print("[ui] busy, ignore task switch", flush=True)
                        else:
                            task_idx = (task_idx + 1) % len(TASKS)
                            update_state(task_idx=task_idx, last_error="", publish_error="")
                            print("[ui] task ->", TASKS[task_idx].get("id"), TASKS[task_idx].get("name"), flush=True)
                    elif 20 <= x <= W - 20 and BTN_Y <= y <= BTN_Y + 80:
                        trigger_inspect("屏幕触摸", TASKS[task_idx])
                    was_pressed = True
                elif not pressed:
                    was_pressed = False

            if SIM_TAP and not sim_done and time.time() - start_t > 2.5:
                sim_done = True
                print("[ui] simulate tap", flush=True)
                trigger_inspect("屏幕触摸", TASKS[task_idx])

            with STATE_LOCK:
                snap = (
                    STATE["version"],
                    STATE["connected"],
                    STATE["busy"],
                    STATE["busy_label"],
                    STATE["task_idx"],
                    STATE["last_evt"],
                    STATE["last_source"],
                    STATE["last_error"],
                    STATE["last_time"],
                    STATE["publish_error"],
                )
            if screen is not None and snap != last_snap:
                try:
                    paint(snap)
                except Exception as e:
                    print("[ui] paint failed:", repr(e), flush=True)
                last_snap = snap
            time.sleep(0.04)
    finally:
        STOP.set()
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