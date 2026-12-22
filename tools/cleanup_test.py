#!/usr/bin/env python3
"""Cleanup script tests. No Unreal. Run: python -m unittest tools/cleanup_test.py"""

from __future__ import annotations

import os
import tempfile
import time
import unittest
from pathlib import Path

from tools.cleanup import DEFAULT_DAYS, cleanup, collect_old, cutoff_seconds

ROOT = Path(__file__).resolve().parents[1]
CLEANUP_BAT = ROOT / "tools" / "cleanup.bat"


def write_file(path: Path, age_seconds: float, now: float) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text("item", encoding="utf-8")
    stamp = now - age_seconds
    os.utime(path, (stamp, stamp))


class CleanupTests(unittest.TestCase):
    def setUp(self) -> None:
        self._tmp = tempfile.TemporaryDirectory()
        self.saved = Path(self._tmp.name) / "Saved"
        self.now = time.time()
        self.old = (DEFAULT_DAYS * 24 * 60 * 60) + 60
        self.recent = 60

    def tearDown(self) -> None:
        self._tmp.cleanup()

    def test_default_cutoff_is_a_couple_of_days(self) -> None:
        self.assertEqual(DEFAULT_DAYS, 2)
        cutoff = cutoff_seconds(2, now=1_000_000)
        self.assertEqual(cutoff, 1_000_000 - (2 * 24 * 60 * 60))

    def test_removes_old_playshots_logs_and_gamedata(self) -> None:
        old_shot = self.saved / "Playshots" / "SC1-0001_old.png"
        new_shot = self.saved / "Playshots" / "SC1-0002_new.png"
        old_log = self.saved / "Logs" / "SolidCore1-backup.log"
        new_log = self.saved / "Logs" / "SolidCore1.log"
        old_company = self.saved / "GameData" / "companies" / "old.json"
        new_company = self.saved / "GameData" / "companies" / "new.json"
        old_journal = self.saved / "GameData" / "journals" / "company-a" / "old.json"
        packaged = self.saved / "Packaged" / "Windows" / "SolidCore1.exe"
        write_file(old_shot, self.old, self.now)
        write_file(new_shot, self.recent, self.now)
        write_file(old_log, self.old, self.now)
        write_file(new_log, self.recent, self.now)
        write_file(old_company, self.old, self.now)
        write_file(new_company, self.recent, self.now)
        write_file(old_journal, self.old, self.now)
        write_file(packaged, self.old, self.now)

        files, dirs = cleanup(self.saved, now=self.now)

        self.assertEqual(
            sorted(files),
            sorted([old_shot, old_log, old_company, old_journal]),
        )
        self.assertFalse(old_shot.exists())
        self.assertFalse(old_log.exists())
        self.assertFalse(old_company.exists())
        self.assertFalse(old_journal.exists())
        self.assertTrue(new_shot.exists())
        self.assertTrue(new_log.exists())
        self.assertTrue(new_company.exists())
        self.assertTrue(packaged.exists())
        self.assertIn(self.saved / "GameData" / "journals" / "company-a", dirs)
        self.assertFalse((self.saved / "GameData" / "journals" / "company-a").exists())
        self.assertTrue((self.saved / "GameData" / "companies").is_dir())

    def test_dry_run_leaves_old_files(self) -> None:
        old_shot = self.saved / "Playshots" / "old.png"
        write_file(old_shot, self.old, self.now)
        files, dirs = cleanup(self.saved, now=self.now, dry_run=True)
        self.assertEqual(files, [old_shot])
        self.assertEqual(dirs, [])
        self.assertTrue(old_shot.exists())

    def test_missing_folders_are_fine(self) -> None:
        files, dirs = cleanup(self.saved, now=self.now)
        self.assertEqual(files, [])
        self.assertEqual(dirs, [])

    def test_collect_old_ignores_other_saved_folders(self) -> None:
        crash = self.saved / "Crashes" / "old.dmp"
        write_file(crash, self.old, self.now)
        cutoff = cutoff_seconds(DEFAULT_DAYS, now=self.now)
        self.assertEqual(collect_old(self.saved, cutoff), [])
        self.assertTrue(crash.exists())

    def test_bat_runs_the_python_script(self) -> None:
        bat = CLEANUP_BAT.read_text(encoding="utf-8")
        self.assertIn("cleanup.py", bat)
        self.assertIn("tools\\cleanup.bat", bat)


if __name__ == "__main__":
    unittest.main()
