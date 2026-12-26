#!/usr/bin/env python3
"""Fixed board reference profiles for PineCAM single-board visual verification.

This module only does deterministic work that can be tested without hardware:
- load and validate boards/boards.json;
- match OCR text to a board ID by the profile's identity keywords;
- expose normalized ROI/checkpoint metadata for later capture + alignment.

It does NOT claim to align a live photo to the reference image or to inspect a
ROI. Those steps need a real capture and will be added after the camera is
online and the capture conditions are fixed.
"""

import json
import re


BOARD_DIR = "/root/pinecam_boards"
BOARDS_JSON = BOARD_DIR + "/boards.json"


def load_profiles(path=BOARDS_JSON):
    with open(path, "r", encoding="utf-8") as f:
        data = json.load(f)
    errs = validate_profiles(data)
    if errs:
        raise ValueError("invalid board profiles: " + "; ".join(errs))
    return data


def validate_profiles(data):
    errs = []
    if not isinstance(data, dict):
        return ["root must be an object"]
    boards = data.get("boards")
    if not isinstance(boards, list) or not boards:
        return ["boards must be a non-empty list"]
    seen_boards = set()
    for bi, board in enumerate(boards):
        if not isinstance(board, dict):
            errs.append("board[%d] is not an object" % bi)
            continue
        bid = board.get("id")
        if not bid:
            errs.append("board[%d] missing id" % bi)
        elif bid in seen_boards:
            errs.append("duplicate board id: " + str(bid))
        seen_boards.add(bid)
        ident = board.get("identity")
        if not isinstance(ident, dict):
            errs.append("%s: missing identity" % bid)
        else:
            kws = ident.get("keywords")
            if not isinstance(kws, list) or not kws:
                errs.append("%s: identity.keywords empty" % bid)
            kind = ident.get("kind")
            if kind not in ("ocr_any", "ocr_all"):
                errs.append("%s: unknown identity.kind %r" % (bid, kind))
            rois = ident.get("roi")
            if isinstance(rois, list) and rois and isinstance(rois[0], list):
                roi_list = rois
            elif isinstance(rois, list) and len(rois) == 4:
                roi_list = [rois]
            else:
                roi_list = []
                errs.append("%s: identity.roi invalid" % bid)
            for r in roi_list:
                if not _valid_roi(r):
                    errs.append("%s: identity.roi out of range %r" % (bid, r))
        cps = board.get("checkpoints")
        if not isinstance(cps, list) or not cps:
            errs.append("%s: checkpoints empty" % bid)
            continue
        seen_cp = set()
        for ci, cp in enumerate(cps):
            if not isinstance(cp, dict):
                errs.append("%s: checkpoint[%d] not object" % (bid, ci))
                continue
            cid = cp.get("id")
            if not cid:
                errs.append("%s: checkpoint[%d] missing id" % (bid, ci))
            elif cid in seen_cp:
                errs.append("%s: duplicate checkpoint id %s" % (bid, cid))
            seen_cp.add(cid)
            if cp.get("kind") not in ("ocr", "led", "presence"):
                errs.append("%s/%s: bad kind %r" % (bid, cid, cp.get("kind")))
            if not _valid_roi(cp.get("roi")):
                errs.append("%s/%s: roi out of range %r" % (bid, cid, cp.get("roi")))
    return errs


def _valid_roi(r):
    if not isinstance(r, list) or len(r) != 4:
        return False
    try:
        x0, y0, x1, y1 = [float(x) for x in r]
    except Exception:
        return False
    return 0.0 <= x0 < x1 <= 1.0 and 0.0 <= y0 < y1 <= 1.0


def normalize_ocr(text):
    """Case-fold and drop whitespace/hyphens so OCR line breaks don't break keyword hits."""
    s = str(text or "").upper()
    s = re.sub(r"[\s\-_]+", "", s)
    return s


def match_boards(ocr_text, profiles):
    """Return candidate boards sorted by keyword match count (descending).

    Each candidate: {"id", "score", "hits", "required"}; only boards that satisfy
    their identity rule are returned.
    """
    text = normalize_ocr(ocr_text)
    if not text:
        return []
    boards = profiles.get("boards", []) if isinstance(profiles, dict) else []
    out = []
    for board in boards:
        ident = board.get("identity") or {}
        kws = [str(k) for k in (ident.get("keywords") or [])]
        hits = [k for k in kws if normalize_ocr(k) and normalize_ocr(k) in text]
        kind = ident.get("kind", "ocr_any")
        if kind == "ocr_all":
            required = int(ident.get("min_matches", len(kws)))
            if len(hits) < required:
                continue
        elif not hits:
            continue
        out.append({
            "id": board.get("id", ""),
            "name": board.get("name", ""),
            "score": len(hits),
            "hits": hits,
            "required": 1 if kind == "ocr_any" else int(ident.get("min_matches", len(kws))),
        })
    out.sort(key=lambda x: (-x["score"], x["id"]))
    return out


def identify_board(ocr_text, profiles):
    """Return a single board id only when the top match is unique.

    Ties or empty results return None and the caller must ask the operator to
    choose the board on screen; never let the VLM guess a board id.
    """
    cands = match_boards(ocr_text, profiles)
    if not cands:
        return None
    if len(cands) > 1 and cands[0]["score"] == cands[1]["score"]:
        return None
    return cands[0]["id"]


def get_board(board_id, profiles):
    for board in profiles.get("boards", []):
        if board.get("id") == board_id:
            return board
    return None


def checkpoints_by_id(board, limit_to_kinds=None):
    out = []
    for cp in board.get("checkpoints", []):
        if limit_to_kinds and cp.get("kind") not in limit_to_kinds:
            continue
        out.append(cp)
    return out


if __name__ == "__main__":
    import argparse

    ap = argparse.ArgumentParser(description="Validate or identify with PineCAM board profiles")
    ap.add_argument("--boards", default="boards/boards.json")
    ap.add_argument("--ocr", default="", help="OCR text to identify against the profiles")
    args = ap.parse_args()
    prof = load_profiles(args.boards)
    print("boards=%d checkpoints=%d" % (
        len(prof["boards"]), sum(len(b.get("checkpoints", [])) for b in prof["boards"])))
    if args.ocr:
        print(json.dumps(match_boards(args.ocr, prof), ensure_ascii=False))
        print("identified:", identify_board(args.ocr, prof))