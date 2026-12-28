# SPDX-License-Identifier: GPL-3.0-or-later
"""One camera, two panels. All timestamps here are synthetic."""
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0,str(Path(__file__).resolve().parents[2]/'tools'))
from autolab import Capture,cv,np,save,target
from optics import Pacing


def sample(fps=240, *, drop=(), obscured=(), errors=(), gaps=(), host_drop=(), tail=110):
    # Three frames of propagation. Omit a presentation by holding its predecessor.
    p=Pacing()
    for j in range((tail+3)*(fps//60)):
        i=1+j//(fps//60)
        if i in gaps:
            continue
        p.add(0,j/fps,min(tail,i-(i in host_drop)))
        v=max(1,i-3)
        p.add(1,j/fps,None if v in obscured else
              109 if v in errors and j%(fps//60)==0 else v-(v in drop))
    return p.report(1/fps)


class PacingTest(unittest.TestCase):
    def test_clean(self):
        for fps in (120,240):
            with self.subTest(fps=fps):
                d=sample(fps,host_drop=(51,),drop=(51,))
                self.assertTrue(d['valid'])
                self.assertEqual(d['camera_fps'],fps)
                self.assertEqual(d['host_unseen_ids'],[51])
                self.assertEqual(d['missing_ids'],[])
                self.assertEqual(d['longer_holds_ms'],{})
                self.assertEqual(set(d['interval_ms']),{16.67,33.33})

    def test_camera_too_slow(self):
        d=sample(60,drop=(24,))
        self.assertFalse(d['valid'])
        self.assertIn('120',d['reason'])
        self.assertEqual(d['likely_skipped_ids'],[])
        self.assertEqual(d['uncertain_ids'],[24])
        self.assertEqual(d['longer_holds_ms'],{})
        self.assertEqual(d['interval_ms'],[])

    def test_real_skip_vs_unreadable_id(self):
        d=sample(drop=(42,),obscured=(53,))
        self.assertTrue(d['valid'])
        self.assertEqual(d['missing_ids'],[42,53])
        self.assertEqual(d['likely_skipped_ids'],[42])
        self.assertEqual(d['uncertain_ids'],[53])
        self.assertEqual(d['longer_holds_ms'],{41:16.67})
        self.assertEqual(d['unread_samples'],[0,4])
        self.assertEqual(max(d['interval_ms']),33.33)

    def test_camera_gap_hides_a_code(self):
        d=sample(gaps=(46,))
        self.assertTrue(d['valid'])
        self.assertEqual(d['active_gaps'],1)
        self.assertEqual(d['missing_ids'],[43])
        self.assertEqual(d['uncertain_ids'],[43])
        self.assertEqual(d['likely_skipped_ids'],[])
        self.assertEqual(max(d['interval_ms']),16.67)

    def test_corrupt_high_id_does_not_poison_next_second(self):
        d=sample(errors=(24,),drop=(54,))
        self.assertTrue(d['valid'])
        self.assertEqual(d['unread_samples'],[0,1])
        self.assertEqual(d['likely_skipped_ids'],[54])
        self.assertEqual(d['longer_holds_ms'],{53:16.67})

    def test_insufficient_evidence_of_a_hold(self):
        d=sample(120,drop=(39,))
        self.assertTrue(d['valid'])
        self.assertEqual(d['likely_skipped_ids'],[39])
        self.assertEqual(d['longer_holds_ms'],{})
        self.assertEqual(d['uncertain_hold_ids'],[38])
        d=sample(240,drop=(39,),obscured=(37,))
        self.assertEqual(d['longer_holds_ms'],{})
        self.assertEqual(d['uncertain_hold_ids'],[38])

    def test_reject_short_or_unstable_capture(self):
        self.assertFalse(sample(tail=28)['valid'])
        self.assertFalse(sample(obscured=range(22,61))['valid'])
        self.assertFalse(sample(gaps=range(30,75,3))['valid'])
        outage=sample(gaps=range(30,50))
        self.assertEqual(outage['active_gaps'],1)
        self.assertEqual(outage['estimated_gap_samples'],80)
        self.assertFalse(outage['valid'])

    def test_analysis_and_report(self):
        c=Capture()
        for i in range(1,58):
            def board(v,mode=None):
                return cv.resize(target(mode,event=v),(480,270))
            pixels=np.hstack((board(i),board(29 if i==30 else i,'cadence')))
            for j in range(4):
                c.add((i*4+j)/240,pixels)
        r=c.result()
        self.assertTrue(r['complete'])
        self.assertEqual(r['cadence']['likely_skipped_ids'],[30])
        with tempfile.TemporaryDirectory() as td:
            out=Path(td)/'test'
            save(r,str(out))
            html=out.with_suffix('.html').read_text(encoding='utf8')
            self.assertIn('Likely skipped',html)
            self.assertIn('Uncertain',html)
            self.assertIn('240',html)


if __name__=='__main__':
    unittest.main()
