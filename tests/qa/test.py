#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Deterministic QA tests. A patched socket factory fails any network attempt."""
import contextlib
import io
import json
import os
from pathlib import Path
import socket
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
import warpu_qa as qa
import warpu_live as live


class Console(qa.Mock):
    def __init__(self):
        super().__init__()
        self.calls = []
        self.before = None
        self.after = None

    def request(self, name):
        assert name in live.ACTIONS
        self.calls.append(name)
        if self.before:
            self.before(name)
        ok, data = super().request(name)
        if self.after:
            ok = self.after(name, data, ok)
        return ok, data


class TestQA(unittest.TestCase):
    def setUp(self):
        block = patch("socket.socket", side_effect=AssertionError("network disabled"))
        block.start()
        self.addCleanup(block.stop)
        self.rows = []
        self.console = Console()
        self.driver = qa.Driver(self.console, self.rows.append, self.console)

    def exercise(self, profiles=("smooth",), cycles=1):
        return self.driver.execute(profiles, cycles)

    def test_six_trials_do_not_need_a_fresh_pair_between_runs(self):
        self.assertEqual(self.exercise(qa.PROFILES, 2), 0)
        commands = [c for c in self.console.calls if c != "status"]
        expected = [k for p in qa.PROFILES for k in (p, "start", "stop", "results")]
        self.assertEqual(commands, ["probe"] + expected * 2 + ["restore"])
        self.assertLess(self.console.now, 600)
        self.assertEqual([r["snapshot"]["run"] for r in self.rows
                          if r["action"] == "results"], list(range(1, 7)))
        self.assertIsNone(self.console.preset)

    def test_wait_for_home_and_transient_misses(self):
        def before(name):
            if name == "status" and self.console.started is None and not self.console.s["run"]:
                self.console.s["screen"] = "live" if self.console.now < 3 else "home"
            if self.console.started is not None and self.console.now < 8:
                raise socket.timeout

        self.console.before = before
        self.assertEqual(self.exercise(), 0)
        self.assertTrue(any(r.get("error") == "timeout" for r in self.rows))
        self.assertEqual(self.console.calls.count("start"), 1)

    def test_wrong_mode_unpaired_or_existing_stream(self):
        for bad in (dict(qa=0), dict(control=0), dict(paired=0), dict(screen="stream"), dict(owned=1)):
            self.setUpConsole(bad)
            with self.assertRaises(qa.Failure):
                self.exercise()
            self.assertEqual(self.console.calls, ["status"])

    def setUpConsole(self, fields):
        self.console = Console()
        self.console.s.update(fields)
        self.driver = qa.Driver(self.console, self.rows.append, self.console)

    def test_failed_probe_prevents_start(self):
        def after(name, data, ok):
            if name == "probe":
                self.console.s["sd"] = -1
            return ok
        self.console.after = after
        with self.assertRaises(qa.Failure):
            self.exercise()
        self.assertNotIn("start", self.console.calls)
        self.assertEqual(self.console.calls[-1], "restore")

    def test_expiring_session_or_rejection(self):
        self.console.now = 480
        with self.assertRaises(qa.Failure):
            self.exercise()
        self.assertNotIn("smooth", self.console.calls)
        self.setUpConsole({})
        self.console.after = lambda name, data, ok: name != "smooth" and ok
        with self.assertRaises(qa.Failure):
            self.exercise()
        self.assertNotIn("start", self.console.calls)
        self.assertEqual(self.console.calls[-1], "restore")

    def test_lost_ack_does_not_repeat_actions(self):
        for command in ("probe", "smooth", "start", "stop", "results", "restore"):
            def lost(name, data, ok):
                if name == command:
                    raise socket.timeout
                return ok
            self.setUpConsole({})
            self.console.after = lost
            with self.assertRaises(qa.Failure):
                self.exercise(qa.PROFILES)
            self.assertEqual(self.console.calls.count(command), 1)
            self.assertEqual(self.console.calls[-1], "restore")
            if command != "restore":
                self.assertNotIn("response", self.console.calls)

    def test_missing_start_ack_confirms_owner_before_stopping(self):
        for changed in ({}, {"owned": 0}, {"run": 1}, {"kbps": 5000}):
            self.setUpConsole({})
            def after(name, data, ok):
                if name == "start":
                    raise socket.timeout
                if data["screen"] == "stream":
                    data.update(changed)
                return ok
            self.console.after = after
            with self.assertRaises(qa.Failure):
                self.exercise()
            self.assertEqual(self.console.calls.count("start"), 1)
            self.assertEqual(self.console.calls.count("stop"), int(not changed))
            self.assertEqual(self.console.calls[-1], "restore")
            if not changed:
                self.assertIsNone(self.console.started)

    def test_interrupt_stops_only_confirmed_script_stream(self):
        for owned in (1, 0):
            self.setUpConsole({})
            def after(name, data, ok):
                if data["screen"] == "stream":
                    data["owned"] = owned
                    if self.console.calls.count("status") == 3:
                        raise KeyboardInterrupt
                return ok
            self.console.after = after
            with self.assertRaises(KeyboardInterrupt):
                self.exercise()
            self.assertEqual(self.console.calls.count("stop"), owned)
            self.assertEqual(self.console.calls.count("restore"), 1)

    def test_no_stop_after_early_exit(self):
        def before(name):
            if self.console.started is not None and self.console.now > 10:
                self.console.started = None
                self.console.s.update(run=1, screen="home", owned=0, paired=0)
        self.console.before = before
        with self.assertRaises(qa.Failure):
            self.exercise(qa.PROFILES)
        self.assertNotIn("stop", self.console.calls)
        self.assertEqual(self.console.calls.count("start"), 1)
        self.assertEqual(self.console.calls[-1], "restore")

    def test_stalled_clock_or_missing_run(self):
        for missing in ("trial_s", "run"):
            self.setUpConsole({})
            def after(name, data, ok):
                data[missing] = 0
                return ok
            self.console.after = after
            with self.assertRaises(qa.Failure):
                self.exercise(qa.PROFILES)
            self.assertLess(self.console.now, 125)
            self.assertEqual(self.console.calls.count("start"), 1)
            self.assertEqual(self.console.calls.count("stop"), 1)
            self.assertEqual(self.console.calls[-1], "restore")

    def test_failed_start_or_lost_network(self):
        for loss in (False, True):
            self.setUpConsole({})
            def before(name):
                if loss and name == "status" and self.console.started is not None:
                    raise socket.timeout
            def after(name, data, ok):
                return ok and (loss or name != "start")
            self.console.before, self.console.after = before, after
            with contextlib.redirect_stderr(io.StringIO()), self.assertRaises(qa.Failure):
                self.exercise(qa.PROFILES)
            self.assertLess(self.console.now, 25)
            self.assertEqual(self.console.calls.count("start"), 1)
            self.assertNotIn("stop", self.console.calls)
            self.assertEqual(self.console.calls[-1], "restore")

    def test_short_trial_and_stale_result(self):
        for bad in (dict(last_ms=59000), dict(run=0), dict(p95_gap_us="untrusted")):
            self.setUpConsole({})
            def after(name, data, ok):
                if name == "results":
                    data.update(bad)
                return ok
            self.console.after = after
            if "last_ms" in bad:
                self.assertEqual(self.exercise(), 3)
            else:
                with self.assertRaises(qa.Failure):
                    self.exercise(qa.PROFILES)
            self.assertEqual(self.console.calls[-1], "restore")
            self.assertEqual(self.console.calls.count("start"), 1)

    def test_metric_failure_reported_after_all_trials(self):
        def after(name, data, ok):
            if name == "results" and data["run"] == 1:
                data["pass"] = 0
            return ok
        self.console.after = after
        self.assertEqual(self.exercise(qa.PROFILES), 3)
        self.assertEqual(self.console.calls.count("results"), 3)
        self.assertEqual(self.console.calls[-1], "restore")

    def test_no_logging_of_unexpected_fields_or_names(self):
        private = "private-host-xyz.local"
        self.console.s.update(key=private, name=private, text=private, id=private, code=private, audio_ms=private)
        self.assertEqual(self.exercise(), 0)
        self.assertNotIn(private, json.dumps(self.rows))
        self.assertEqual(qa.filter_snapshot({"screen": private})["screen"], "other")
        self.assertNotIn("ms", qa.filter_snapshot({"ms": True}))

    def test_disk_failure_cannot_prevent_cleanup(self):
        def fail(row):
            if row["action"] == "start":
                raise OSError("no space")
        self.driver.emit = fail
        with self.assertRaises(OSError):
            self.exercise()
        self.assertEqual(self.console.calls[-3:], ["stop", "status", "restore"])

    def test_cli_log_privacy_bounds_and_mock(self):
        with tempfile.TemporaryDirectory() as tmp, contextlib.redirect_stderr(io.StringIO()), \
                contextlib.redirect_stdout(io.StringIO()) as out, patch.object(qa, "read_key") as key:
            path = Path(tmp) / "trial.jsonl"
            cmd = ["--mock", "--log", str(path), "--profiles", "response,quality"]
            self.assertEqual(qa.main(cmd), 0)
            before = path.read_text()
            self.assertEqual(out.getvalue(), before)
            rows = list(map(json.loads, before.splitlines()))
            self.assertTrue(all(r["simulated"] for r in rows))
            self.assertEqual([r["profile"] for r in rows if r["action"] == "results"], ["response", "quality"])
            self.assertEqual(qa.main(cmd), 1)
            self.assertEqual(path.read_text(), before)
            if os.name == "posix":
                self.assertEqual(path.stat().st_mode & 0o077, 0)
            for args in (["--cycles", "3"], ["--profiles", "start"], ["--profiles", "quality,quality"],
                         ["--cycles", "0"], ["--code-fd", "0"], ["192.168.1.25"], ["8.8.8.8"]):
                with self.assertRaises(SystemExit):
                    qa.main(["--mock", *args])
            key.assert_not_called()


if __name__ == "__main__":
    unittest.main()
