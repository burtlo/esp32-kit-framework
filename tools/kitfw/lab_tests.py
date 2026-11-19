"""Run each lab's own host tests (labs/<lab>/tests/test_*.py).

    kit lab test <lab>        one lab
    kit test                  every lab, after the kit and tool tests
"""
from __future__ import annotations

import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def lab_folders(name: str = "") -> list[Path]:
    from kitfw import lab as kit_lab
    labs = kit_lab.discover()
    if name:
        return [kit_lab.get(name).folder]
    return [lab.folder for lab in labs.values()]


def main(argv: list[str]) -> int:
    name = argv[0] if argv else ""
    suite = unittest.TestSuite()
    for folder in lab_folders(name):
        tests = folder / "tests"
        if tests.is_dir():
            suite.addTests(unittest.defaultTestLoader.discover(str(tests), top_level_dir=str(tests)))
    result = unittest.TextTestRunner(verbosity=1).run(suite)
    return 0 if result.wasSuccessful() else 1
