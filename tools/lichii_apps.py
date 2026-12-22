#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Generate a private, review-only copy of Sunshine's Windows application list."""
import argparse
import json
import os
from pathlib import Path, PureWindowsPath
import re
import stat
import unicodedata

PREFIX = "Switch - "
FORMATS = {".nro", ".xci", ".nsp"}
DEVICE = re.compile(r"(?:CON|PRN|AUX|NUL|COM[1-9¹²³]|LPT[1-9¹²³])", re.I)


def windows_path(raw):
    """Keep arguments literal across JSON, Sunshine variable expansion and Windows."""
    p = PureWindowsPath(raw)
    if not p.is_absolute() or not re.fullmatch("[a-zA-Z]:", p.drive):
        raise ValueError("Use an absolute local path with a Windows drive letter.")
    for part in p.parts[1:]:
        if (part.endswith((" ", ".")) or not part.isprintable()
                or any(c in part for c in '<>:"|?*%$&^!')
                or DEVICE.fullmatch(part.split(".")[0].rstrip())):
            raise ValueError('Unsafe path. Remove device names, .., quotes and shell or variable syntax.')
    return p


def local_path(p):
    # The host must be able to launch every resulting command as written.
    if os.name != "nt":
        raise ValueError("Run this tool on the Windows PC that runs Lichii.")
    from ctypes import windll
    if windll.kernel32.GetDriveTypeW(p.anchor) not in (2, 3):  # removable, fixed
        raise ValueError("Use a local fixed or removable drive.")
    return Path(p)


def checked(p, kind="file"):
    disk = local_path(p)
    for node in [*reversed(disk.parents), disk]:
        if kind == "output" and node == disk:
            break
        info = node.lstat()
        if stat.S_ISLNK(info.st_mode) or getattr(info, "st_file_attributes", 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT:
            raise ValueError("Links, junctions and reparse points are unsupported.")
    if kind == "directory" and not disk.is_dir():
        raise ValueError("Expected a games directory.")
    if kind == "file" and not disk.is_file():
        raise ValueError("Expected a regular file.")
    return disk


def json_path(raw, kind):
    p = PureWindowsPath(raw)
    if not p.drive and not p.root:
        p = PureWindowsPath(Path.cwd()) / p
    if p.suffix.lower() != ".json":
        raise ValueError("Use a .json file for the application list.")
    return checked(windows_path(p), kind)


def unique_object(pairs):
    obj = dict(pairs)
    if len(obj) != len(pairs):
        raise ValueError("The merge file contains duplicate object keys.")
    return obj


def app_name(title):
    title = title.strip()
    if not title or not title.isprintable() or any(c in title for c in '"$%'):
        raise ValueError("Give each game a printable title without double quotes, $ or %.")
    name = PREFIX + title
    if len(name.encode("utf-8")) > 255:
        raise ValueError("Title too long for WarpU. Use --named-game with a shorter title.")
    return name


def key(name):
    return unicodedata.normalize("NFC", name.strip()).casefold()


def entries(opts):
    games = [(None, path) for path in opts.game] + opts.named_game
    for raw in opts.directory:
        directory = windows_path(raw)
        for child in checked(directory, "directory").iterdir():
            if child.suffix.lower() in FORMATS:
                games.append((None, directory / child.name))
    if not games:
        raise ValueError("Choose at least one .nro, .xci or .nsp file.")
    for title, path in games:
        game = windows_path(path)
        if game.suffix.lower() not in FORMATS:
            raise ValueError("Unsupported game extension. Use .nro, .xci or .nsp.")
        checked(game)
        yield app_name(game.stem if title is None else title), game


def generate(opts):
    exe, config = windows_path(opts.exe), windows_path(opts.config)
    if exe.name.lower() != "eden-cli.exe" or config.suffix.lower() != ".ini":
        raise ValueError("Provide eden-cli.exe and the separate Lichii .ini profile.")
    checked(exe)
    checked(config)
    result = {"env": {}, "apps": []}
    if opts.merge:
        text = json_path(opts.merge, "file").read_text(encoding="utf-8-sig")
        result = json.loads(text, object_pairs_hook=unique_object)
    if not isinstance(result, dict) or not isinstance(result.get("apps"), list):
        raise ValueError("The merge file needs an apps array.")
    seen = set()
    for app in result["apps"]:
        if not isinstance(app, dict) or not isinstance(app.get("name"), str) or not app["name"].strip():
            raise ValueError("Each existing application needs a name.")
        seen.add(key(app["name"]))

    additions = sorted(entries(opts), key=lambda item: key(item[0]))
    for name, game in additions:
        if key(name) in seen:
            raise ValueError("App name collision. Keep only new games or choose distinct --named-game titles.")
        seen.add(key(name))
        result["apps"].append({
            "name": name,
            "cmd": f'"{exe}" --config "{config}" -f -g "{game}"',
            "working-dir": str(exe.parent),
            "elevated": False,
            "auto-detach": False,
            "wait-all": True,
        })

    # Serialize and validate everything before exclusively creating a new file.
    data = (json.dumps(result, indent=2, ensure_ascii=False, allow_nan=False) + "\n").encode("utf-8")
    with json_path(opts.out, "output").open("xb") as output:
        output.write(data)
    return len(additions)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument("--exe", required=True, help="Absolute path to eden-cli.exe")
    parser.add_argument("--config", required=True, help="Absolute path to the Handheld .ini")
    parser.add_argument("--game", action="append", default=[], help="Absolute game path, repeatable")
    parser.add_argument("--named-game", nargs=2, action="append", default=[], metavar=("TITLE", "PATH"),
                        help="Set a custom title without the Switch prefix, repeatable")
    parser.add_argument("--directory", action="append", default=[], help="One local folder, nonrecursive")
    parser.add_argument("--merge", help="Read-only input from Sunshine apps.json or a private backup")
    parser.add_argument("--out", required=True, help="New .json review file, never overwritten")
    args = parser.parse_args(argv)
    try:
        count = generate(args)
    except FileExistsError:
        parser.error("Output already exists. Choose a new review filename.")
    except OSError as exc:
        parser.error(f"Check local paths, drive, space and permissions (OS error {exc.errno}).")
    except (ValueError, RecursionError) as exc:
        parser.error(str(exc))
    print(f"Added {count} Switch entries to a new review file. Sunshine settings are unchanged.")


if __name__ == "__main__":
    main()
