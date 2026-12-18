#!/usr/bin/env python3
"""Cook list tests. No Unreal. Run: python -m unittest tools/package_test.py"""

from __future__ import annotations

import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
GAME_INI = ROOT / "Config" / "DefaultGame.ini"
PACKAGE_BAT = ROOT / "tools" / "package.bat"
GAME_MODE = ROOT / "Source" / "SolidCore1" / "Game" / "SolidGameMode.cpp"
WORLD_CHART = ROOT / "Content" / "World" / "WorldChart.uasset"


class PackageCookListTests(unittest.TestCase):
    def setUp(self) -> None:
        self.ini = GAME_INI.read_text(encoding="utf-8")
        self.bat = PACKAGE_BAT.read_text(encoding="utf-8")

    def test_play_map_is_the_only_cooked_map(self) -> None:
        self.assertIn(
            '+MapsToCook=(FilePath="/Game/ThirdPerson/Lvl_ThirdPerson")',
            self.ini,
        )
        self.assertNotIn("L_OpenWorld", self.ini)

    def test_editor_content_is_skipped_and_distribution_stays_off(self) -> None:
        self.assertIn("bSkipEditorContent=True", self.ini)
        self.assertIn("ForDistribution=False", self.ini)
        self.assertIn("BuildConfiguration=PPBC_Development", self.ini)
        self.assertIn("bCookAll=False", self.ini)

    def test_loaded_packs_and_shapes_are_always_cooked(self) -> None:
        for path in (
            "/Game/Viking",
            "/Game/Fab",
            "/Game/Characters",
            "/Engine/BasicShapes",
            "/Game/LevelPrototyping/Materials",
            "/Game/Fog",
            "/Game/StylizedEnvironment",
        ):
            self.assertIn(f'+DirectoriesToAlwaysCook=(Path="{path}")', self.ini)

    def test_script_cooks_the_win64_development_game(self) -> None:
        self.assertIn("RunUAT.bat", self.bat)
        self.assertIn("BuildCookRun", self.bat)
        self.assertIn("-platform=Win64", self.bat)
        self.assertIn("-clientconfig=Development", self.bat)
        self.assertIn("-target=SolidCore1", self.bat)
        self.assertNotIn("-allmaps", self.bat)
        self.assertNotIn("-distribution", self.bat.lower())

    def test_world_chart_is_the_cooked_map(self) -> None:
        game_mode = GAME_MODE.read_text(encoding="utf-8")
        self.assertIn("FObjectFinder<USolidWorldChart>", game_mode)
        self.assertIn('TEXT("/Game/World/WorldChart.WorldChart")', game_mode)
        self.assertTrue(WORLD_CHART.is_file())
        self.assertNotIn("WorldMap.txt", self.ini)
        self.assertNotIn("WorldMap.txt", self.bat)


if __name__ == "__main__":
    unittest.main()
