#!/usr/bin/env python3
"""PineCAM 本地规则层单测：不依赖松果 CAM 硬件与 MaixPy。"""

import importlib.util
import json
import sys
import types
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def _load_agent():
    maix = types.ModuleType("maix")
    for sub in ("camera", "display", "image", "touchscreen"):
        mod = types.ModuleType("maix." + sub)
        setattr(maix, sub, mod)
        sys.modules["maix." + sub] = mod
    sys.modules["maix"] = maix

    paho = types.ModuleType("paho")
    paho.__path__ = []
    mqtt_pkg = types.ModuleType("paho.mqtt")
    mqtt_pkg.__path__ = []
    client_mod = types.ModuleType("paho.mqtt.client")

    class CallbackAPIVersion:
        VERSION2 = 2

    class Client:
        def __init__(self, *args, **kwargs):
            pass

    client_mod.CallbackAPIVersion = CallbackAPIVersion
    client_mod.Client = Client
    sys.modules["paho"] = paho
    sys.modules["paho.mqtt"] = mqtt_pkg
    sys.modules["paho.mqtt.client"] = client_mod

    spec = importlib.util.spec_from_file_location(
        "pinecam_agent", str(ROOT / "firmware" / "pinecam_agent.py")
    )
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


agent = _load_agent()


class ParseModelJsonTests(unittest.TestCase):
    def test_malformed_quoted_keys_from_real_meter_log(self):
        raw = (
            '{"target_visible":false,"observed":"屏幕因过亮呈现为白色，内容不可见",'
            '"reading":"无可见数值或文字","unit":"无","ocr":"过曝的白色背景",'
            '"abnormal_signs:[],"confidence:0.0}'
        )
        parsed = agent.parse_model_json(raw)
        self.assertIsNotNone(parsed)
        self.assertFalse(parsed["target_visible"])
        self.assertEqual(parsed["reading"], "无可见数值或文字")
        self.assertEqual(parsed["abnormal_signs"], [])
        self.assertEqual(parsed["confidence"], 0.0)

    def test_malformed_quoted_value_with_extra_quote_from_real_board_log(self):
        raw = (
            '{"target_visible":false,"observed":"一块电子电路板，上面有各种电子元件如电阻、电容和摄像头模块",'
            '"reading":"","unit":"","ocr":"STM2F103 V9.2","abnormal_signs:[]","confidence:0.0}'
        )
        parsed = agent.parse_model_json(raw)
        self.assertIsNotNone(parsed)
        self.assertFalse(parsed["target_visible"])
        self.assertEqual(parsed["ocr"], "STM2F103 V9.2")
        self.assertEqual(parsed["abnormal_signs"], [])
        self.assertEqual(parsed["confidence"], 0.0)

    def test_markdown_fence_and_preface(self):
        raw = '巡检结果如下：\n```json\n{"target_visible": true, "observed": "ok"}\n```'
        parsed = agent.parse_model_json(raw)
        self.assertEqual(parsed, {"target_visible": True, "observed": "ok"})

    def test_bare_keys_and_trailing_comma(self):
        raw = '{target_visible: true, observed: "板卡正常", abnormal_signs: [],}'
        parsed = agent.parse_model_json(raw)
        self.assertEqual(parsed, {
            "target_visible": True,
            "observed": "板卡正常",
            "abnormal_signs": [],
        })

    def test_invalid_json_returns_none(self):
        self.assertIsNone(agent.parse_model_json('{"target_visible": false, "observed": "broken'))


