# SPDX-License-Identifier: GPL-3.0-or-later
"""Test the live sensor path without opening a network socket or a camera."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'tools'))
from field_lab import (Study, DemoConsole, DemoCamera, Driver, Failure, cv,
                       event_id, SAMPLES, target)


class Fake(DemoCamera):
    fail=None
    def show(self, board):
        super().show(board)
        mode=self.console.mode
        if mode=='base' and self.fail=='stale':
            # Right badge but an old event from the previous test.
            super().show(target(event=17))
        if mode=='lim709' and self.fail=='worse':
            if tuple(board[380,640])==(48,48,204) and event_id(cv.resize(board,(640,360))) is None:
                # The chart winner unexpectedly clips on streamed red.
                super().show(target(field='red'))
                self.view[:,:,2]=cv.convertScaleAbs(self.view[:,:,2],alpha=1.35)
        if self.fail=='esc' and mode=='base':
            raise KeyboardInterrupt
        if self.fail=='lost' and mode=='base':
            self.console.s['run']+=1
        if self.fail=='missing' and mode=='mtfgate':
            self.view[:]=0


class Field(unittest.TestCase):
    def rig(self, fail=None):
        self.console=c=DemoConsole()
        self.cam=Fake(c)
        self.cam.fail=fail
        self.log=[]
        self.driver=d=Driver(c,self.log.append,c)
        # Exercise the decision that would be displayed outside demo mode.
        d.simulated=False
        return Study(d,self.cam)

    def cleaned(self):
        self.assertTrue(self.cam.closed)
        self.assertIsNone(self.console.started)
        self.assertIsNone(self.console.preset)
        self.assertEqual([x['action'] for x in self.log].count('stop'),1)

    def test_confirm(self):
        r=self.rig().run()
        self.cleaned()
        self.assertEqual(r['settings'],dict(video_matrix='bt709',video_levels='limited'))
        self.assertEqual(r['reason'],'confirmed')
        self.assertEqual(len(r['fields']),5)
        self.assertTrue(all('candidate' in pair for pair in r['fields'].values()))
        self.assertEqual(len(r['samples']),34)
        self.assertTrue(all(s['accepted']==SAMPLES for s in r['samples']))
        self.assertEqual(len(r['spatial']),3)

    def test_bad_field_overrules_chart(self):
        r=self.rig('worse').run()
        self.cleaned()
        self.assertTrue(r['color']['confirmed'])
        self.assertTrue(r['complete'])
        self.assertEqual(r['reason'],'field_regression')
        self.assertFalse(r['settings'])

    def test_reject_stale_or_missing(self):
        for fault in ('stale','missing'):
            with self.subTest(fault=fault):
                r=self.rig(fault).run()
                self.cleaned()
                self.assertFalse(r['complete'] or r['settings'])
                self.assertTrue(r['problems'])
                self.assertEqual(r['samples'][-1]['accepted'],0)

    def test_abort(self):
        with self.assertRaises(KeyboardInterrupt):
            self.rig('esc').run()
        self.cleaned()

    def test_never_stop_a_different_stream(self):
        with self.assertRaises(Failure):
            self.rig('lost').run()
        self.assertTrue(self.cam.closed)
        self.assertNotIn('stop',[x['action'] for x in self.log])

    def test_expiry(self):
        s=self.rig()
        self.console.sleep(310)
        with self.assertRaises(Failure):
            s.run()
        self.assertNotIn('start',[x['action'] for x in self.log])
        self.assertTrue(self.cam.closed)

    def test_worker(self):
        with tempfile.TemporaryDirectory() as tmp:
            prefix=Path(tmp)/'demo'
            p=subprocess.run([sys.executable,ROOT/'tools/lab_worker.py'],input=json.dumps(
                dict(mode='demo',out=str(prefix)))+'\n',text=True,capture_output=True,timeout=60)
            self.assertEqual((p.returncode,p.stdout.strip()),(0,'RESULT OK'),p.stderr)
            data=json.loads(prefix.with_suffix('.json').read_text(encoding='utf8'))
            self.assertTrue(data['simulated'] and data['complete'])
            self.assertFalse(data['settings'])
            self.assertNotIn('settings',data['color'])
            self.assertNotIn(tmp,json.dumps(data))
            self.assertEqual(len(list(Path(tmp).iterdir())),2)
            self.assertNotIn('video_matrix =',prefix.with_suffix('.html').read_text(encoding='utf8'))


if __name__=='__main__':
    unittest.main()
