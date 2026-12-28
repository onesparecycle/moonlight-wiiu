"""Run directly from a checkout, or pass RTP_LAB=/path/to/native/harness."""
import csv
import io
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

BUILD = Path(__file__).resolve().parents[2] / "tools/network_lab/build.sh"
BASE = dict(id="clean", seed=10, frames=60, fps=60, packet_size=1024, blocks=2,
            data_shards=4, fec_percent=25, gap_us=100, delay_us=1000, jitter_us=0,
            loss_ppm=0, burst=1, reorder_ppm=0, reorder_us=0, start_seq=65533)


def case(**changes):
    return ",".join(map(str, (BASE | changes).values()))


def replay(*cases, args=()):
    return subprocess.run([exe, *args], input="\n".join([",".join(BASE), *cases, ""]),
                          text=True, capture_output=True, timeout=20)


def scenario(**changes):
    result = replay(case(**changes))
    if result.returncode:
        raise AssertionError(result.stderr)
    row, = csv.DictReader(io.StringIO(result.stdout))
    return {key: int(value) for key, value in row.items() if key != "id"}


class Replay(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        global exe
        exe = os.environ.get("RTP_LAB")
        if not exe:
            tmp = tempfile.TemporaryDirectory()
            cls.addClassCleanup(tmp.cleanup)
            exe = str(Path(tmp.name) / "rtplab")
            subprocess.run([BUILD, exe, "--sanitize"], check=True)

    def test_clean_multiblock_wrap(self):
        r = scenario()
        self.assertEqual((r["sent"], r["delivered"], r["lost"], r["recovered"]),
                         (600, 60, 0, 0))
        self.assertEqual(r["verified_bytes"], 60 * 8 * (1024 - 16))
        self.assertEqual(r["rejected"], 120)  # two surplus parity shards per frame
        self.assertEqual([r[k] for k in ("p50_us", "p95_us", "max_us")], [1800] * 3)

    def test_loss_exhaustion_and_cleanup(self):
        r = scenario(loss_ppm=1000000)
        self.assertEqual((r["dropped"], r["lost"], r["max_us"]), (600, 60, 0))
        r = scenario(fec_percent=0, loss_ppm=20000, burst=5)
        self.assertGreater(r["lost"], 0)
        self.assertEqual(r["recovered"], 0)

    def test_recoverable_loss_and_over_budget(self):
        loss = dict(blocks=1, loss_ppm=50000, frames=500)
        r = scenario(**loss)
        self.assertGreater(r["recovered"], 0)
        self.assertLessEqual(r["recovered"], r["dropped"])
        self.assertGreater(r["lost"], 0)
        self.assertEqual(r["verified_bytes"], r["delivered"] * 4 * (1024 - 16))
        self.assertGreater(scenario(**loss, burst=3)["lost"], r["lost"])

    def test_overtake_deterministic(self):
        row = case(blocks=4, reorder_ppm=125000, reorder_us=18000, jitter_us=50)
        first = replay(row, row)
        self.assertEqual(first.returncode, 0, first.stderr)
        a, b = csv.DictReader(io.StringIO(first.stdout))
        self.assertEqual(a, b)
        self.assertGreater(int(a["reordered"]), 0)
        self.assertGreater(int(a["recovered"]), 0)
        self.assertGreater(int(a["lost"]), 0)
        self.assertGreater(int(a["delivered"]), 0)

    def test_slow_path(self):
        r = scenario(delay_us=18000)
        self.assertEqual(r["late"], 60)
        self.assertEqual(r["max_us"], 18800)
        r = scenario(gap_us=2000)
        self.assertEqual(r["max_us"], 59 * 20000 + 17000 - 59 * 1000000 // 60)

    def test_schedule_and_trace(self):
        # Three sender batches, different FEC geometry, repeated call times.
        # Frame 1 is 1+2, frame 2 is 4+2, frame 3 is 2+0.
        with tempfile.TemporaryDirectory() as tmp:
            schedule, trace = Path(tmp) / "in.csv", Path(tmp) / "out.csv"
            schedule.write_text("frame,start_us,shards,fec_percent,offset_us\n"
                                + "1,0,1,200,75\n" * 3
                                + "2,16667,4,50,0\n" * 2
                                + "2,16667,4,50,850\n" * 4
                                + "3,33334,2,0,100\n" * 2)
            args = ["--schedule", schedule, "--trace", trace]
            cfg = dict(frames=3, packet_size=1392, blocks=1)
            p = replay(case(**cfg), case(**cfg, id="loss", loss_ppm=1000000), args=args)
            self.assertEqual(p.returncode, 0, p.stderr)
            clean, loss = csv.DictReader(io.StringIO(p.stdout))
            self.assertEqual((clean["sent"], clean["verified_bytes"]), ("11", str(7*1376)))
            self.assertEqual((loss["sent"], loss["lost"]), ("11", "3"))
            frames = list(csv.DictReader(io.StringIO(trace.read_text())))
            self.assertEqual(len(frames), 6)
            self.assertEqual([row["latency_us"] for row in frames[:3]], ["1075", "1950", "1200"])
            self.assertEqual([row["arrival_us"] for row in frames[:3]], ["1075", "18617", "34534"])
            for row in frames[3:]:
                self.assertEqual((row["delivered"], row["latency_us"], row["arrival_us"]),
                                 ("0", "", ""))
            self.assertEqual(replay(case(**cfg), args=args).returncode, 2)  # avoid clobbering

    def test_schedule_must_be_complete(self):
        with tempfile.TemporaryDirectory() as tmp:
            schedule = Path(tmp) / "bad.csv"
            header = "frame,start_us,shards,fec_percent,offset_us\n"
            valid = "1,1,2,0,5\n"
            for rows in [valid, header, header + valid, header + valid * 3,
                         header + valid + "2,1,2,0,5\n", header + valid + "1,1,1,0,5\n",
                         header + valid + "1,2,2,0,5\n", header + valid + "1,1,2,0,4\n",
                         header + "1,18446744073709551616,1,0,0\n",
                         header + "1,0,1,256,1\n", header + "1,0,1,0,1\x00extra\n"]:
                schedule.write_text(rows)
                p = replay(case(frames=1, blocks=1), args=["--schedule", schedule])
                self.assertEqual(p.returncode, 2, (rows, p.stderr))
            schedule.write_text(header + valid * 2)
            p = replay(case(frames=1, blocks=2), args=["--schedule", schedule])
            self.assertEqual(p.returncode, 2)

    def test_recover_first_and_last_from_parity(self):
        # Xorshift32 seed 4 drops only shard 0 for this first 3-packet frame.
        r = scenario(seed=4, frames=1, blocks=1, data_shards=1, fec_percent=200,
                     loss_ppm=100000, packet_size=1392)
        self.assertEqual((r["delivered"], r["recovered"], r["verified_bytes"]), (1, 1, 1376))

    def test_original_late_while_next_block_pending(self):
        for hold in (150, 250):
            r = scenario(seed=27, frames=1, blocks=2, data_shards=1, fec_percent=100,
                         delay_us=0, reorder_ppm=200000, reorder_us=hold, start_seq=0)
            self.assertEqual((r["delivered"], r["recovered"], r["dropped"]), (1, 1, 0))

    def test_multiple_wraps(self):
        r = scenario(packet_size=64, blocks=4, frames=7000, gap_us=0)
        self.assertEqual((r["sent"], r["delivered"], r["verified_bytes"]),
                         (140000, 7000, 7000 * 16 * 48))

    def test_invalid_inputs(self):
        for row in [case(loss_ppm=1000001), case(fps=0), case(fps="1x"),
                    case(packet_size=1025), case(blocks=5), case(burst=-1),
                    case(id="=bad"), case(frames=999999999999999999999),
                    case(data_shards=128, fec_percent=100), case(seed=2**32),
                    case(frames=36000, blocks=4, data_shards=10), case(id="a"*512), case() + ",", "x"]:
            p = replay(row)
            self.assertEqual(p.returncode, 2, (row, p.stderr))


if __name__ == "__main__":
    unittest.main()
