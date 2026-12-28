#!/usr/bin/env python3
"""Check WUHB directory entries, RPX machine type, metadata and TGA payloads."""
import argparse
import gzip
import hashlib
from pathlib import Path
import struct

def check(ok, message):
    if not ok:
        raise ValueError(message)

def verify(path, original=None):
    data = path.read_bytes()
    magic, size, dh, dhn, dt, dtn, fh, fhn, ft, ftn, base = struct.unpack_from(">4sI9Q", data)
    check(magic == b"WUHB" and size == 80, "invalid header")
    check(size <= base <= dh < dh+dhn <= dt < dt+dtn <= fh < fh+fhn <= ft < ft+ftn == len(data),
          "metadata bounds")
    files = {}
    i = ft
    while i < ft+ftn:
        parent, _, offset, length, _, n = struct.unpack_from(">IIQQII", data, i)
        check(parent + 24 <= dtn and i+32+n <= ft+ftn, "invalid metadata")
        dn = struct.unpack_from(">I",data,dt+parent+20)[0]
        check(parent+24+dn <= dtn, "directory name")
        folder = data[dt+parent+24:dt+parent+24+dn].decode()
        name = folder + "/" + data[i+32:i+32+n].decode()
        check(base+offset+length <= dh and length and name not in files, name)
        files[name] = data[base+offset:base+offset+length]
        i += 32 + ((n+3) & ~3)
    check(i==ft+ftn, "file table alignment")
    rpx = files["code/root.rpx"]
    check(rpx[:6] == b"\x7fELF\x01\x02" and struct.unpack_from(">H",rpx,18)[0] == 20,
          "expected big-endian ELF32 PowerPC")
    if original:
        check(original.read_bytes() == rpx, "RPX does not match linker output")
    labels = (b"Moonlight Wii U | Test 01", b"Moonlight Wii U | NG Relay 1", b"Moonlight Ultimate | RC1",
              b"Moonlight Ultimate | RC2", b"Moonlight Ultimate | RC3", b"Moonlight Ultimate | RC3.1", b"WarpU | RC3.2", b"WarpU | RC3.2.1", b"WarpU | RC3.3", b"WarpU | RC3.4", b"WarpU | RC3.5", b"WarpU | RC3.5.1", b"WarpU | RC3.5.2", b"WarpU | RC3.6", b"WarpU | RC3.7", b"WarpU | RC3.8", b"WarpU | RC3.9", b"WarpU | RC3.9.1", b"WarpU | RC3.9.2", b"WarpU | RC3.9.3", b"WarpU | RC3.9.4", b"WarpU | RC3.9.5", b"WarpU | RC3.9.6", b"WarpU | RC3.9.7", b"WarpU | RC3.9.8", b"WarpU | RC3.9.9")
    meta = files["meta/meta.ini"].rstrip(b"\0").splitlines()
    check(any(b"longname="+label in meta for label in labels), "metadata version")
    if b"longname=Moonlight Ultimate | RC3.1" in meta:
        check(b"shortname=Moonlight RC3.1" in meta, "short name")
    if b"longname=WarpU | RC3.2" in meta:
        check(b"shortname=WarpU RC3.2" in meta, "short name")
    if b"longname=WarpU | RC3.2.1" in meta:
        check(b"shortname=WarpU RC3.2.1" in meta, "short name")
    if b"longname=WarpU | RC3.3" in meta:
        check(b"shortname=WarpU RC3.3" in meta, "short name")
    if b"longname=WarpU | RC3.4" in meta:
        check(b"shortname=WarpU RC3.4" in meta, "short name")
    if b"longname=WarpU | RC3.5" in meta:
        check(b"shortname=WarpU RC3.5" in meta, "short name")
    if b"longname=WarpU | RC3.5.1" in meta:
        check(b"shortname=WarpU RC3.5.1" in meta, "short name")
    for version in (b"RC3.5.2", b"RC3.6", b"RC3.7", b"RC3.8", b"RC3.9", b"RC3.9.1", b"RC3.9.2", b"RC3.9.3", b"RC3.9.4", b"RC3.9.5", b"RC3.9.6", b"RC3.9.7", b"RC3.9.8", b"RC3.9.9"):
        if b"longname=WarpU | "+version in meta:
            check(b"shortname=WarpU "+version in meta, "short name")
    for image in ("iconTex", "bootTvTex", "bootDrcTex"):
        raw = gzip.decompress(files["meta/"+image+".tga.gz"])
        w,h = struct.unpack_from("<HH",raw,12)
        check(w and h and len(raw)>18, "invalid TGA")
    print(hashlib.sha256(data).hexdigest(), path.name)
    print("Validated", ", ".join(sorted(files)))
    return meta

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("wuhb", type=Path)
    parser.add_argument("--rpx", type=Path)
    args = parser.parse_args()
    verify(args.wuhb, args.rpx)