class JudgeTests(unittest.TestCase):
    def _task(self, **overrides):
        raw = {
            "id": "board",
            "name": "开发板/设备外观巡检",
            "obj": "device",
            "rule": "visual",
            "goal": "检查板卡",
            "expected": "设备外观正常",
        }
        raw.update(overrides)
        return agent.normalize_task(raw)

    def test_meter_malformed_log_becomes_unknown_after_repair(self):
        raw = (
            '{"target_visible":false,"observed":"屏幕因过亮呈现为白色，内容不可见",'
            '"reading":"无可见数值或文字","unit":"无","ocr":"过曝的白色背景",'
            '"abnormal_signs:[],"confidence:0.0}'
        )
        task = self._task(id="meter", name="屏幕/仪表读数记录", obj="meter", rule="meter")
        parsed = agent.parse_model_json(raw)
        res = agent.judge(task, parsed, raw)
        self.assertEqual(res["verdict"], "unknown")
        self.assertEqual(res["level"], "review")
        self.assertEqual(res["fields"]["reading"], "无可见数值或文字")
        self.assertEqual(res["fields"]["confidence"], 0.0)

    def test_meter_placeholder_reading_rejected_even_if_target_visible(self):
        task = self._task(id="meter", name="屏幕/仪表读数记录", obj="meter", rule="meter")
        parsed = {"target_visible": True, "reading": "无可见数值或文字", "confidence": 0.8}
        res = agent.judge(task, parsed, json.dumps(parsed, ensure_ascii=False))
        self.assertEqual(res["verdict"], "unknown")
        self.assertEqual(res["level"], "review")

    def test_meter_threshold(self):
        task = self._task(id="meter", name="读数", obj="meter", rule="meter", min=10, max=20)
        ok = agent.judge(task, {"target_visible": True, "reading": "15.2 V"}, "")
        hi = agent.judge(task, {"target_visible": True, "reading": "25 V"}, "")
        self.assertEqual((ok["verdict"], ok["level"]), ("match", "normal"))
        self.assertEqual((hi["verdict"], hi["level"]), ("review", "alert"))

    def test_board_rejects_laptop_observed_as_device(self):
        parsed = {
            "target_visible": True,
            "observed": "一台亮屏笔记本电脑，屏幕发出强光，键盘区域可见",
            "abnormal_signs": [],
            "confidence": 0.92,
        }
        res = agent.judge(self._task(), parsed, json.dumps(parsed, ensure_ascii=False))
        self.assertEqual(res["verdict"], "unknown")
        self.assertEqual(res["level"], "review")
        self.assertIn("非目标对象", res["note"])

    def test_port_rejects_laptop_without_real_wiring(self):
        task = self._task(id="port", name="接口与线束巡检", obj="port", rule="visual")
        parsed = {
            "target_visible": True,
            "observed": "开阔区域显示一个打开的笔记本电脑，可见部分键盘和屏幕底部；背景模糊，未见明显其他接口或线缆",
            "abnormal_signs": [],
            "confidence": 0.87,
        }
        res = agent.judge(task, parsed, json.dumps(parsed, ensure_ascii=False))
        self.assertEqual((res["verdict"], res["level"]), ("unknown", "review"))
        self.assertIn("非目标对象", res["note"])

    def test_board_accepts_pcb(self):
        parsed = {
            "target_visible": True,
            "observed": "一块绿色PCB开发板，芯片和排针完好，接口连接牢固",
            "abnormal_signs": [],
            "confidence": 0.86,
        }
        res = agent.judge(self._task(), parsed, json.dumps(parsed, ensure_ascii=False))
        self.assertEqual((res["verdict"], res["level"]), ("match", "normal"))
        self.assertEqual(res["fields"]["confidence"], 0.86)

    def test_board_ignores_camera_quality_signs_but_keeps_hardware_defects(self):
        task = self._task()
        clean = agent.judge(task, {
            "target_visible": True,
            "observed": "蓝色 STM32F103 开发板，板载显示屏与排针",
            "abnormal_signs": ["无异常", "光照过曝忽略"],
            "confidence": 0.8,
        }, "")
        defect = agent.judge(task, {
            "target_visible": True,
            "observed": "蓝色 STM32F103 开发板",
            "abnormal_signs": ["画面过曝，但可见电容烧焦"],
            "confidence": 0.8,
        }, "")
        self.assertEqual((clean["verdict"], clean["level"]), ("match", "normal"))
        self.assertEqual(clean["fields"]["abnormal_signs"], [])
        self.assertEqual((defect["verdict"], defect["level"]), ("review", "alert"))
        self.assertEqual(defect["fields"]["abnormal_signs"], ["画面过曝，但可见电容烧焦"])

    def test_board_target_not_visible(self):
        parsed = {"target_visible": False, "observed": "只看到桌面和纸张"}
        res = agent.judge(self._task(), parsed, "")
        self.assertEqual((res["verdict"], res["level"]), ("unknown", "review"))

    def test_board_low_confidence_review(self):
        parsed = {
            "target_visible": True,
            "observed": "一块PCB开发板",
            "abnormal_signs": [],
            "confidence": 0.2,
        }
        res = agent.judge(self._task(), parsed, "")
        self.assertEqual((res["verdict"], res["level"]), ("unknown", "review"))
        self.assertIn("置信度过低", res["note"])

    def test_parse_failure_is_unknown_with_excerpt(self):
        res = agent.judge(self._task(), None, '{"broken": ')
        self.assertEqual((res["verdict"], res["level"]), ("unknown", "review"))
        self.assertIn("raw_excerpt", res["fields"])

    def test_lamp_green_on_and_green_off(self):
        task = self._task(id="lamp", name="指示灯", obj="lamp", rule="lamp")
        on = agent.judge(task, {
            "target_visible": True,
            "lamps": [{"color": "green", "state": "on"}],
            "observed": "绿色指示灯常亮",
        }, "")
        off = agent.judge(task, {
            "target_visible": True,
            "lamps": [{"color": "green", "state": "off"}],
            "observed": "绿色灯位未点亮",
        }, "")
        red = agent.judge(task, {
            "target_visible": True,
            "lamps": [{"color": "red", "state": "on"}],
            "observed": "红色告警灯亮",
        }, "")
        self.assertEqual((on["verdict"], on["level"]), ("match", "normal"))
        self.assertEqual((off["verdict"], off["level"]), ("review", "review"))
        self.assertEqual((red["verdict"], red["level"]), ("review", "alert"))

    def test_lamp_green_on_even_if_target_visible_false_but_lamps_listed(self):
        task = self._task(id="lamp", name="指示灯", obj="lamp", rule="lamp")
        res = agent.judge(task, {
            "target_visible": False,
            "observed": "电路板上可见一个绿色微弱的指示灯和一个发光显示的小型屏幕",
            "lamps": [{"color": "green", "state": "on"}],
        }, "")
        self.assertEqual((res["verdict"], res["level"]), ("match", "normal"))

    def test_scan_once_handles_malformed_meter_response(self):
        raw = (
            '{"target_visible":false,"observed":"屏幕因过亮呈现为白色，内容不可见",'
            '"reading":"无可见数值或文字","unit":"无","ocr":"过曝的白色背景",'
            '"abnormal_signs:[],"confidence:0.0}'
        )
        task = self._task(id="meter", name="屏幕/仪表读数记录", obj="meter", rule="meter")
        orig_photo, orig_vlm = agent.take_photo, agent.call_vlm
        agent.take_photo = lambda: b"fake-jpeg"
        agent.call_vlm = lambda prompt, kind="vlm": raw
        try:
            evt = agent.scan_once(task, "S-TEST")
        finally:
            agent.take_photo, agent.call_vlm = orig_photo, orig_vlm
        self.assertEqual(evt["firmware"], "2.0.3")
        self.assertEqual((evt["verdict"], evt["level"]), ("unknown", "review"))
        self.assertEqual(evt["fields"]["reading"], "无可见数值或文字")
        self.assertEqual(evt["fields"]["confidence"], 0.0)

    def test_label_keyword_match_and_empty(self):
        task = self._task(
            id="label", name="标识 OCR", obj="label", rule="label",
            expected_keywords=["DriveNexus", "MaixCAM", "V9.2"],
        )
        hit = agent.judge(task, {"target_visible": True}, "DriveNexus Zynq 7020", "DriveNexus Zynq 7020")
        board_hit = agent.judge(task, {"target_visible": True}, "STM12F103 V9.2", "STM12F103 V9.2")
        miss = agent.judge(task, {"target_visible": True}, "STM32F407", "STM32F407")
        empty = agent.judge(task, {"target_visible": False}, "", "")
        self.assertEqual((hit["verdict"], hit["level"]), ("match", "normal"))
        self.assertEqual((board_hit["verdict"], board_hit["level"]), ("match", "normal"))
        self.assertEqual((miss["verdict"], miss["level"]), ("review", "review"))
        self.assertEqual((empty["verdict"], empty["level"]), ("unknown", "review"))

    def test_scan_once_label_falls_back_to_vlm_when_ocr_empty(self):
        task = self._task(
            id="label", name="标识 OCR", obj="label", rule="label",
            expected_keywords=["V9.2"],
        )
        calls = []
        orig_photo, orig_vlm = agent.take_photo, agent.call_vlm
        agent.take_photo = lambda: b"fake-jpeg"
        def fake_call(prompt, kind="vlm"):
            calls.append(kind)
            if kind == "ocr":
                return "![image]()"
            return '{"ocr":"STM12F103 V9.2","observed":"丝印可见"}'
        agent.call_vlm = fake_call
        try:
            evt = agent.scan_once(task, "S-TEST")
        finally:
            agent.take_photo, agent.call_vlm = orig_photo, orig_vlm
        self.assertEqual(calls, ["ocr", "vlm"])
        self.assertEqual((evt["verdict"], evt["level"]), ("match", "normal"))
        self.assertEqual(evt["ocr"], "STM12F103 V9.2")


if __name__ == "__main__":
    unittest.main(verbosity=2)