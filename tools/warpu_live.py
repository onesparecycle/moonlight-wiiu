#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Read WarpU's temporary LAN diagnostics. Never put the session code on argv."""
import argparse
import contextlib
import getpass
import hmac
import ipaddress
import json
import os
import socket
import struct
import sys
import time
import warnings

PORT = 48963
WATCH_MISSES = 10
FOLLOW_RENEW = 15
FOLLOW_GAP = 3
QA_ACTIONS = ("apply", "start", "stop", "restore", "measure", "smooth", "response",
              "quality", "inspect", "probe", "results", "testpad",
        "normal", "native", "base", "point", "linear", "gated", "lim601", "lim709", "full601", "full709", "legacy", "endref",
        "ndark", "sdark", "ngray", "sgray", "nred", "sred", "ngreen", "sgreen", "nblue", "sblue", "padlab","tap","cadence","physical","mtfpoint","mtfline","mtfgate")
ACTIONS = ("status", "up", "down", "left", "right", "l", "r", "x", "y", "b",
           "settings", "report", "help", "doctor", "lab", "games") + QA_ACTIONS


def private_ip(value):
    try:
        addr = ipaddress.IPv4Address(value)
        if str(addr) == value and any(addr in ipaddress.ip_network(net) for net in
                                      ("10.0.0.0/8", "172.16.0.0/12", "192.168.0.0/16")):
            return value
    except ValueError:
        pass
    raise argparse.ArgumentTypeError("enter the console's private LAN IPv4 address")


def read_key(fd):
    if fd is None:
        with warnings.catch_warnings():
            warnings.simplefilter("error", getpass.GetPassWarning)
            code = getpass.getpass("Session code from the console: ")
    else:
        with os.fdopen(os.dup(fd), "rb") as source:
            code = source.readline(64).decode("ascii").strip()
    raw = code.replace("-", "")
    if len(raw) != 32:
        raise ValueError
    key = bytes.fromhex(raw)
    if len(key) != 16:
        raise ValueError
    return key


class Client:
    def __init__(self, sock, key):
        self.sock, self.key, self.seq = sock, key, 0

    def _send(self, name):
        subscription = name in ("follow", "unfollow")
        if not subscription and name not in ACTIONS:
            raise ValueError
        self.seq = max(self.seq + 1, time.time_ns())
        token = struct.pack(">Q", self.seq)
        msg = (b"WF1" if subscription else b"WQ1") + token + name.encode("ascii")
        self.sock.send(msg + hmac.digest(self.key, msg, "sha256"))
        return token

    def _valid(self, packet):
        return hmac.compare_digest(hmac.digest(self.key, packet[:-32], "sha256"), packet[-32:])

    @staticmethod
    def _snapshot(data):
        snapshot = json.loads(data.decode("utf-8"))
        if not isinstance(snapshot, dict):
            raise ValueError
        return snapshot

    def request(self, name):
        tag = b"WA1" if name in ("follow", "unfollow") else b"WR1"
        token = self._send(name)
        deadline = time.monotonic() + 1.5
        while True:
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                raise socket.timeout
            self.sock.settimeout(remaining)
            reply = self.sock.recv(702)
            if not (46 <= len(reply) <= 694 and reply[:11] == tag + token and
                    reply[11] in (0, 1) and self._valid(reply)):
                continue
            return bool(reply[11]), self._snapshot(reply[12:-32])

    def execute(self, name):
        accepted, snapshot = self.request(name)
        if name not in ("status", "follow", "unfollow") and accepted:
            # Don't resend an action even if its acknowledgement was lost.
            _, snapshot = self.request("status")
        return {"action": name, "accepted": accepted, "snapshot": snapshot}

    def follow(self):
        """One lease and no status polls. Pushes and acknowledgements may reorder."""
        last = 0
        seen = False
        gap = False
        last_data = last_contact = renew = time.monotonic()
        token = None
        try:
            while True:
                now = time.monotonic()
                deadline = last_contact + (30 if seen else 4)
                if now >= deadline:
                    yield {"error": "timeout"}
                    return
                if now >= renew:
                    token = self._send("follow")
                    renew = now + FOLLOW_RENEW
                if not gap and now - last_data >= FOLLOW_GAP:
                    gap = True
                    yield {"error": "gap"}
                    continue
                wake = min(renew, deadline, deadline if gap else last_data + FOLLOW_GAP)
                self.sock.settimeout(max(0.001, wake - now))
                try:
                    packet = self.sock.recv(702)
                except socket.timeout:
                    continue
                if (len(packet) == 46 and packet[:11] == b"WA1" + token and
                        packet[11] in (0, 1) and self._valid(packet)):
                    if not packet[11]:
                        yield {"error": "push disabled"}
                        return
                    seen = True
                    last_contact = time.monotonic()
                    continue
                if not (53 <= len(packet) <= 701 and packet[:3] == b"WP1" and
                        packet[11:19] == token and self._valid(packet)):
                    continue
                seq = struct.unpack(">Q", packet[3:11])[0]
                if seq <= last:
                    continue
                snapshot = self._snapshot(packet[19:-32])
                if last and seq != last + 1 and not gap:
                    yield {"error": "gap"}
                last, gap, seen = seq, False, True
                last_data = last_contact = time.monotonic()
                yield {"action": "status", "accepted": True, "snapshot": snapshot}
        except (ConnectionRefusedError, ConnectionResetError):
            yield {"error": "timeout"}
        finally:
            if token is not None:
                with contextlib.suppress(OSError):
                    self._send("unfollow")


