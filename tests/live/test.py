# SPDX-License-Identifier: GPL-3.0-or-later
"""Only a test build can accept loopback. No hardware, real credentials or LAN."""
import argparse
import contextlib
import hmac
import io
import json
import os
from pathlib import Path
import select
import socket
import struct
import subprocess
import sys
import tempfile
from unittest.mock import patch

sys.path.insert(0, "tools")
import warpu_live as cli

ADDRESS = ("127.0.0.2", cli.PORT)


@contextlib.contextmanager
def server(mode, push=None):
    child = subprocess.Popen([sys.argv[1], str(mode)] + ([push] if push else []),
                             stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    try:
        code = child.stdout.readline().decode().strip()
        assert len(code) == 35
        yield (code,child) if push=="step" else code
        assert child.poll() is None
    finally:
        child.stdin.close()
        child.terminate()
        child.wait()
        child.stdout.close()


def packet(seq, action, kind=b"WQ1"):
    msg = kind + struct.pack(">Q", seq) + action
    return msg + hmac.digest(key, msg, "sha256")


def silence(data, address="127.0.0.1"):
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as probe:
        probe.bind((address, 0))
        probe.connect(ADDRESS)
        probe.settimeout(0.06)
        probe.send(data)
        try:
            probe.recv(1024)
        except socket.timeout:
            return
        raise AssertionError("unexpected reply")


assert cli.private_ip("172.31.0.1")
for ip in ("127.0.0.2", "172.32.0.1", "example.invalid", "10.1.1.01"):
    try:
        cli.private_ip(ip)
    except argparse.ArgumentTypeError:
        continue
    raise AssertionError("unexpected destination")

QA = "apply start stop restore measure smooth response quality inspect probe results testpad normal native base point linear gated lim601 lim709 full601 full709 legacy endref ndark sdark ngray sgray nred sred ngreen sgreen nblue sblue padlab tap cadence physical mtfpoint mtfline mtfgate".split()
with server(0) as code, socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
    sock.connect(ADDRESS)
    key = bytes.fromhex(code.replace("-", ""))
    client = cli.Client(sock, key)
    assert client.request("lab") == (False, {"moves": 0})
    assert client.request("follow") == (False, {})
    for action in QA:
        assert client.request(action) == (False, {"moves": 0})
    assert client.request("status") == (True, {"moves": 0})
    stale = packet(1, b"lab")

with server(1) as code, socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
    sock.connect(ADDRESS)
    key = bytes.fromhex(code.replace("-", ""))
    silence(stale)
    silence(packet(1, b"lab"), "127.0.1.1")
    silence(packet(1, b"lab"), "127.0.0.2")
    silence(packet(1, b"lab\0"))
    silence(packet(1, b"launch"))
    silence(packet(1, b"settings") + b"extra")
    silence(packet(1, b"lab")[:-1])
    silence(packet(0, b"lab"))
    client = cli.Client(sock, key)
    assert client.request("lab") == (True, {"moves": 0})
    silence(packet(client.seq, b"lab"))
    assert client.request("doctor") == (False, {"moves": 1})
    for action in QA:
        assert client.request(action) == (False, {"moves": 1})
    assert client.execute("lab") == {"accepted": True, "action": "lab", "snapshot": {"moves": 2}}

    # Exercise the actual CLI parser, hidden descriptor input, log and JSONL.
    with tempfile.TemporaryDirectory() as d:
        path = Path(d, "watch.jsonl")
        read, write = os.pipe()
        os.write(write, (code + "\n").encode())
        os.close(write)
        output = io.StringIO()
        data = '{"action":"lab"}\n{"action":"bad"}\ninvalid\n{"action":"status"}\n'
        args = ["warpu_live.py", ADDRESS[0], "--stdin", "--code-fd", str(read), "--log", str(path)]
        with patch.object(cli, "private_ip", str), patch.object(sys, "argv", args), \
             patch.object(sys, "stdin", io.StringIO(data)), contextlib.redirect_stdout(output):
            assert cli.main() == 0
        os.close(read)
        assert not path.stat().st_mode & 0o077
        assert code not in output.getvalue() and key.hex() not in output.getvalue().lower()
        assert path.read_text() == output.getvalue()
        rows = [json.loads(row) for row in output.getvalue().splitlines()]
        assert rows[0]["accepted"] and rows[0]["snapshot"] == {"moves": 3}
        assert rows[1] == rows[2] == {"error": "invalid request"}
        assert rows[3]["action"] == "status"

with server(2) as code, socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
    sock.connect(ADDRESS)
    key = bytes.fromhex(code.replace("-", ""))
    client = cli.Client(sock, key)
    for action in (b"launch", b"save", b"quit", b"reset", b"repeat", b"docs"):
        silence(packet(1, action))
    for i, action in enumerate(QA):
        assert client.request(action) == (True, {"moves": i})
    assert client.request("lab") == (True, {"moves": len(QA)})
    assert client.request("doctor") == (False, {"moves": len(QA)+1})

# A handshake or a slow PC launch can outlast an individual watch request.
# Script timeouts so this also tests retry limits without long sleeps.
with tempfile.TemporaryDirectory() as d:
    path = Path(d, "watch.jsonl")
    args = ["warpu_live.py", "192.168.10.2", "--watch", "--log", str(path)]
    output = io.StringIO()
    status = {"action": "status", "accepted": True, "snapshot": {"window": 1}}
    replies = [socket.timeout] * 9 + [status] + [ConnectionRefusedError] * 10
    with patch.object(sys, "argv", args), patch.object(cli, "read_key", return_value=key), \
         patch.object(cli.socket, "socket"), patch.object(cli.time, "sleep"), \
         patch.object(cli.Client, "execute", side_effect=replies) as execute, \
         contextlib.redirect_stdout(output):
        assert cli.main() == 1
        assert execute.call_count == len(replies)
        assert all(args == ("status",) for args, _ in execute.call_args_list)
    assert output.getvalue() == path.read_text()
    rows = [json.loads(row) for row in output.getvalue().splitlines()]
    assert rows[9] == status and rows.count({"error": "timeout"}) == 19

args = ["warpu_live.py", "192.168.10.2", "--stdin"]
with patch.object(sys, "argv", args), patch.object(cli, "read_key", return_value=key), \
     patch.object(sys, "stdin", io.StringIO('{"action":"right"}\n')), \
     patch.object(cli.socket, "socket"), patch.object(cli.Client, "request", side_effect=socket.timeout) as req, \
     contextlib.redirect_stdout(io.StringIO()):
    assert cli.main() == 1
    req.assert_called_once_with("right")

print("PASS live transport, expiry, subnet, authentication, replay, permissions, CLI and bounded watch")

# Distinct source ports model a dedicated recorder and a separate QA client.
with server(2, "step") as (code, child), socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sub, \
        socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as other:
    key = bytes.fromhex(code.replace("-", ""))
    for channel in (sub, other):
        channel.connect(ADDRESS)
        channel.settimeout(0.5)

    def advance(op, ms):
        child.stdin.write(f"{op} {ms}\n".encode())
        child.stdin.flush()
        assert child.stdout.readline() == b"ok\n"

    def quiet():
        assert not select.select([sub, other], [], [], 0)[0]

    def read_packet(channel, kind, seq, content):
        msg = kind + struct.pack(">Q", seq) + content
        assert channel.recv(1024) == msg + hmac.digest(key, msg, "sha256")

    def lease(ms, seq, name=b"follow", channel=sub):
        channel.send(packet(seq, name, b"WF1"))
        advance("t", ms)
        read_packet(channel, b"WA1", seq, b'\x01{}')

    def push(ms, seq, token, channel=sub):
        advance("p", ms)
        read_packet(channel, b"WP1", seq, struct.pack(">Q", token) + b'{"ok":1}')
        quiet()

    advance("p", 0)
    quiet()  # local consent without a subscriber
    for datagram in (packet(1, b"follow"), packet(1, b"apply", b"WF1"),
                     packet(1, b"follow", b"WF1")[:-1], packet(1, b"follow:x", b"WF1")):
        sub.send(datagram)
        advance("t", 0)
        advance("p", 0)
        quiet()
    lease(1, 100)
    push(1, 1, 100)
    # A subscriber can neither block ordinary lower sequence numbers nor
    # redirect a push with a larger request from a different port.
    other.send(packet(1, b"apply"))
    advance("t", 5)
    read_packet(other, b"WR1", 1, b'\x01{"ok":1}')
    for name in (b"follow", b"unfollow"):
        other.send(packet(999, name, b"WF1"))
        advance("t", 8)
        quiet()
    lease(100, 101)
    advance("p", 1000)
    quiet()
    push(1001, 2, 101)
    lease(1050, 102, b"unfollow")
    lease(1100, 103, channel=other)
    advance("p", 2000)
    quiet()
    push(2001, 3, 103, other)
    advance("n", 3100)
    advance("b", 3100)
    quiet()
    push(10000, 4, 103, other)  # missed timeslots are never replayed
    advance("p", 10001)
    quiet()
    lease(16100, 104, channel=other)
    push(45099, 5, 104, other)
    other.send(packet(104, b"follow", b"WF1"))
    advance("t", 46099)
    advance("p", 46100)
    quiet()  # replay did not renew the 30-second lease
    lease(46101, 105)
    push(46101, 6, 105)
    advance("a", 0)
    advance("p", 48100)
    advance("a", 1)
    advance("p", 48100)
    quiet()  # revoking local consent releases the endpoint
    lease(599900, 106)
    push(599900, 7, 106)
    advance("t", 600000)
    advance("p", 601000)
    quiet()

with server(0, "push") as code, socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
    sock.connect(ADDRESS)
    key = bytes.fromhex(code.replace("-", ""))
    client = cli.Client(sock, key)
    with contextlib.closing(client.follow()) as rows:
        result = {"action": "status", "accepted": True, "snapshot": {"moves": 0}}
        assert next(rows) == result and next(rows) == result
    # Closing the reader sends unfollow immediately, freeing the lease.
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as replacement:
        replacement.connect(ADDRESS)
        follower = cli.Client(replacement, key)
        assert follower.request("follow") == (True, {})
        assert follower.request("unfollow") == (True, {})

print("PASS independent authenticated push, consent, pinning, expiry, wraparound and rate cap")

# Simulate a quiet period and a lease renewal. Signed acks never appear
# as telemetry. Ignore a forged push, a replay and an old lease's delayed packet.
class Feed:
    def __init__(self):
        self.now = 0
        self.commands = []
        self.pending = []

    def queue(self, msg):
        self.pending.append(msg + hmac.digest(key, msg, "sha256"))

    def send(self, data):
        assert data[:3] == b"WF1" and hmac.compare_digest(
            hmac.digest(key, data[:-32], "sha256"), data[-32:])
        self.commands.append((data[11:-32], self.now))
        if self.commands[-1][0] == b"unfollow":
            return
        token = data[3:11]
        ack = b"WA1" + token
        if len(self.commands) == 1:
            self.queue(ack + b"\x01{}")
            self.old = token
            msg = b"WP1" + struct.pack(">Q", 1) + token + b'{"ok":1}'
            self.pending.append(msg + bytes(32))
            self.queue(msg)
            self.queue(msg)
        elif len(self.commands) == 2:
            self.queue(b"WP1" + struct.pack(">Q", 12) + self.old + b'{"ok":0}')
            self.queue(b"WP1" + struct.pack(">Q", 2) + token + b'{"ok":2}')
            self.queue(b"WP1" + struct.pack(">Q", 4) + token + b'{"ok":4}')
            self.queue(ack + b"\x00{}")
        else:
            raise AssertionError("extra renew")

    def settimeout(self, delay):
        self.delay = delay

    def recv(self, size):
        if self.pending:
            return self.pending.pop(0)
        self.now += self.delay
        raise socket.timeout


feed = Feed()
args = ["warpu_live.py", "192.168.10.2", "--follow"]
output = io.StringIO()
with patch.object(sys, "argv", args), patch.object(cli, "read_key", return_value=key), \
        patch.object(cli.time, "monotonic", side_effect=lambda: feed.now), \
        patch.object(cli.socket, "socket") as mock, contextlib.redirect_stdout(output):
    mock.return_value.__enter__.return_value = feed
    feed.connect = lambda addr: None
    assert cli.main() == 1
rows = [json.loads(row) for row in output.getvalue().splitlines()]
assert [r.get("snapshot", {}).get("ok", r.get("error")) for r in rows] == [
    1, "gap", 2, "gap", 4, "push disabled"]
assert all(r["action"] == "status" and r["accepted"] for r in rows if "snapshot" in r)
assert feed.commands == [(b"follow", 0), (b"follow", 15), (b"unfollow", 15)]
print("PASS --follow renewal, signed delivery, replay filter, gaps and no per-sample polling")
