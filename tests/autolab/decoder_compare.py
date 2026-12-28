# SPDX-License-Identifier: GPL-3.0-or-later
"""Synthetic CSV checks. Each capture has 3 repeated GOPs but counts as one run."""
import csv
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools'))
import decoder_report as lab


def capture(path, offset, *, expanded=False, extended=False, stop=None, tv=1080,
            change=None, size=1000, failure=None):
    profiles = ['480p60','720p60','900p60','1080p30','1080p60']
    if expanded:
        profiles = ['360p30','360p60','480p30','480p60','540p30','540p60','720p30'] + profiles[1:]
    cases = []
    for mode in ('decode','gx2','tv','mirror'):
        for name in profiles:
            cases.append((name + '-c1s1r1', mode))
            if mode == 'decode' and extended and name in ('720p60','1080p60'):
                cases.extend((name + '-' + tag, mode)
                             for tag in ('c0s1r1','c1s2r1','c1s4r1','c1s1r3'))
    with path.open('w', newline='') as stream:
        writer = csv.writer(stream)
        writer.writerow(lab.HEADER)
        for i, (clip, mode) in enumerate(cases[:stop]):
            if failure == i:
                writer.writerow([clip,mode,tv,0,9,0,0,0,0,0,'decode'])
                continue
            rows = []
            for frame in range(180):
                row = [clip,mode,tv,frame//60+1,frame%60,size+frame%60,5000,7000,8000+offset,0,'ok']
                if change:
                    change(i, frame, row)
                rows.append(row)
            wall = sum(row[8] for row in rows) + 3600
            for row in rows:
                row[9] = row[9] or wall
                writer.writerow(row)
    return path


class Comparison(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)

    def inputs(self, **kw):
        return [capture(self.root / f'private-{i}.csv', i, **kw) for i in range(3)]

    def test_suites(self):
        for expanded in (False, True):
            for extended in (False, True):
                files = self.inputs(expanded=expanded, extended=extended)
                report = lab.compare(files)
                expected = (44 if expanded else 20) + (8 if extended else 0)
                self.assertEqual(report['suite_size'], expected)
                self.assertEqual(len(report['summary']), expected)
                self.assertTrue(report['complete'])
                self.assertTrue(all(c['state'] == 'within' for c in report['profiles']))
                self.assertTrue(lab.analyze(files[0])['baseline_complete'])

    def test_stages(self):
        def change(i, frame, row):
            if i == 0:
                row[6:9] = [19000,20000,21000]
            if i in (6,12,18):
                row[8] = 36000
            if i == 4:
                row[9] = 3600000
        result = lab.compare(self.inputs(change=change))
        self.assertEqual([p['check'] for p in result['profiles']],
                         ['execute','gx2','tv','mirror','loop'])
        self.assertEqual(result['summary'][0]['over_budget'], 540)
        self.assertEqual(result['summary'][4]['median_wall_fps'], 50)

    def test_vsync_p99_and_variance(self):
        def change(i, frame, row):
            if i == 0 and frame < 3:
                row[7:9] = [20000,21000]
            if i == 1 and row[8] == 8001:
                row[8] = 18000
            if i >= 10:
                row[8] = 16670
        result = lab.compare(self.inputs(change=change))
        self.assertEqual(result['profiles'][0]['state'], 'tail')
        self.assertEqual(result['profiles'][0]['check'], 'prepare')
        self.assertEqual(result['profiles'][1]['state'], 'variable')
        self.assertEqual(result['summary'][11]['state'], 'within')
        self.assertEqual(result['summary'][11]['over_budget'], 540)

    def test_partial_and_error(self):
        files = self.inputs()
        capture(files[-1], 9, failure=6)
        result = lab.compare(files)
        self.assertEqual(result['profiles'][1]['state'], 'error')
        self.assertEqual(result['summary'][6]['statuses'], ['ok','ok','decode'])
        self.assertNotIn('median_wall_fps', result['summary'][6])
        capture(files[-1], 9, stop=6)
        result = lab.compare(files)
        self.assertFalse(result['complete'])
        self.assertEqual(result['summary'][6]['statuses'][-1], 'absent')
        self.assertTrue(all(p['state']=='incomplete' for p in result['profiles']))

    def test_reject_copies(self):
        files = self.inputs(stop=4)
        with self.assertRaises(ValueError):
            lab.compare(files[:2])
        for path in (files[0], files[-1]):
            path.write_text(files[0].read_text().replace(',5000,', ',"05000",'))
        with self.assertRaisesRegex(ValueError, 'повторяет'):
            lab.compare(files)
        with self.assertRaises(ValueError):
            lab.compare([files[0]]*3)

    def test_surface_sequence_and_versions(self):
        files = self.inputs(stop=1)
        old = self.root / 'v1.csv'
        old.write_bytes(files[0].read_bytes())
        with files[0].open() as stream:
            rows = list(csv.reader(stream))[1:]
        # A 5 ms main-loop gap does not change the duration of a submission.
        with files[0].open('w', newline='') as stream:
            writer = csv.writer(stream)
            writer.writerow(lab.HEADER_V2)
            for i, row in enumerate(rows):
                row[9] = str(8000*180+5000)
                writer.writerow(row + [i+61, i+60, 15000+5000*(i==44), 2, int(i==179)])
        case = lab.analyze(files[0])['cases'][0]
        self.assertEqual(case['output_us']['p100'], 20000)
        self.assertEqual(case['total_us']['p100'], 8000)
        with self.assertRaisesRegex(ValueError, 'версии'):
            lab.compare(files)
        with files[0].open() as stream:
            stripped = [row[:len(lab.HEADER)] for row in csv.reader(stream)]
        with old.open('w', newline='') as stream:
            csv.writer(stream).writerows(stripped)
        with self.assertRaisesRegex(ValueError, 'повторяет'):
            lab.compare([files[0], old, files[2]])
        self.assertNotIn('output_us', lab.analyze(old)['cases'][0])

    def test_conditions(self):
        files = self.inputs(stop=6)
        for opts in [dict(expanded=True),dict(extended=True),dict(tv=720),dict(size=42),dict(stop=0)]:
            capture(files[-1], 4, **opts)
            with self.assertRaises(ValueError):
                lab.compare(files)
        capture(files[-1], 4, stop=3)
        rows = files[-1].read_text().splitlines()
        for bad in (rows[:-1], rows[:1] + rows[181:] + rows[1:181], rows + rows[1:181]):
            files[-1].write_text('\n'.join(bad))
            with self.assertRaises(ValueError):
                lab.compare(files)

    def test_exports(self):
        paths = self.inputs(extended=True)
        paths.append(capture(self.root / 'private-4.csv', 4, extended=True))
        prefix = self.root / 'report'
        subprocess.run([sys.executable, lab.__file__, *paths, '--out', prefix],
                       check=True, capture_output=True)
        page = prefix.with_suffix('.html').read_text(encoding='utf8')
        raw = prefix.with_suffix('.json').read_text(encoding='utf8')
        self.assertNotIn('private-', page + raw)
        self.assertEqual(json.loads(raw)['captures'], 4)
        self.assertIn('1080p60-c1s1r3', page)
        self.assertIn('Прогонов 4', page)


if __name__ == '__main__':
    unittest.main()
