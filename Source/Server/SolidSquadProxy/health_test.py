#!/usr/bin/env python3
"""Solid squad proxy health route. No Unreal. Run: python -m unittest Source/Server/SolidSquadProxy/health_test.py"""

from __future__ import annotations

import json
import re
import socket
import threading
import subprocess
import tempfile
import time
import unittest
import urllib.error
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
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
        work = tempfile.TemporaryDirectory()
        stderr_path = Path(work.name) / "proxy.stderr"
        stderr_file = stderr_path.open("w", encoding="utf-8")
        process = subprocess.Popen(
            [str(executable()), str(port)],
            cwd=work.name,
            stdout=subprocess.DEVNULL,
            stderr=stderr_file,
        )
        url = f"http://127.0.0.1:{port}/health"
        error_ids: list[str] = []

        def read_error(error: urllib.error.HTTPError, status: int) -> dict:
            self.assertEqual(error.code, status)
            self.assertEqual(error.headers.get_content_type(), "application/json")
            body = json.loads(error.read().decode("utf-8"))
            self.assertIsInstance(body.get("error"), str)
            self.assertTrue(body["error"])
            self.assertRegex(body.get("errorId", ""), r"^[0-9a-f]{8}$")
            error_ids.append(body["errorId"])
            return body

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

            build_url = f"http://127.0.0.1:{port}/build"
            with urllib.request.urlopen(build_url, timeout=1) as response:
                self.assertEqual(response.status, 200)
                self.assertEqual(response.headers.get_content_type(), "application/json")
                build = json.load(response)
                self.assertTrue(str(build["id"]).startswith("SQ1-"))
                self.assertTrue(build["note"])

            game_data = Path(work.name) / "Saved" / "GameData"
            worlds_url = f"http://127.0.0.1:{port}/worlds"
            world_request = urllib.request.Request(worlds_url, data=b"", method="POST")
            with urllib.request.urlopen(world_request, timeout=1) as response:
                self.assertEqual(response.status, 201)
                self.assertEqual(response.headers.get_content_type(), "application/json")
                world = json.load(response)
            self.assertRegex(
                world["id"],
                r"^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$",
            )
            stamp = re.compile(r"^\d{4}-\d{2}-\d{2}T\d{2}:\d{2}:\d{2}\.\d{3}Z$")

            def assert_created(record: dict) -> None:
                self.assertRegex(record["created"], stamp)
                self.assertEqual(record["modified"], record["created"])

            self.assertEqual(
                {key: world[key] for key in world if key not in ("created", "modified")},
                {"id": world["id"]},
            )
            assert_created(world)
            world_file = game_data / "worlds" / f"{world['id']}.json"
            self.assertEqual(json.loads(world_file.read_text(encoding="utf-8")), world)

            loaded_world_url = f"http://127.0.0.1:{port}/worlds/{world['id']}"
            with urllib.request.urlopen(loaded_world_url, timeout=1) as response:
                self.assertEqual(response.status, 200)
                self.assertEqual(response.headers.get_content_type(), "application/json")
                self.assertEqual(json.load(response), world)

            missing_world_url = (
                f"http://127.0.0.1:{port}/worlds/00000000-0000-0000-0000-000000000000"
            )
            with self.assertRaises(urllib.error.HTTPError) as missing_world:
                urllib.request.urlopen(missing_world_url, timeout=1)
            missing_world_body = read_error(missing_world.exception, 404)
            self.assertEqual(
                missing_world_body["error"],
                "worlds/00000000-0000-0000-0000-000000000000 not found",
            )

            strongholds_url = f"http://127.0.0.1:{port}/strongholds"
            stronghold_body = {"name": "The Cave", "type": "Dungeon", "size": "Meagre"}
            stronghold_request = urllib.request.Request(
                strongholds_url,
                data=json.dumps(stronghold_body).encode(),
                method="POST",
            )
            stronghold_request.add_header("Content-Type", "application/json")
            with urllib.request.urlopen(stronghold_request, timeout=1) as response:
                self.assertEqual(response.status, 201)
                self.assertEqual(response.headers.get_content_type(), "application/json")
                stronghold = json.load(response)
            self.assertRegex(
                stronghold["id"],
                r"^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$",
            )
            self.assertEqual(stronghold["name"], "The Cave")
            self.assertEqual(stronghold["type"], "Dungeon")
            self.assertEqual(stronghold["size"], "Meagre")
            assert_created(stronghold)
            stronghold_file = game_data / "strongholds" / f"{stronghold['id']}.json"
            self.assertEqual(json.loads(stronghold_file.read_text(encoding="utf-8")), stronghold)
            with urllib.request.urlopen(
                f"http://127.0.0.1:{port}/strongholds/{stronghold['id']}", timeout=1
            ) as response:
                self.assertEqual(json.load(response), stronghold)

            companies_url = f"http://127.0.0.1:{port}/companies"
            with urllib.request.urlopen(companies_url, timeout=1) as response:
                self.assertEqual(response.status, 200)
                self.assertEqual(response.headers.get_content_type(), "application/json")
                self.assertEqual(json.load(response), [])
            company_body = {
                "worldId": world["id"],
                "strongholdId": stronghold["id"],
                "companions": [],
                "playerTitle": "Outcast",
            }
            company_request = urllib.request.Request(
                companies_url,
                data=json.dumps(company_body).encode(),
                method="POST",
            )
            company_request.add_header("Content-Type", "application/json")
            with urllib.request.urlopen(company_request, timeout=1) as response:
                self.assertEqual(response.status, 201)
                self.assertEqual(response.headers.get_content_type(), "application/json")
                company = json.load(response)
            self.assertRegex(
                company["id"],
                r"^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$",
            )
            self.assertNotEqual(company["id"], world["id"])
            self.assertEqual(company["worldId"], world["id"])
            self.assertEqual(company["companions"], [])
            self.assertEqual(company["strongholdId"], stronghold["id"])
            self.assertEqual(company["playerTitle"], "Outcast")
            self.assertEqual(company["companyName"], "")
            self.assertNotIn("StrongholdSize", company)
            self.assertNotIn("StrongholdType", company)
            self.assertNotIn("PlayerTitle", company)
            assert_created(company)
            company_file = game_data / "companies" / f"{company['id']}.json"
            self.assertEqual(json.loads(company_file.read_text(encoding="utf-8")), company)

            loaded_company_url = f"http://127.0.0.1:{port}/companies/{company['id']}"
            with urllib.request.urlopen(loaded_company_url, timeout=1) as response:
                self.assertEqual(response.status, 200)
                self.assertEqual(response.headers.get_content_type(), "application/json")
                self.assertEqual(json.load(response), company)

            missing_company_url = (
                f"http://127.0.0.1:{port}/companies/00000000-0000-0000-0000-000000000000"
            )
            with self.assertRaises(urllib.error.HTTPError) as missing_company:
                urllib.request.urlopen(missing_company_url, timeout=1)
            read_error(missing_company.exception, 404)

            def reject_company(payload: dict, status: int) -> None:
                request = urllib.request.Request(
                    companies_url,
                    data=json.dumps(payload).encode(),
                    method="POST",
                )
                request.add_header("Content-Type", "application/json")
                with self.assertRaises(urllib.error.HTTPError) as error:
                    urllib.request.urlopen(request, timeout=1)
                read_error(error.exception, status)

            reject_company({**company_body, "id": "00000000-0000-0000-0000-000000000001"}, 400)
            reject_company({}, 400)
            reject_company({"worldId": world["id"], "companions": [], "playerTitle": "Outcast"}, 400)
            reject_company(
                {
                    "worldId": "00000000-0000-0000-0000-000000000000",
                    "strongholdId": stronghold["id"],
                },
                400,
            )
            reject_company(
                {**company_body, "strongholdId": "00000000-0000-0000-0000-000000000000"},
                400,
            )
            reject_company({**company_body, "companyName": "Bad@Name"}, 400)
            self.assertEqual(list((game_data / "companies").glob("*.json")), [company_file])

            def add_companion(name: str) -> dict:
                url = f"http://127.0.0.1:{port}/companies/{company['id']}/companions"
                request = urllib.request.Request(
                    url,
                    data=json.dumps({"name": name}).encode(),
                    method="POST",
                )
                request.add_header("Content-Type", "application/json")
                with urllib.request.urlopen(request, timeout=1) as response:
                    self.assertEqual(response.status, 200)
                    self.assertEqual(response.headers.get_content_type(), "application/json")
                    return json.load(response)

            with_sam = add_companion("Sam")
            self.assertEqual(with_sam["companions"], ["Sam"])
            self.assertEqual(with_sam["created"], company["created"])
            self.assertGreaterEqual(with_sam["modified"], company["modified"])
            self.assertEqual(json.loads(company_file.read_text(encoding="utf-8")), with_sam)
            with_alex = add_companion("Alex")
            self.assertEqual(with_alex["companions"], ["Sam", "Alex"])
            self.assertEqual(add_companion("Sam")["companions"], ["Sam", "Alex"])

            missing_companion_url = (
                f"http://127.0.0.1:{port}/companies/00000000-0000-0000-0000-000000000000/companions"
            )
            missing_companion_request = urllib.request.Request(
                missing_companion_url,
                data=json.dumps({"name": "Sam"}).encode(),
                method="POST",
            )
            missing_companion_request.add_header("Content-Type", "application/json")
            with self.assertRaises(urllib.error.HTTPError) as missing_companion:
                urllib.request.urlopen(missing_companion_request, timeout=1)
            read_error(missing_companion.exception, 404)

            blank_companion = urllib.request.Request(
                f"http://127.0.0.1:{port}/companies/{company['id']}/companions",
                data=json.dumps({"name": ""}).encode(),
                method="POST",
            )
            blank_companion.add_header("Content-Type", "application/json")
            with self.assertRaises(urllib.error.HTTPError) as blank:
                urllib.request.urlopen(blank_companion, timeout=1)
            read_error(blank.exception, 400)

            def patch_company(payload: dict) -> dict:
                request = urllib.request.Request(
                    f"http://127.0.0.1:{port}/companies/{company['id']}",
                    data=json.dumps(payload).encode(),
                    method="PATCH",
                )
                request.add_header("Content-Type", "application/json")
                with urllib.request.urlopen(request, timeout=1) as response:
                    self.assertEqual(response.status, 200)
                    self.assertEqual(response.headers.get_content_type(), "application/json")
                    patched = json.load(response)
                self.assertEqual(json.loads(company_file.read_text(encoding="utf-8")), patched)
                return patched

            titled = patch_company({"playerTitle": "Orphan"})
            self.assertEqual(titled["playerTitle"], "Orphan")
            inside = patch_company({"captainLocation": "Stronghold"})
            self.assertEqual(inside["captainLocation"], "Stronghold")
            self.assertEqual(inside["playerTitle"], "Orphan")
            outside = patch_company({"playerTitle": "Vagrant", "captainLocation": "World"})
            self.assertEqual(outside["playerTitle"], "Vagrant")
            self.assertEqual(outside["captainLocation"], "World")
            self.assertEqual(titled["strongholdId"], stronghold["id"])
            self.assertEqual(titled["companions"], ["Sam", "Alex"])
            self.assertEqual(titled["created"], company["created"])
            self.assertGreaterEqual(titled["modified"], with_sam["modified"])

            def patch_stronghold(payload: dict) -> dict:
                request = urllib.request.Request(
                    f"http://127.0.0.1:{port}/strongholds/{stronghold['id']}",
                    data=json.dumps(payload).encode(),
                    method="PATCH",
                )
                request.add_header("Content-Type", "application/json")
                with urllib.request.urlopen(request, timeout=1) as response:
                    self.assertEqual(response.status, 200)
                    patched = json.load(response)
                self.assertEqual(json.loads(stronghold_file.read_text(encoding="utf-8")), patched)
                return patched

            moved = patch_stronghold({"size": "Humble", "type": "Tower"})
            self.assertEqual(moved["name"], "The Cave")
            self.assertEqual(moved["size"], "Humble")
            self.assertEqual(moved["type"], "Tower")
            renamed = patch_stronghold({"name": "Bob's Stronghold"})
            self.assertEqual(renamed["name"], "Bob's Stronghold")
            self.assertEqual(moved["created"], stronghold["created"])
            self.assertGreaterEqual(moved["modified"], stronghold["modified"])

            def reject_patch(payload: dict, status: int, company_id: str | None = None) -> None:
                target = company_id or company["id"]
                request = urllib.request.Request(
                    f"http://127.0.0.1:{port}/companies/{target}",
                    data=json.dumps(payload).encode(),
                    method="PATCH",
                )
                request.add_header("Content-Type", "application/json")
                with self.assertRaises(urllib.error.HTTPError) as error:
                    urllib.request.urlopen(request, timeout=1)
                read_error(error.exception, status)

            named = patch_company({"companyName": "Bob's Company"})
            self.assertEqual(named["companyName"], "Bob's Company")
            reject_patch({}, 400)
            reject_patch({"playerTitle": "King"}, 400)
            reject_patch({"captainLocation": "Cave"}, 400)
            reject_patch({"StrongholdSize": "Humble"}, 400)
            reject_patch({"id": "nope"}, 400)
            reject_patch({"companyName": ""}, 400)
            reject_patch({"companyName": "Bad@Name"}, 400)
            reject_patch({"playerTitle": "Captain"}, 404, "00000000-0000-0000-0000-000000000000")

            def reject_stronghold(payload: dict, status: int) -> None:
                request = urllib.request.Request(
                    f"http://127.0.0.1:{port}/strongholds/{stronghold['id']}",
                    data=json.dumps(payload).encode(),
                    method="PATCH",
                )
                request.add_header("Content-Type", "application/json")
                with self.assertRaises(urllib.error.HTTPError) as error:
                    urllib.request.urlopen(request, timeout=1)
                read_error(error.exception, status)

            reject_stronghold({}, 400)
            reject_stronghold({"type": "Castle"}, 400)
            reject_stronghold({"id": "nope"}, 400)
            reject_stronghold({"name": ""}, 400)
            reject_stronghold({"name": "Bad@Name"}, 400)

            errors: list[BaseException] = []

            def post_name(name: str) -> None:
                request = urllib.request.Request(
                    f"http://127.0.0.1:{port}/companies/{company['id']}/companions",
                    data=json.dumps({"name": name}).encode(),
                    method="POST",
                )
                request.add_header("Content-Type", "application/json")
                for _ in range(8):
                    try:
                        with urllib.request.urlopen(request, timeout=2) as response:
                            json.load(response)
                        return
                    except urllib.error.HTTPError as error:
                        read_error(error, error.code)
                        if error.code != 409:
                            errors.append(error)
                            return
                    except BaseException as error:
                        errors.append(error)
                        return
                errors.append(AssertionError(f"companion post for {name} stayed in conflict"))

            def patch_title(title: str) -> None:
                request = urllib.request.Request(
                    f"http://127.0.0.1:{port}/companies/{company['id']}",
                    data=json.dumps({"playerTitle": title}).encode(),
                    method="PATCH",
                )
                request.add_header("Content-Type", "application/json")
                for _ in range(8):
                    try:
                        with urllib.request.urlopen(request, timeout=2) as response:
                            json.load(response)
                        return
                    except urllib.error.HTTPError as error:
                        read_error(error, error.code)
                        if error.code != 409:
                            errors.append(error)
                            return
                    except BaseException as error:
                        errors.append(error)
                        return
                errors.append(AssertionError(f"company patch for {title} stayed in conflict"))

            names = ["Max", "Morgan", "Quinn"]
            workers = [threading.Thread(target=post_name, args=(name,)) for name in names]
            workers += [
                threading.Thread(target=patch_title, args=(title,))
                for title in ("Ranger", "Vagrant", "Captain")
            ]
            for worker in workers:
                worker.start()
            for worker in workers:
                worker.join()
            self.assertEqual(errors, [])
            with urllib.request.urlopen(loaded_company_url, timeout=1) as response:
                raced = json.load(response)
            self.assertEqual(raced["created"], company["created"])
            self.assertGreaterEqual(raced["modified"], titled["modified"])
            self.assertEqual(raced["strongholdId"], stronghold["id"])
            self.assertIn(raced["playerTitle"], {"Ranger", "Vagrant", "Captain"})
            for name in ["Sam", "Alex", *names]:
                self.assertIn(name, raced["companions"])
            with urllib.request.urlopen(companies_url, timeout=1) as response:
                self.assertEqual(response.status, 200)
                listed = json.load(response)
            summary = {key: value for key, value in raced.items() if not isinstance(value, list)}
            self.assertEqual(listed, [summary])
            self.assertNotIn("companions", summary)

            journals_url = f"http://127.0.0.1:{port}/journals/{company['id']}"
            with urllib.request.urlopen(journals_url, timeout=1) as response:
                self.assertEqual(response.status, 200)
                self.assertEqual(json.load(response), [])

            def post_entry(payload: dict) -> dict:
                request = urllib.request.Request(
                    journals_url,
                    data=json.dumps(payload).encode(),
                    method="POST",
                )
                request.add_header("Content-Type", "application/json")
                with urllib.request.urlopen(request, timeout=1) as response:
                    self.assertEqual(response.status, 201)
                    self.assertEqual(response.headers.get_content_type(), "application/json")
                    entry = json.load(response)
                entry_file = (
                    game_data / "journals" / company["id"] / f"{entry['id']}.json"
                )
                self.assertEqual(json.loads(entry_file.read_text(encoding="utf-8")), entry)
                return entry

            entered = post_entry({
                "type": "Stronghold",
                "year": 201,
                "day": 33,
                "minuteOfSession": 0,
                "eventIndex": -1,
                "text": "Entered the cave",
            })
            left = post_entry({
                "type": "Stronghold",
                "year": 201,
                "day": 33,
                "minuteOfSession": 0,
                "eventIndex": -1,
                "text": "Left the cave",
            })
            self.assertRegex(
                entered["id"],
                r"^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$",
            )
            self.assertNotEqual(entered["id"], left["id"])
            assert_created(entered)
            assert_created(left)
            with urllib.request.urlopen(journals_url, timeout=1) as response:
                listed = json.load(response)
            by_id = {item["id"]: item for item in listed}
            self.assertEqual(set(by_id), {entered["id"], left["id"]})
            self.assertEqual(by_id[entered["id"]]["text"], "Entered the cave")
            self.assertEqual(by_id[left["id"]]["text"], "Left the cave")
            self.assertEqual(listed, sorted(listed, key=lambda item: (item["created"], item["id"])))

            def reject_entry(payload: dict, status: int, company_id: str | None = None) -> None:
                target = company_id or company["id"]
                request = urllib.request.Request(
                    f"http://127.0.0.1:{port}/journals/{target}",
                    data=json.dumps(payload).encode(),
                    method="POST",
                )
                request.add_header("Content-Type", "application/json")
                with self.assertRaises(urllib.error.HTTPError) as error:
                    urllib.request.urlopen(request, timeout=1)
                read_error(error.exception, status)

            reject_entry({"id": "00000000-0000-0000-0000-000000000001", "text": "No"}, 400)
            reject_entry({"text": "Entered the cave", "type": "Stronghold"}, 400)
            reject_entry({
                "type": "Battle",
                "year": 201,
                "day": 33,
                "minuteOfSession": 0,
                "eventIndex": -1,
                "text": "Entered the cave",
            }, 400)
            reject_entry({
                "type": "Stronghold",
                "year": 201.5,
                "day": 33,
                "minuteOfSession": 0,
                "eventIndex": -1,
                "text": "Entered the cave",
            }, 400)
            reject_entry({
                "type": "Stronghold",
                "year": 201,
                "day": 33,
                "minuteOfSession": 0,
                "eventIndex": -1,
                "text": "Missing company",
            }, 404, "00000000-0000-0000-0000-000000000000")
            missing_journal = (
                "http://127.0.0.1:"
                f"{port}/journals/00000000-0000-0000-0000-000000000000"
            )
            with self.assertRaises(urllib.error.HTTPError) as missing_entries:
                urllib.request.urlopen(missing_journal, timeout=1)
            read_error(missing_entries.exception, 404)
            self.assertEqual(
                sorted((game_data / "journals" / company["id"]).glob("*.json")),
                sorted(
                    [
                        game_data / "journals" / company["id"] / f"{entered['id']}.json",
                        game_data / "journals" / company["id"] / f"{left['id']}.json",
                    ]
                ),
            )

            squads_url = f"http://127.0.0.1:{port}/squads"
            squad_body = {
                "companyId": company["id"],
                "selectedCompanionIndices": [],
                "activeAssignedSlot": 0,
            }
            created_request = urllib.request.Request(
                squads_url,
                data=json.dumps(squad_body).encode(),
                method="POST",
            )
            created_request.add_header("Content-Type", "application/json")
            with urllib.request.urlopen(created_request, timeout=1) as response:
                self.assertEqual(response.status, 201)
                self.assertEqual(response.headers.get_content_type(), "application/json")
                created = json.load(response)
            self.assertRegex(
                created["id"],
                r"^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$",
            )
            self.assertNotEqual(created["id"], company["id"])
            self.assertEqual(created["companyId"], company["id"])
            self.assertEqual(created["status"], "active")
            assert_created(created)
            self.assertEqual(
                {key: created[key] for key in ("selectedCompanionIndices", "activeAssignedSlot")},
                {"selectedCompanionIndices": [], "activeAssignedSlot": 0},
            )
            company_record = json.loads(
                (game_data / "companies" / f"{company['id']}.json").read_text(encoding="utf-8")
            )
            self.assertEqual(company_record["squadId"], created["id"])
            self.assertGreaterEqual(company_record["modified"], company["modified"])
            saved = game_data / "squads" / f"{created['id']}.json"
            self.assertEqual(json.loads(saved.read_text(encoding="utf-8")), created)

            loaded_url = f"http://127.0.0.1:{port}/squads/{created['id']}"
            with urllib.request.urlopen(loaded_url, timeout=1) as response:
                self.assertEqual(response.status, 200)
                self.assertEqual(response.headers.get_content_type(), "application/json")
                self.assertEqual(json.load(response), created)

            disband = urllib.request.Request(
                loaded_url,
                data=json.dumps({"status": "disbanded"}).encode(),
                method="PATCH",
            )
            disband.add_header("Content-Type", "application/json")
            with urllib.request.urlopen(disband, timeout=1) as response:
                self.assertEqual(response.status, 200)
                disbanded_squad = json.load(response)
            self.assertEqual(disbanded_squad["id"], created["id"])
            self.assertEqual(disbanded_squad["status"], "disbanded")
            self.assertEqual(json.loads(saved.read_text(encoding="utf-8"))["status"], "disbanded")
            disbanded_company = json.loads(
                (game_data / "companies" / f"{company['id']}.json").read_text(encoding="utf-8")
            )
            self.assertEqual(disbanded_company["squadId"], "")
            squad_status_url = (
                f"http://127.0.0.1:{port}/companies/{company['id']}/squadstatus"
            )
            attach = urllib.request.Request(
                squad_status_url,
                data=json.dumps(
                    {"squadId": created["id"], "status": "active"}
                ).encode(),
                method="POST",
            )
            attach.add_header("Content-Type", "application/json")
            with urllib.request.urlopen(attach, timeout=1) as response:
                self.assertEqual(response.status, 200)
                attached_company = json.load(response)
            self.assertEqual(attached_company["squadId"], created["id"])
            self.assertEqual(
                json.loads(
                    (game_data / "companies" / f"{company['id']}.json").read_text(
                        encoding="utf-8"
                    )
                )["squadId"],
                created["id"],
            )
            clear = urllib.request.Request(
                squad_status_url,
                data=json.dumps(
                    {"squadId": created["id"], "status": "disbanded"}
                ).encode(),
                method="POST",
            )
            clear.add_header("Content-Type", "application/json")
            with urllib.request.urlopen(clear, timeout=1) as response:
                self.assertEqual(response.status, 200)
                cleared_company = json.load(response)
            self.assertEqual(cleared_company["squadId"], "")
            bad_squad_status = urllib.request.Request(
                squad_status_url,
                data=json.dumps({"status": "active"}).encode(),
                method="POST",
            )
            bad_squad_status.add_header("Content-Type", "application/json")
            with self.assertRaises(urllib.error.HTTPError) as bad_status_body:
                urllib.request.urlopen(bad_squad_status, timeout=1)
            read_error(bad_status_body.exception, 400)
            with urllib.request.urlopen(loaded_url, timeout=1) as response:
                self.assertEqual(response.status, 200)
                self.assertEqual(json.load(response)["status"], "disbanded")
            bad_status = urllib.request.Request(
                loaded_url,
                data=json.dumps({"status": "gone"}).encode(),
                method="PATCH",
            )
            bad_status.add_header("Content-Type", "application/json")
            with self.assertRaises(urllib.error.HTTPError) as bad_patch:
                urllib.request.urlopen(bad_status, timeout=1)
            read_error(bad_patch.exception, 400)

            missing_url = f"http://127.0.0.1:{port}/squads/00000000-0000-0000-0000-000000000000"
            with self.assertRaises(urllib.error.HTTPError) as missing:
                urllib.request.urlopen(missing_url, timeout=1)
            read_error(missing.exception, 404)

            def rejected(payload: dict, status: int) -> None:
                request = urllib.request.Request(
                    squads_url,
                    data=json.dumps(payload).encode(),
                    method="POST",
                )
                request.add_header("Content-Type", "application/json")
                with self.assertRaises(urllib.error.HTTPError) as error:
                    urllib.request.urlopen(request, timeout=1)
                read_error(error.exception, status)

            located_body = {
                "companyId": company["id"],
                "selectedCompanionIndices": [0, 2],
                "activeAssignedSlot": 1,
                "location": {"x": 10.5, "y": -20.0, "z": 30.25},
            }
            located_request = urllib.request.Request(
                squads_url,
                data=json.dumps(located_body).encode(),
                method="POST",
            )
            located_request.add_header("Content-Type", "application/json")
            with urllib.request.urlopen(located_request, timeout=1) as response:
                self.assertEqual(response.status, 201)
                located = json.load(response)
            self.assertEqual(located["location"], located_body["location"])
            self.assertEqual(located["selectedCompanionIndices"], [0, 2])
            self.assertEqual(located["activeAssignedSlot"], 1)
            company_record = json.loads(
                (game_data / "companies" / f"{company['id']}.json").read_text(encoding="utf-8")
            )
            self.assertEqual(company_record["squadId"], located["id"])
            self.assertNotEqual(located["id"], created["id"])

            rejected({**squad_body, "id": "00000000-0000-0000-0000-000000000001"}, 400)
            rejected({"selectedCompanionIndices": [], "activeAssignedSlot": 0}, 400)
            rejected(
                {**squad_body, "companyId": "00000000-0000-0000-0000-000000000000"},
                400,
            )
            self.assertEqual(
                sorted((game_data / "squads").glob("*.json")),
                sorted([saved, game_data / "squads" / f"{located['id']}.json"]),
            )
            self.assertTrue(error_ids)
        finally:
            process.terminate()
            try:
                process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                process.kill()
            stderr_file.close()
            log = stderr_path.read_text(encoding="utf-8")
            for error_id in error_ids:
                self.assertRegex(log, rf"(?m)^{error_id} ")
            work.cleanup()


if __name__ == "__main__":
    unittest.main()
