# SPDX-License-Identifier: GPL-3.0-or-later
"""Deterministic checks for differential color recommendations."""
from pathlib import Path
import json
import sys
import unittest

sys.path.insert(0,str(Path(__file__).resolve().parents[2]/'tools'))
from autolab import colors, cv, evaluate, np, target
from lab_target import CELLS, MODES
from research import consensus, optimize
from color_decision import DARK, LIGHT, MeasurementError

CHART = colors(cv.resize(target(), (640, 360)))


def camera(gain=(.74,.74,.74), bias=(22,22,22), winner='lim709', offsets=None):
    board = CHART * gain + bias
    delta = dict(native=0,endref=0,base=12)
    delta[winner] = 0
    delta.update(offsets or {})
    return lambda name: np.repeat((board + delta.get(name, 16))[None], 8, axis=0)


def movie(measure):
    return evaluate({mode:[(i/2,sample) for i,sample in enumerate(measure(mode))]
                     for mode in MODES})


class DecisionTests(unittest.TestCase):
    def veto(self, result, reason):
        self.assertEqual(result['selected'], 'base')
        self.assertFalse(result['confirmed'])
        self.assertNotIn('settings',result)
        self.assertEqual(result['reason'], reason)
        json.dumps(result,allow_nan=False)

    def test_gray_patch_membership(self):
        self.assertEqual([CELLS[i] for i in DARK], [1,2,3,5,6,41])
        self.assertEqual([CELLS[i] for i in LIGHT],[47,48,54,55,56,57,58])

    def test_two_different_casts(self):
        warm = optimize(camera((.81,.67,.53),(30,14,9)))
        cool = optimize(camera((.52,.68,.8),(6,15,28)))
        result = consensus(warm,cool)
        self.assertEqual(result['selected'],'lim709')
        self.assertEqual(result['settings'],dict(video_matrix='bt709',video_levels='limited'))
        self.assertEqual(result['reason'],'confirmed')
        self.assertEqual(len(result['passes']),2)
        self.assertIsNone(result['passes'][1]['separation'])
        json.dumps(result,allow_nan=False)

    def test_disagreeing_cameras(self):
        original = optimize(camera())
        result = consensus(original, optimize(camera(winner='full601')))
        self.veto(result,'camera_disagreement')
        self.assertEqual(original['selected'],'lim709')

    def test_ties_offline_and_live(self):
        for gap in (0,1.8,2):
            measure = camera(offsets={'full601':gap})
            self.veto(optimize(measure),'ambiguous')
            result = movie(measure)
            self.assertTrue(result['valid'])
            self.assertEqual(result['decision']['reason'],'ambiguous')
            self.assertEqual(result['recommendation'],'base')
            self.assertNotIn('candidate',result)

    def test_noise_and_reference_uncertainty(self):
        self.veto(optimize(camera(offsets={'base':1.99})),'no_gain')
        self.veto(optimize(camera(offsets={'endref':5,'full709':8})),'ambiguous')
        measure = camera(offsets={'full709':4})
        def jitter(name):
            samples = measure(name)
            samples[::2] += 5
            samples[1::2] -= 5
            return samples
        self.veto(optimize(jitter),'ambiguous')

    def test_entire_pass_drift(self):
        count=0
        measure=camera()
        def step(name):
            nonlocal count
            count += int(name=='native')
            return measure(name) + 10*(count==2)
        self.veto(optimize(step),'reference_drift')

    def test_color_channel_instability(self):
        for where in ('frame','channel','patch'):
            def transient(name):
                samples=camera()(name)
                if name=='base':
                    if where=='frame':
                        samples[0] += 16
                    elif where=='patch':
                        samples[::2,7] += 20
                    else:
                        samples[::2,:,2] += 20
                return samples
            with self.assertRaises(MeasurementError) as fault:
                optimize(transient)
            self.assertEqual(fault.exception.reason,'unstable')

    def test_corrupt_reference(self):
        for defect,reason in [('contrast','low_contrast'),('swap','low_contrast'),
                              ('clip','clipping'),('drift','reference_drift')]:
            def bad(name):
                samples=camera()(name)
                if name=='endref' and defect=='drift':
                    samples[:,CELLS.index(11)] += 18
                if defect=='contrast':
                    samples[:,CELLS.index(48)] = 100
                if defect=='swap':
                    samples[:]=samples[:,:,::-1].copy()
                if defect=='clip':
                    samples[:,CELLS.index(54)] = samples[:,CELLS.index(58)]
                return samples
            with self.assertRaises(MeasurementError) as fault:
                optimize(bad)
            self.assertEqual(fault.exception.reason,reason)
            self.assertEqual(movie(bad)['reason'],reason)

    def test_reject_bad_sets(self):
        malformed = [[],[CHART]*5,[CHART[:-1]]*8,[CHART*np.nan]*8,[CHART]*6+[CHART[:-1]]]
        for samples in malformed:
            with self.assertRaises(MeasurementError) as fault:
                optimize(lambda _: samples)
            self.assertEqual(fault.exception.reason,'incomplete')

    def test_separate_extremes_no_cancellation(self):
        for indices,reason in [(DARK, 'shadow_regression'),(LIGHT,'highlight_regression')]:
            # The baseline has worse midtones. Signed means would cancel
            # opposite errors within one end of the grayscale ramp.
            base=np.full_like(CHART,12)
            base[DARK+LIGHT]=2
            candidate=np.zeros_like(CHART)
            candidate[indices]=[10,-10,0]
            m=camera(offsets={'base':base,'lim709':candidate})
            self.veto(optimize(m),reason)
            self.assertEqual(movie(m)['decision']['reason'],reason)

    def test_p95_regression(self):
        error=np.zeros_like(CHART)
        error[10:16]=18
        self.veto(optimize(camera(offsets={'lim709':error})),'tail_regression')

    def test_stream_changes_without_reference_drift(self):
        calls=[]
        def reverse(name):
            calls.append(name)
            return camera()(name)+8*(name=='lim709' and calls.count(name)==2)
        result=optimize(reverse)
        self.veto(result,'unstable')
        self.assertAlmostEqual(result['passes'][1]['repeat_p95'],8)

    def test_repeat_veto(self):
        calls=[]
        def reverse(name):
            calls.append(name)
            return camera()(name)+12*(name=='lim709' and calls.count(name)==2)
        self.veto(optimize(reverse),'no_gain')
        self.assertEqual(calls[-4:], ['native','lim709','base','endref'])


if __name__=='__main__':
    unittest.main()
