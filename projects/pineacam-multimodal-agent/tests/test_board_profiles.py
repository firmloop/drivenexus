#!/usr/bin/env python3
"""Tests for the fixed board reference profile loader/identity matcher."""

import os
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(ROOT, "firmware"))

import board_profiles as bp  # noqa: E402

BOARDS = os.path.join(ROOT, "boards", "boards.json")


class BoardProfileTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.prof = bp.load_profiles(BOARDS)

    def test_archive_counts(self):
        self.assertEqual(len(self.prof["boards"]), 5)
        self.assertEqual(sum(len(b["checkpoints"]) for b in self.prof["boards"]), 51)

    def test_validate_ok(self):
        self.assertEqual(bp.validate_profiles(self.prof), [])

    def test_identify_f103(self):
        self.assertEqual(bp.identify_board("STM32F103\nV9.2", self.prof), "stm32f103_v92")
        self.assertEqual(bp.identify_board("STM32F103C8T6", self.prof), "stm32f103_v92")

    def test_identify_f407(self):
        self.assertEqual(bp.identify_board("STM32F407ZG V2", self.prof), "stm32f407_v22")

    def test_identify_imx6ull(self):
        self.assertEqual(bp.identify_board("IMX6ULL V2", self.prof), "imx6ull_v2")

    def test_identify_hpm5e3y_requires_two(self):
        self.assertEqual(bp.identify_board("ECAT - IN\nBOOT", self.prof), "hpm5e3y_v11")
        self.assertIsNone(bp.identify_board("ECAT-IN", self.prof))

    def test_identify_rk3506(self):
        self.assertEqual(bp.identify_board("RK3506 V1", self.prof), "rk3506_v1")

    def test_ambiguous_v2_rejected(self):
        # V2 alone hits both F407 and IMX6ULL; must not guess.
        self.assertIsNone(bp.identify_board("V2", self.prof))
        self.assertGreaterEqual(len(bp.match_boards("V2", self.prof)), 2)

    def test_empty_rejected(self):
        self.assertIsNone(bp.identify_board("", self.prof))
        self.assertEqual(bp.match_boards("   ", self.prof), [])

    def test_unknown_text_rejected(self):
        self.assertIsNone(bp.identify_board("hello world", self.prof))

    def test_invalid_roi_caught(self):
        bad = {"boards": [{
            "id": "x",
            "identity": {"kind": "ocr_any", "roi": [0.9, 0.2, 0.1, 0.5], "keywords": ["X"]},
            "checkpoints": [{"id": "a", "kind": "presence", "roi": [-0.1, 0, 0.5, 0.5]}],
        }]}
        errs = bp.validate_profiles(bad)
        self.assertTrue(any("identity.roi" in e for e in errs))
        self.assertTrue(any("roi out of range" in e for e in errs))

    def test_checkpoints_filter(self):
        board = bp.get_board("hpm5e3y_v11", self.prof)
        self.assertIsNotNone(board)
        leds = bp.checkpoints_by_id(board, limit_to_kinds=("led",))
        self.assertEqual(len(leds), 1)


if __name__ == "__main__":
    unittest.main()