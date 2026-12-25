#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Run temporary, locally authorized WarpU Desktop trials over WarpU Live."""
import argparse
import getpass
import json
import os
import socket
import sys
import time
from contextlib import ExitStack

from warpu_live import Client, PORT, WATCH_MISSES, private_ip, read_key


PROFILES = {"smooth": 3000, "response": 3500, "quality": 5000}
SESSION_MS = 600000
# Only numeric fields and fixed screen names are copied to the output.
FIELDS = """v ms control qa owned paired warnings focus value blocked note target_fps kbps
            trial_s window fps decode_us p95_us draw_us queue_us audio_ms drops errors loss
            sd link run last_ms frames gap50 lost trims p95_gap_us pass""".split()
SCREENS = ("home", "stream", "live", "about", "doctor", "report")
RESULT = ("last_ms", "frames", "gap50", "lost", "trims", "p95_gap_us", "pass")


class Failure(Exception):
    """Fixed diagnostic message, never constructed from a reply."""


def filter_snapshot(raw):
    if not isinstance(raw, dict):
        raise Failure("Invalid Live response.")
    out = {k: raw[k] for k in FIELDS if type(raw.get(k)) is int
           and -2147483648 <= raw[k] <= 4294967295}
    out["key"] = ""
    out["screen"] = raw.get("screen") if raw.get("screen") in SCREENS else "other"
    return out


class Mock:
    """A virtual console with a clock. No contacts, files or wall-clock sleeps."""
    def __init__(self):
        self.now = 0
        self.started = None
        self.preset = None
        self.s = dict.fromkeys(FIELDS, 0)
        self.s.update(v=1, screen="home", qa=1, control=1, paired=1, blocked=-1,
                      focus=-1, target_fps=60, kbps=3500, trial_s=-2, link=-1)

    def monotonic(self):
        return self.now

    def sleep(self, seconds):
        self.now += seconds

    def request(self, name):
        s = self.s
        s["ms"] = int(self.now * 1000)
        if self.started is not None:
            elapsed = int(self.now - self.started)
            s.update(screen="stream", owned=1, paired=1, trial_s=min(elapsed, 75),
                     window=elapsed, fps=60, decode_us=4000, p95_us=5200,
                     draw_us=1800, queue_us=900, audio_ms=23)
        before = dict(s)
        if name == "probe":
            s.update(sd=1, link=0)
        elif name in PROFILES:
            self.preset = name
            s.update(kbps=PROFILES[name])
        elif name == "start" and self.preset and self.started is None:
            self.started = self.now
        elif name == "stop" and self.started is not None:
            self.started = None
            good = before["trial_s"] >= 75
            s.update(screen="home", owned=0, paired=0, trial_s=-2, window=0,
                     fps=0, decode_us=0, p95_us=0, draw_us=0, queue_us=0, audio_ms=0,
                     run=s["run"] + 1, last_ms=60000 if good else 0,
                     frames=3590 if good else 0, p95_gap_us=17500)
            s["pass"] = int(good)
        elif name == "restore":
            self.preset = None
            s.update(kbps=3500)
        elif name not in ("results", "status"):
            return False, before
        return True, before


