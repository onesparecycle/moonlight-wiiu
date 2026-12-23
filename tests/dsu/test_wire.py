#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Build the portable wire module and compare it with independent DSU v1001 vectors."""
import ctypes as c
import os
from pathlib import Path
import shlex
import struct
import subprocess
import tempfile
import zlib

IGNORE, VERSION, PORT, PAD, MOTOR_PROBE = range(5)
MAC = bytes.fromhex("02 57 49 49 55 01")


class Sample(c.Structure):
    _fields_ = [
        ("buttons", c.c_uint16), ("home", c.c_bool),
        ("lx", c.c_uint8), ("ly", c.c_uint8), ("rx", c.c_uint8), ("ry", c.c_uint8),
        ("touching", c.c_bool), ("touch_id", c.c_uint8),
        ("x", c.c_uint16), ("y", c.c_uint16),
        ("accel", c.c_float * 3), ("gyro", c.c_float * 3),
    ]


def seal(raw):
    crc = zlib.crc32(raw[:8] + bytes(4) + raw[12:])
    return raw[:8] + struct.pack("<I", crc) + raw[12:]


def request(kind, body=b"", magic=b"DSUC", version=1001, length=None):
    if length is None:
        length = len(body) + 4
    return seal(struct.pack("<4sHHIII", magic, version, length, 0,
                            0x12345678, 0x100000 + kind) + body)


def exercise(lib):
    lib.dsu_parse.argtypes = [c.c_void_p, c.c_size_t]
    lib.dsu_parse.restype = c.c_int
    lib.dsu_reply.argtypes = [c.c_void_p, c.c_int, c.POINTER(Sample), c.c_uint32, c.c_uint64]
    lib.dsu_reply.restype = c.c_size_t

    def parse(packet):
        data = c.create_string_buffer(b"!" + packet, len(packet) + 1)
        result = lib.dsu_parse(c.byref(data, 1), len(packet))
        assert data.raw == b"!" + packet
        return result

    def reply(kind, sample=None):
        data = c.create_string_buffer(b"!" * 102, 102)
        n = lib.dsu_reply(c.byref(data, 1), kind, sample, 0x12345678, 0x0102FEEDDEADBEEF)
        assert n <= 100 and data.raw[0] == 33 and data.raw[n + 1:] == b"!" * (101 - n)
        packet = data.raw[1:n + 1]
        if n:
            assert seal(packet) == packet
        return packet

    # Lichii-style version query, four-port discovery and all-pad subscription.
    queries = [
        "44535543e9030400c9bc7bb77856341200001000",
        "44535543e9030c003db24d2878563412010010000400000000010203",
        "44535543e9030c003837647178563412020010000000000000000000",
    ]
    for kind, vector in enumerate(queries, start=1):
        wire = bytes.fromhex(vector)
        assert parse(wire) == kind
        assert parse(wire + b"\0") == IGNORE
        for i in range(len(wire)):
            assert parse(wire[:i]) == IGNORE
            bad = bytearray(wire)
            bad[i] ^= 0x10
            assert parse(bytes(bad)) == IGNORE
    # Unofficial MotorInfo sends the eight-byte controller ID, not motor data.
    # An emulator may probe all four slots even when only slot 0 exists.
    for slot in range(4):
        probe = request(0x10001, bytes((1, slot)) + bytes(6))
        assert parse(probe) == MOTOR_PROBE
        assert parse(probe[:-1]) == IGNORE
        assert parse(probe[:-1] + b"\x80") == IGNORE
    assert parse(request(0x10001, bytes(8))) == MOTOR_PROBE
    assert parse(request(0x10001, bytes((2, 0)) + MAC)) == MOTOR_PROBE
    for bad in (bytes(7), bytes(9), bytes((4, 0)) + bytes(6), bytes((1, 4)) + bytes(6)):
        assert parse(request(0x10001, bad)) == IGNORE
    assert parse(request(0x10002, bytes(9) + b"\xff")) == IGNORE
    assert not reply(MOTOR_PROBE)
    assert lib.dsu_parse(None, 28) == IGNORE
    assert lib.dsu_parse(None, -1) == IGNORE
    for bad in (request(0, version=1000), request(0, magic=b"DSUS"),
                request(0, length=65535), request(0, b"\0"), request(3),
                request(1, bytes(4)), request(1, bytes(5)),
                request(1, struct.pack("<IBB", 2, 0, 4)),
                request(1, struct.pack("<IB", 1, 1)),
                request(1, struct.pack("<IB", 0xffffffff, 0)),
                request(2, bytes(7)), request(2, bytes(9))):
        assert parse(bad) == IGNORE
    for count in range(1, 5):
        body = struct.pack("<I", count) + bytes(reversed(range(count)))
        assert parse(request(1, body)) == PORT
    for flags, slot, mac, kind in [
        (0, 3, bytes(6), PAD), (1, 0, bytes(6), PAD), (1, 1, MAC, IGNORE),
        (2, 3, MAC, PAD), (2, 0, bytes(6), IGNORE), (3, 0, MAC, PAD),
        (3, 0, bytes(6), IGNORE), (3, 2, MAC, IGNORE), (4, 0, MAC, IGNORE),
    ]:
        assert parse(request(2, bytes([flags, slot]) + mac)) == kind

    # Expected replies generated from the documented field order with struct + zlib.
    assert reply(VERSION).hex() == "44535553e9030600192bb7605749495500001000e903"
    assert reply(PORT).hex() == "44535553e90310005460b74e5749495501001000000202020257494955010000"
    active = Sample(0xa595, True, 0, 255, 1, 128, True, 99, 1919, 941,
                    (1, -1, .5), (-12.5, 145.5, 3.75))
    assert reply(PAD, active).hex() == (
        "44535553e903540020b70f945749495502001000000202020257494955010001"
        "7856341295a5010000ff0180ff0000ffff00ff0000ff00ff01637f07ad030000"
        "00000000efbeaddeedfe02010000803f000080bf0000003f000048c10080114300007040")
    active.touching = False
    assert reply(PAD, active)[56:68] == bytes(12)
    assert not reply(IGNORE) and not reply(99) and not reply(PAD)
    assert not lib.dsu_reply(None, VERSION, None, 0, 0)
    for i in range(16):
        neutral = Sample(1 << i, False, 128, 128, 128, 128)
        data = reply(PAD, neutral)
        assert data[36:38] == struct.pack("<H", 1 << i)
        assert data[38:44] == bytes([0, 0, 128, 128, 128, 128])
        expected = bytearray(12)
        if i >= 4:
            expected[7 - i if i < 8 else 19 - i] = 255
        assert data[44:56] == expected


if __name__ == "__main__":
    src = Path(__file__).resolve().parents[2] / "src/wiiu/dsu_wire.c"
    with tempfile.TemporaryDirectory() as tmp:
        libpath = Path(tmp) / "wire.so"
        subprocess.run([os.environ.get("CC", "cc"), "-std=c11", "-Wall", "-Wextra",
                        "-Werror", "-fPIC", "-shared", *shlex.split(os.environ.get("CFLAGS", "")),
                        str(src), "-o", str(libpath)], check=True)
        exercise(c.CDLL(str(libpath)))
    print("DSU wire tests passed")
