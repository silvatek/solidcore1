#!/usr/bin/env python3
"""Packaged-game launch script. No Unreal. Run: python -m unittest tools/play_test.py"""

from __future__ import annotations

import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PLAY_BAT = ROOT / "tools" / "play.bat"


class PlayBatTests(unittest.TestCase):
    def setUp(self) -> None:
        self.bat = PLAY_BAT.read_text(encoding="utf-8")

    def test_starts_the_proxy_then_the_packaged_game(self) -> None:
        proxy_at = self.bat.find("call :FindSquadProxy")
        start_at = self.bat.find("Start-Process")
        launch_at = self.bat.find('"%GAME%"', start_at)
        kill_at = self.bat.find("taskkill /PID %PROXY_PID%")
        self.assertGreater(start_at, proxy_at)
        self.assertGreater(launch_at, start_at)
        self.assertGreater(kill_at, launch_at)
        self.assertIn("Saved\\Packaged\\Windows\\SolidCore1.exe", self.bat)

    def test_does_not_take_the_editor_lock(self) -> None:
        self.assertNotIn("ue_lock.py", self.bat)
        self.assertNotIn("ue.lock", self.bat)
        self.assertNotIn("acquire", self.bat)

    def test_passes_arguments_to_the_packaged_game(self) -> None:
        launch_at = self.bat.find('"%GAME%" %*')
        self.assertGreater(launch_at, self.bat.find("Start-Process"))
        self.assertIn("tools\\play.bat [game arguments]", self.bat)
        self.assertIn("-Autoplay=Playshot", self.bat)


if __name__ == "__main__":
    unittest.main()
