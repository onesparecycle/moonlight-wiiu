"""Matrix, independent event validation and Home trace replay regressions."""
import csv
from hashlib import sha256
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools/network_lab"))
import report as lab


class NetworkReport(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.runner = Path(tmp.name) / "rtplab"
        subprocess.run(["sh", lab.HERE / "build.sh", cls.runner], check=True)

    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)

    def test_matrix(self):
        out = self.root / "study"
        doc = lab.execute(out, self.runner, frames=60)
        self.assertEqual(len(doc["runs"]), 120)
        self.assertEqual(doc, json.loads((out / "report.json").read_text()))
        self.assertIn("Успевает ли кадр?", (out / "index.html").read_text(encoding="utf-8"))
        self.assertTrue(doc["simulated"])
        by_id = {(r["profile"],r["fec"]):r for r in doc["summary"]}
        self.assertEqual(by_id["clean",0]["worst_p95_us"], 800 + 10 * 113)
        self.assertEqual(by_id["clean",40]["on_time"], 180)
        self.assertGreater(by_id["three",0]["lost"], by_id["three",20]["lost"])
        self.assertGreater(by_id["busy",20]["late"], 0)
        self.assertEqual(by_id["busy",20]["lost"], 0)
        self.assertEqual(by_id["busy",0]["late"], 0)
        self.assertGreater(by_id["wide",0]["longest_miss"], 1)
        with self.assertRaises(ValueError):
            lab.execute(out, self.runner, frames=60)
        with (out / "frames.csv").open(newline="") as s:
            rows = list(csv.DictReader(s))
        rows[0]["late"] = "1"
        (out / "frames.csv").unlink()
        lab.table(out / "frames.csv", list(rows[0]), rows)
        with self.assertRaisesRegex(ValueError, "Deadline"):
            lab.check_trace(out, list(lab.scenarios(doc["source"])), doc["source"])

    def test_home(self):
        raw = ("frame,start_us,shards,fec_percent,offset_us\n" +
               "1,0,2,50,5\n" * 2 + "1,0,2,50,310\n" + "2,16900,1,200,100\n"*3).encode()
        (self.root / "schedule.csv").write_bytes(raw)
        meta = dict(schema="warpu.schedule.v1", frames=2, fps=60, packet_size=1392, udp_bytes=1440,
                    packets=6, data_packets=3, sha256=sha256(raw).hexdigest())
        path = self.root / "schedule.json"
        path.write_text(json.dumps(meta))
        doc = lab.execute(self.root / "ok", self.runner, self.root)
        self.assertEqual(len(doc["runs"]), 30)
        self.assertIsNone(doc["summary"][0]["fec"])
        self.assertEqual(doc["summary"][0]["worst_p95_us"], 5 + 2 * 116 + 800)
        for changes in (dict(sha256="0"*64), dict(fps=True), dict(udp_bytes=1392),
                        dict(packets=5), dict(data_packets=4)):
            path.write_text(json.dumps(meta | changes))
            with self.assertRaises(ValueError):
                lab.execute(self.root / "fail", self.runner, self.root)
            self.assertFalse((self.root / "fail").exists())


if __name__ == "__main__":
    unittest.main()
