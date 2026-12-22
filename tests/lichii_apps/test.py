# SPDX-License-Identifier: GPL-3.0-or-later
"""Run the CLI with temporary files and a disposable Windows drive mapping."""
import contextlib
import io
import json
import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import lichii_apps as tool


class AppList(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name).resolve()
        self.map = patch.object(tool, "local_path", self.disk)
        self.map.start()
        self.addCleanup(self.map.stop)
        self.sample = json.loads((ROOT / "server/apps/lichii.json").read_text(encoding="utf-8"))["apps"][0]
        self.exe = self.sample["working-dir"] + r"\eden-cli.exe"
        self.cfg = r"C:\Users\YOUR_USER\AppData\Local\LichiiGamepad\warpu.ini"
        self.game = r"D:\Games\Example\game.nro"
        self.backup = r"C:\Data\original.json"
        self.out = r"C:\Data\review.json"
        self.existing = {
            "env": {"PATH": "abc"},
            "apps": [{"name": "Desktop", "detached": ["old"]}, {"name": "Steam", "elevated": True}],
            "unknown": {"preserved": 1}
        }
        for item in (self.exe, self.cfg, self.game):
            self.file(item)
        self.original = self.file(self.backup, json.dumps(self.existing).encode("utf-8-sig"))
        self.args = ["--exe", self.exe, "--config", self.cfg, "--out", self.out]

    def disk(self, path):
        return self.root / path.drive[0] / Path(*path.parts[1:])

    def file(self, raw, data=b""):
        dest = self.disk(tool.windows_path(raw))
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_bytes(data)
        return dest

    def run_cli(self, *args, bad=False):
        log = io.StringIO()
        with contextlib.redirect_stderr(log), contextlib.redirect_stdout(log):
            if bad:
                with self.assertRaises(SystemExit) as exc:
                    tool.main([*self.args, *args])
                self.assertEqual(exc.exception.code, 2)
            else:
                tool.main([*self.args, *args])
        self.assertNotIn("YOUR_USER", log.getvalue())
        self.assertNotIn(self.game, log.getvalue())
        self.assertNotIn("Traceback", log.getvalue())
        dest = self.disk(tool.windows_path(self.out))
        if not bad:
            return json.loads(dest.read_bytes())

    def test_exact_template(self):
        new = self.run_cli("--named-game", "Lichii", self.game)
        self.assertEqual(new, {"env": {}, "apps": [self.sample]})

    def test_private_merge_and_directory(self):
        folder = r"D:\Game shelf"
        for name in ("Zed (2).XCI", "Météore.NSP", "alpha.nro", "readme.txt", "nested/Extra.nro"):
            self.file(folder + "\\" + name)
        original = self.original.read_bytes()
        new = self.run_cli("--directory", folder, "--merge", self.backup, "--game", self.game)
        self.assertEqual(original, self.original.read_bytes())
        additions = new["apps"][2:]
        self.assertEqual([x["name"] for x in additions],
                         ["Switch - alpha", "Switch - game", "Switch - Météore", "Switch - Zed (2)"])
        self.assertTrue(additions[-1]["cmd"].endswith(r' -g "D:\Game shelf\Zed (2).XCI"'))
        del new["apps"][2:]
        self.assertEqual(new, self.existing)

    def test_collision_prevents_partial_write(self):
        self.file(r"D:\GAME.xci")
        for extra in [["--game", r"D:\GAME.xci"], ["--named-game", "GAME", self.game]]:
            self.run_cli("--game", self.game, *extra, bad=True)
        self.file(self.backup, b'{"apps":[{"name":"switch - Game"}]}')
        self.run_cli("--merge", self.backup, "--game", self.game, bad=True)
        self.assertFalse(self.disk(tool.windows_path(self.out)).exists())

    def test_no_overwrites(self):
        before = self.original.read_bytes()
        self.run_cli("--merge", self.backup, "--out", self.backup, "--game", self.game, bad=True)
        self.assertEqual(self.original.read_bytes(), before)
        existing = self.file(self.out, b"preserve")
        self.run_cli("--game", self.game, bad=True)
        self.assertEqual(existing.read_bytes(), b"preserve")

    def test_reject_unsafe_names_and_inputs(self):
        for name in ['a"b', "$(VAR)", "%PATH%", " ", "line\nbreak", "a" * 247, "é" * 124]:
            self.run_cli("--named-game", name, self.game, bad=True)
        self.assertEqual(len(tool.app_name("é" * 123).encode("utf-8")), 255)
        for arg in [[], ["--exe", self.cfg], ["--config", self.game], ["--game", self.exe],
                    ["--game", r"D:\missing.xci"], ["--directory", r"C:\Data"]]:
            self.run_cli(*arg, bad=True)
        for path in [r"..\relative.xci", r"D:relative.xci", r"\\server\share\g.nro",
                     r"\\?\C:\game.xci", r"C:\..\x.nsp", r"C:\NUL.xci", r"C:\name:game.nro",
                     'C:\\bad"game.xci', "D:\\line\n.nro", r"D:\$(VAR).xci", r"D:\%VAR%.xci",
                     r"C:\bad.\x.nsp", r"D:\dir\a&b.nsp", r"D:\a!b.nsp"]:
            with self.assertRaises(ValueError, msg=path):
                tool.windows_path(path)
        self.assertFalse(self.disk(tool.windows_path(self.out)).exists())

    def test_bad_json(self):
        for raw in [b"{}", b"[]", b'{"apps":{}}', b'{"apps":[{}]}', b'{"apps":[],"apps":[]}',
                    b'{"apps":[],"unknown":NaN}', b"broken", b"\x80"]:
            self.file(self.backup, raw)
            self.run_cli("--game", self.game, "--merge", self.backup, bad=True)
        self.assertFalse(self.disk(tool.windows_path(self.out)).exists())

    @unittest.skipIf(os.name == "nt", "Windows symlink privileges vary")
    def test_links_are_not_followed(self):
        linked = self.disk(tool.windows_path(r"D:\alias.xci"))
        linked.symlink_to(self.disk(tool.windows_path(self.game)))
        self.run_cli("--game", r"D:\alias.xci", bad=True)
        self.run_cli("--directory", "D:\\", bad=True)
        self.assertFalse(self.disk(tool.windows_path(self.out)).exists())


if __name__ == "__main__":
    unittest.main()
