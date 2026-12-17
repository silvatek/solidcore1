#!/usr/bin/env python3
"""Solid squad proxy health route. No Unreal. Run: python -m unittest Server/SolidSquadProxy/health_test.py"""

from __future__ import annotations

import json
import socket
import subprocess
import time
import unittest
import urllib.error
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PROXY = Path(__file__).resolve().parent
BUILD = PROXY / "build"


def free_port() -> int:
    with socket.socket() as sock:
        sock.bind(("127.0.0.1", 0))
        return sock.getsockname()[1]


def executable() -> Path:
    names = (
        BUILD / "Release" / "SolidSquadProxy.exe",
        BUILD / "Debug" / "SolidSquadProxy.exe",
        BUILD / "SolidSquadProxy.exe",
        BUILD / "SolidSquadProxy",
    )
    for path in names:
        if path.is_file():
            return path
    raise AssertionError("SolidSquadProxy executable was not produced")


class SolidSquadProxyHealthTests(unittest.TestCase):
    def test_health_returns_ok(self) -> None:
        configure = subprocess.run(
            ["cmake", "-S", str(PROXY), "-B", str(BUILD)],
            cwd=ROOT,
            capture_output=True,
            text=True,
        )
        self.assertEqual(configure.returncode, 0, configure.stdout + configure.stderr)

        built = subprocess.run(
            ["cmake", "--build", str(BUILD), "--config", "Release"],
            cwd=ROOT,
            capture_output=True,
            text=True,
        )
        self.assertEqual(built.returncode, 0, built.stdout + built.stderr)

        port = free_port()
        process = subprocess.Popen(
            [str(executable()), str(port)],
            cwd=ROOT,
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
        )
        url = f"http://127.0.0.1:{port}/health"
        try:
            body = None
            deadline = time.monotonic() + 10
            while time.monotonic() < deadline:
                if process.poll() is not None:
                    break
                try:
                    with urllib.request.urlopen(url, timeout=1) as response:
                        self.assertEqual(response.status, 200)
                        self.assertTrue(
                            response.headers.get_content_type() == "application/json"
                        )
                        body = json.load(response)
                    break
                except (urllib.error.URLError, ConnectionError, TimeoutError):
                    time.sleep(0.05)
            self.assertEqual(body, {"ok": True})

            squad_url = f"http://127.0.0.1:{port}/squad"
            with urllib.request.urlopen(squad_url, timeout=1) as response:
                self.assertEqual(response.status, 200)
                self.assertEqual(response.headers.get_content_type(), "application/json")
                self.assertEqual(
                    json.load(response),
                    {"selectedCompanionIndices": [], "activeAssignedSlot": 0},
                )

            build_url = f"http://127.0.0.1:{port}/build"
            with urllib.request.urlopen(build_url, timeout=1) as response:
                self.assertEqual(response.status, 200)
                self.assertEqual(response.headers.get_content_type(), "application/json")
                build = json.load(response)
                self.assertTrue(str(build["id"]).startswith("SQ1-"))
                self.assertTrue(build["note"])
        finally:
            process.terminate()
            try:
                process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                process.kill()


if __name__ == "__main__":
    unittest.main()