class Driver:
    def __init__(self, client, emit, clock=time):
        self.client, self.emit, self.clock = client, emit, clock
        self.simulated = isinstance(client, Mock)
        self.cycle, self.profile = 0, ""
        self.authorized = self.started = self.stop_sent = False
        self.last_ms = self.run = 0
        self.output_failed = False

    def row(self, **row):
        row.update(simulated=self.simulated, mock=self.simulated,
                   profile=self.profile, cycle=self.cycle)
        if not self.output_failed:
            try:
                self.emit(row)
            except OSError:
                # A full disk or closed pipe must not block ownership checks
                # or sending the one permitted cleanup command.
                self.output_failed = True
                raise

    def ask(self, action):
        # request() returns a snapshot taken BEFORE dispatch. Never replay a
        # mutating command if the acknowledgement is lost or printing fails.
        # Mark an in-flight Start before sending. A timeout or Ctrl+C can
        # arrive after the console accepted it. Only a verified matching
        # stream can be stopped by cleanup, even with no acknowledgement.
        if action == "start":
            self.started = True
        try:
            ok, raw = self.client.request(action)
        except (socket.timeout, ConnectionRefusedError, ConnectionResetError):
            self.row(action=action, error="timeout")
            if action == "status":
                return None
            raise Failure("Action timed out. Check the console before doing anything else.")
        if action == "start" and not ok:
            self.started = False
        s = filter_snapshot(raw)
        self.row(action=action, accepted=bool(ok), snapshot=s)
        if not ok:
            raise Failure("Console rejected the command. Check Home, pairing and local authorization.")
        if s.get("v") != 1 or s.get("qa") != 1 or s.get("control") != 1:
            raise Failure("Select Full WarpU test and confirm on the GamePad.")
        if not self.last_ms <= s.get("ms", -1) < SESSION_MS:
            raise Failure("Invalid session time. Start a fresh session.")
        self.last_ms = s["ms"]
        return s

    def wait(self, seconds, check, message):
        end = self.clock.monotonic() + seconds
        missed = 0
        while self.clock.monotonic() < end:
            s = self.ask("status")
            missed = 0 if s else missed + 1
            if missed >= WATCH_MISSES:
                raise Failure("No replies. Check whether Live is still open.")
            if s and check(s):
                return s
            self.clock.sleep(1)
        raise Failure(message)

    def ready(self):
        def at_home(s):
            if s["screen"] not in ("live", "about", "home"):
                raise Failure("Return to Home with no active stream.")
            return s["screen"] == "home"

        s = self.wait(20, at_home, "No Home status. Check the code, session and subnet.")
        if s.get("owned") != 0 or s.get("paired") != 1 or s.get("run", -1) < 0:
            raise Failure("First connect to a paired Sunshine computer with Desktop available.")
        self.run = s["run"]
        self.authorized = True
        self.ask("probe")
        s = self.wait(6, lambda r: r.get("sd") in (-1, 1) and r.get("link", -1) >= 0,
                      "Incomplete SD or local network check.")
        if s["sd"] != 1 or s["link"] != 0:
            raise Failure("Check SD write access and the local network in Doctor.")
        return s

    def stop(self):
        self.stop_sent = True
        try:
            self.ask("stop")
        except (Failure, KeyboardInterrupt, OSError):
            # A missing acknowledgement can still mean teardown is underway.
            # Give Home time to return before the single restore attempt.
            self.wait(10, lambda s: s["screen"] == "home" and s.get("owned") == 0,
                      "Cannot confirm teardown. Check the console.")
            raise
        self.wait(15, lambda s: s["screen"] == "home" and s.get("owned") == 0
                  and s.get("run") == self.run + 1, "No confirmed end of the trial.")
        self.started = False
        self.run += 1

    def trial(self, last):
        if last["screen"] != "home" or last.get("owned") != 0 or last.get("run") != self.run:
            raise Failure("Home or trial state changed. Check the console.")
        if SESSION_MS - last["ms"] < 125000:
            raise Failure("Too little time left for a trial. Open a new session.")
        self.stop_sent = False
        self.ask(self.profile)
        self.ask("start")
        seen = False

        def complete(s):
            nonlocal seen
            if s.get("run") != self.run or (seen and s["screen"] != "stream"):
                raise Failure("The stream ended early. Check the console.")
            if s["screen"] == "home":
                return False
            if s["screen"] != "stream" or s.get("owned") != 1:
                raise Failure("A different stream is active. Check the console.")
            if s.get("target_fps") != 60 or s.get("kbps") != PROFILES[self.profile]:
                raise Failure("The requested preset was not applied.")
            seen = True
            return s.get("trial_s", -2) >= 75

        self.wait(100, complete, "No complete 75-second trial within 100 seconds.")
        self.stop()
        result = self.ask("results")
        if (result["screen"] != "home" or result.get("owned") != 0 or
                result.get("run") != self.run or any(result.get(k, -1) < 0 for k in RESULT)):
            raise Failure("Results missing or stale. Check the local report.")
        return result

    def cleanup(self):
        if not self.authorized:
            return
        try:
            if self.started and not self.stop_sent:
                # A local user may have ended the test and opened a different
                # app. Verify current ownership before interrupting anything.
                def resolved(s):
                    return s["screen"] != "home" or s.get("run") != self.run
                s = self.wait(10, resolved, "Cannot confirm ownership. Check the GamePad.")
                if (s["screen"] == "stream" and s.get("owned") == 1 and s.get("run") == self.run
                        and s.get("target_fps") == 60 and s.get("kbps") == PROFILES[self.profile]):
                    self.stop()
        finally:
            self.ask("restore")

    def execute(self, profiles, cycles):
        passed = True
        try:
            last = self.ready()
            for self.cycle in range(1, cycles + 1):
                for self.profile in profiles:
                    last = self.trial(last)
                    passed &= (last["pass"] == 1 and last["last_ms"] == 60000 and
                               3594 <= last["frames"] <= 3606 and 0 < last["p95_gap_us"] <= 20000 and
                               not (last["gap50"] or last["lost"] or last["trims"]))
        except BaseException:
            try:
                self.cleanup()
            except (Failure, OSError, ValueError, RecursionError):
                print("Cleanup unconfirmed. Verify the stream and settings on the GamePad.", file=sys.stderr)
            raise
        self.cleanup()
        return 0 if passed else 3