def commands(opt):
    if opt.stdin:
        for line in sys.stdin:
            try:
                obj = json.loads(line)
                if isinstance(obj, dict) and list(obj) == ["action"] and obj["action"] in ACTIONS:
                    yield obj["action"]
                    continue
            except (ValueError, RecursionError):
                pass
            yield None
        return
    yield "status"
    if opt.interactive:
        print("Commands:", *(a for a in ACTIONS if a not in QA_ACTIONS), "exit", file=sys.stderr)
        print("Full WarpU test only:", *QA_ACTIONS, file=sys.stderr)
        for line in sys.stdin:
            name = line.strip()
            if name in ("exit", "quit"):
                break
            yield name
    elif opt.watch:
        while True:
            time.sleep(0.5)
            yield "status"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("ip", type=private_ip)
    modes = parser.add_mutually_exclusive_group()
    modes.add_argument("--watch", action="store_true", help="poll twice per second")
    modes.add_argument("--follow", action="store_true", help="subscribe to console-approved push telemetry")
    modes.add_argument("--interactive", action="store_true", help="read one command per line")
    modes.add_argument("--stdin", action="store_true", help="read JSONL actions on stdin")
    parser.add_argument("--code-fd", type=int, help="read the session code from an inherited descriptor")
    parser.add_argument("--log", metavar="NEW.jsonl", help="also save responses to a new private file")
    opt = parser.parse_args()
    try:
        key = read_key(opt.code_fd)
    except (OSError, EOFError, ValueError, OverflowError, getpass.GetPassWarning):
        print("Use the code shown on the console, via a private terminal or --code-fd.", file=sys.stderr)
        return 2
    log = None
    try:
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
            sock.connect((opt.ip, PORT))
            client = Client(sock, key)
            if opt.log:
                fd = os.open(opt.log, os.O_CREAT | os.O_EXCL | os.O_WRONLY, 0o600)
                log = os.fdopen(fd, "w", encoding="utf-8")
            def emit(row):
                text = json.dumps(row, separators=(",", ":"), allow_nan=False)
                print(text, flush=True)
                if log:
                    print(text, file=log, flush=True)

            if opt.follow:
                with contextlib.closing(client.follow()) as rows:
                    for row in rows:
                        emit(row)
                return 1  # Normal interactive exit uses Ctrl+C.
            missed = 0
            for name in commands(opt):
                if name not in ACTIONS:
                    row = {"error": "invalid request"}
                else:
                    try:
                        row = client.execute(name)
                        missed = 0
                    except (socket.timeout, ConnectionRefusedError, ConnectionResetError):
                        # Pairing and app launch can briefly stop the console
                        # menu loop. Only watch polls again, never navigation.
                        missed += 1
                        row = {"error": "timeout"}
                emit(row)
                if missed and (not opt.watch or missed >= WATCH_MISSES):
                    return 1
    except (OSError, ValueError, RecursionError):
        print("Check the network, session and destination. Use a new log filename.", file=sys.stderr)
        return 1
    finally:
        if log:
            log.close()
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except KeyboardInterrupt:
        pass
