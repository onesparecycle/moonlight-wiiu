# SPDX-License-Identifier: GPL-3.0-or-later
"""Offline Field Lab document and recommendation checks."""
from pathlib import Path
import math
import sys
import unittest

sys.path.insert(0,str(Path(__file__).resolve().parents[2]/'tools'))
from field_report import FIELDS, FILTERS, render


def fixture(demo=True):
    def score(mae):
        return dict(mae=mae,p95=mae*2,shadow_mae=mae*.9,highlight_mae=mae*1.1)

    base = score(9.6)
    winner = score(2.4)
    passes = [dict(candidate='lim709',scores=dict(base=base,lim709=winner,lim601=score(6.7),
                   full601=score(11.9),full709=score(8.5)),gain=7.2,threshold=2,
                   separation=4.3,drift=.7,noise=1.5),
              dict(candidate='lim709',scores=dict(base=score(9.4),lim709=winner),
                   gain=7.0,threshold=2,drift=.6,noise=1.6,repeat_p95=.9)]
    def field(scale):
        data=[[round(scale*math.cos(i*.2+j)*((i%10)+4)/8,2) for j in range(3)] for i in range(55)]
        values=sorted(abs(c) for row in data for c in row)
        return dict(delta_rgb=data,mae=sum(values)/165,p95=values[156])

    spatial = {name:dict(mtf=[math.exp(-((i/(7+idx))**2)) for i in range(17)],
                        mtf50_cyc_per_sample=.18+idx*.02,mtf50_capped=0,
                        chroma_contrast=[46,37,29,12],text_rms=[24,39,48],samples=8)
               for idx,name in enumerate(FILTERS)}
    return dict(schema='warpu.field.v1', simulated=demo,complete=True,
                reason='simulation' if demo else 'confirmed',
                color=dict(confirmed=True,selected='lim709',passes=passes),
                fields={key:dict(base=field(12+idx),candidate=field(3+idx),threshold=2.)
                        for idx,key in enumerate(FIELDS)},
                settings={} if demo else dict(video_levels='limited',video_matrix='bt709'),
                spatial=spatial,problems=[],samples=[dict(mode='native',accepted=8,discarded=4,elapsed_ms=800)])


class ReportTests(unittest.TestCase):
    def test_demo_has_evidence_without_settings(self):
        report=fixture()
        report['settings']=dict(video_matrix='bt709',video_levels='limited')
        page=render(report)
        self.assertIn('Демонстрация',page)
        self.assertIn('BT.709',page)
        self.assertNotIn('video_matrix',page)
        self.assertNotIn('video_levels',page)
        self.assertNotIn('<script',page)
        self.assertNotIn('https:',page)
        self.assertEqual(page.count('class="heat"'),10)
        self.assertEqual(page.count('title="Метка камеры"'),50)
        self.assertEqual(page.count('<polyline'),3)

    def test_confirmed_only(self):
        report=fixture(False)
        self.assertIn('video_levels = limited',render(report))
        for key,value in (('reason','field_regression'),('reason','ambiguous'),('complete',False),
                          ('simulated',None),('fields',{}),('color',None),('settings',{})):
            self.assertNotIn('video_levels',render(dict(report,**{key:value})))
        report['color']['confirmed']=False
        self.assertNotIn('video_matrix',render(report))

    def test_conflicting_metrics(self):
        for metric in ('p95','mae'):
            report=fixture(False)
            report['fields']['gray']['candidate'][metric] = 100
            self.assertNotIn('video_levels',render(report))

    def test_partial(self):
        self.assertIn('Проверка не завершена',render({}))
        report=fixture(False)
        report['fields']['gray']['candidate']['delta_rgb'].pop()
        self.assertNotIn('video_matrix',render(report))
        self.assertIn('замер отсутствует',render(report))
        report['spatial']={'mtfgate':{'mtf':[]}}
        report['fields']={'blue':{'base':{}}}
        self.assertNotIn('video_levels',render(report))

    def test_escape(self):
        report=fixture()
        attack='</td><script>alert("123")</script>'
        report['problems']=[attack]
        report['samples'][0]['mode']=attack
        report['color']['passes'][0]['gain']=attack
        report['fields']['blue']['base']['delta_rgb'][7][1]=attack
        page=render(report)
        self.assertNotIn('<script',page)
        self.assertIn('&lt;script&gt;',page)


if __name__=='__main__':
    if len(sys.argv)>1 and sys.argv[1].endswith('.html'):
        Path(sys.argv.pop(1)).write_text(render(fixture()),encoding='utf-8')
    unittest.main()