def main(args=None):
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("ip", nargs="?", type=private_ip)
    p.add_argument("--profiles", default=",".join(PROFILES), help="comma-separated smooth,response,quality")
    p.add_argument("--cycles", type=int, default=1, help="repeat the selection, up to six total trials")
    p.add_argument("--log", metavar="NEW.jsonl", help="create a private log, never overwrite a file")
    p.add_argument("--mock", action="store_true", help="simulated runs, no connection or code")
    p.add_argument("--code-fd", type=int, help="read the temporary code from a private descriptor")
    opt = p.parse_args(args)
    profiles = opt.profiles.split(",")
    if len(set(profiles)) != len(profiles) or not all(k in PROFILES for k in profiles):
        p.error("choose each of smooth,response,quality at most once")
    if not 1 <= opt.cycles * len(profiles) <= 6:
        p.error("choose between one and six trials per session")
    if (opt.mock and (opt.ip or opt.code_fd is not None)) or (not opt.mock and not opt.ip):
        p.error("use either --mock alone or a private console IPv4 address")
    try:
        with ExitStack() as stack:
            log = None
            if opt.log:
                fd = os.open(opt.log, os.O_CREAT | os.O_EXCL | os.O_WRONLY, 0o600)
                log = stack.enter_context(os.fdopen(fd, "w", encoding="utf-8"))
            if opt.mock:
                print("SIMULATED. No hardware was tested.", file=sys.stderr)
                client = Mock()
                clock = client
            else:
                key = read_key(opt.code_fd)
                sock = stack.enter_context(socket.socket(socket.AF_INET, socket.SOCK_DGRAM))
                sock.connect((opt.ip, PORT))
                client, clock = Client(sock, key), time

            def emit(row):
                text = json.dumps(row, separators=(",", ":"), allow_nan=False)
                if log:
                    print(text, file=log, flush=True)
                print(text, flush=True)

            rc = Driver(client, emit, clock).execute(profiles, opt.cycles)
            print("Trials complete." if not rc else "Completed with failed performance criteria.", file=sys.stderr)
            return rc
    except KeyboardInterrupt:
        print("Interrupted. Verify the stream stopped and restore succeeded on the console.", file=sys.stderr)
        return 130
    except Failure as err:
        print(str(err), file=sys.stderr)
    except (OSError, EOFError, ValueError, OverflowError, RecursionError, getpass.GetPassWarning):
        print("Check the session code, connection and new log destination. Inspect the console.", file=sys.stderr)
    return 1


if __name__ == "__main__":
    sys.exit(main())
