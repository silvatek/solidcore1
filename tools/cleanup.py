#!/usr/bin/env python3
"""Remove playshots, logs, and GameData items older than a couple of days.

Deletes files under Saved/Playshots, Saved/Logs, and Saved/GameData whose
modified time is older than the cutoff. Empty GameData folders left behind
are removed. Other Saved folders stay.

Run: python tools/cleanup.py
     python tools/cleanup.py --days 2
     python tools/cleanup.py --dry-run
Tests: python -m unittest tools/cleanup_test.py
"""

from __future__ import annotations

import argparse
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DEFAULT_DAYS = 2
TARGETS = ("Playshots", "Logs", "GameData")


def cutoff_seconds(days: float, now: float | None = None) -> float:
    if days < 0:
        raise ValueError("days must be zero or greater")
    stamp = time.time() if now is None else now
    return stamp - (days * 24 * 60 * 60)


def is_old(path: Path, cutoff: float) -> bool:
    try:
        return path.stat().st_mtime < cutoff
    except OSError:
        return False


def iter_files(directory: Path) -> list[Path]:
    if not directory.is_dir():
        return []
    files: list[Path] = []
    for path in directory.rglob("*"):
        if path.is_file() and not path.is_symlink():
            files.append(path)
    return files


def empty_dirs(directory: Path) -> list[Path]:
    if not directory.is_dir():
        return []
    dirs = [path for path in directory.rglob("*") if path.is_dir() and not path.is_symlink()]
    dirs.sort(key=lambda path: len(path.parts), reverse=True)
    return dirs


def collect_old(saved: Path, cutoff: float) -> list[Path]:
    old: list[Path] = []
    for name in TARGETS:
        for path in iter_files(saved / name):
            if is_old(path, cutoff):
                old.append(path)
    old.sort()
    return old


def remove_empty_gamedata_dirs(saved: Path) -> list[Path]:
    removed: list[Path] = []
    root = saved / "GameData"
    for path in empty_dirs(root):
        try:
            next(path.iterdir())
        except StopIteration:
            path.rmdir()
            removed.append(path)
        except OSError:
            continue
    return removed


def cleanup(
    saved: Path,
    days: float = DEFAULT_DAYS,
    now: float | None = None,
    dry_run: bool = False,
) -> tuple[list[Path], list[Path]]:
    cutoff = cutoff_seconds(days, now)
    removed_files: list[Path] = []
    for path in collect_old(saved, cutoff):
        if dry_run:
            removed_files.append(path)
            continue
        try:
            path.unlink()
            removed_files.append(path)
        except OSError as error:
            print(f"ERROR: could not remove {path}: {error}", file=sys.stderr)
    removed_dirs: list[Path] = []
    if not dry_run:
        removed_dirs = remove_empty_gamedata_dirs(saved)
    return removed_files, removed_dirs


def parse_args(argv: list[str] | None = None) -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Remove playshots, logs, and GameData items older than a couple of days."
    )
    parser.add_argument(
        "--days",
        type=float,
        default=DEFAULT_DAYS,
        help=f"age cutoff in days (default {DEFAULT_DAYS})",
    )
    parser.add_argument(
        "--saved",
        type=Path,
        default=ROOT / "Saved",
        help="Saved folder (default: repo Saved)",
    )
    parser.add_argument(
        "--dry-run",
        action="store_true",
        help="print the files that would be removed",
    )
    return parser.parse_args(argv)


def main(argv: list[str] | None = None) -> int:
    args = parse_args(argv)
    if args.days < 0:
        print("ERROR: --days must be zero or greater", file=sys.stderr)
        return 1
    saved = args.saved
    files, dirs = cleanup(saved, days=args.days, dry_run=args.dry_run)
    verb = "Would remove" if args.dry_run else "Removed"
    for path in files:
        print(f"{verb} {path}")
    for path in dirs:
        print(f"{verb} {path}")
    print(f"{verb} {len(files)} file(s) and {len(dirs)} empty GameData folder(s).")
    return 0


if __name__ == "__main__":
    sys.exit(main())
