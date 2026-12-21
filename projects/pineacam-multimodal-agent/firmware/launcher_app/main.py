#!/usr/bin/env python3
"""Launcher entry for PineCAM inspection agent."""
import os

AGENT = "/root/pinecam_agent.py"
if not os.path.exists(AGENT):
    raise SystemExit("PineCAM agent not found: " + AGENT)

os.execv("/usr/local/bin/python3", ["/usr/local/bin/python3", "-u", AGENT])