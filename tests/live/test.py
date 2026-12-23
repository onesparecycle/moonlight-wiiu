# SPDX-License-Identifier: GPL-3.0-or-later
"""Only a test build can accept loopback. No hardware, real credentials or LAN."""
import argparse
import contextlib
import hmac
import io
import json
import os
from pathlib import Path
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
def server(mode):
    child = subprocess.Popen([sys.argv[1], str(mode)],
                             stdout=subprocess.PIPE)
    try:
        code = child.stdout.readline().decode().strip()
        assert len(code) == 35
        yield code
        assert child.poll() is None
    finally:
        child.terminate()
        child.wait()
        child.stdout.close()


def packet(seq, action):
    msg = b"WQ1" + struct.pack(">Q", seq) + action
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

QA = "apply start stop restore measure smooth response quality inspect probe results testpad".split()
with server(0) as code, socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
    sock.connect(ADDRESS)
    key = bytes.fromhex(code.replace("-", ""))
    client = cli.Client(sock, key)
    assert client.request("lab") == (False, {"moves": 0})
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
