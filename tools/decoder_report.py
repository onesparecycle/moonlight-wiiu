# SPDX-License-Identifier: GPL-3.0-or-later
"""Read only local WarpU decoder reports. No camera or network required."""
import csv
import json
from pathlib import Path
import re
from math import ceil

HEADER = 'clip,mode,tv_height,run,frame,bytes,execute_us,prepare_us,total_us,wall_us,status'.split(',')
BASE = {'480p60','720p60','900p60','1080p30','1080p60'}


def stats(times):
    ordered = sorted(times)
    return {f'p{q}':ordered[ceil(q*len(times)/100)-1] for q in (50,95,99,100)}


def analyze(path):
    groups = {}
    if Path(path).stat().st_size > 2**20:
        raise ValueError('CSV too large')
    with Path(path).open(encoding='ascii', newline='') as f:
        rows = csv.DictReader(f)
        if rows.fieldnames != HEADER:
            raise ValueError('Expected WarpU decoder CSV')
        for r in rows:
            clip, mode = r['clip'], r['mode']
            if None in r or None in r.values() or mode not in ('decode','gx2','tv','mirror') or not re.fullmatch(
                    r'(480p60|720p60|900p60|1080p30|1080p60)-c[01]s[124]r[13]',clip):
                raise ValueError('Invalid decoder case')
            if r['status'] not in ('ok','setup','missing','decode'):
                raise ValueError('Invalid decoder status')
            values = [int(r[k]) for k in HEADER[2:-1]]
            if not all(0<=v<=10**10 for v in values):
                raise ValueError('Invalid counter')
            groups.setdefault((clip,mode),[]).append((*values,r['status']))
    result = []
    for (clip,mode), data in groups.items():
        fps = int(clip.split('-')[0].split('p')[1])
        entry = dict(clip=clip, mode=mode, target=fps, tv_height=data[0][0])
        result.append(entry)
        if len(data)==1 and data[0][-1]!='ok':
            entry.update(status=data[0][-1], failed_at=data[0][2])
            continue
        if len(data)!=180 or any((run,frame)!=(1+i//60,i%60) or status!='ok' or
                tv!=data[0][0] or not size or not (0<=exc<=prep<=total) or not total or
                wall!=data[0][7] for i,(tv,run,frame,size,exc,prep,total,wall,status) in enumerate(data)):
            raise ValueError('Incomplete case '+clip)
        wall = data[0][7]
        total = [v[6] for v in data]
        if wall < sum(total):
            raise ValueError('Inconsistent wall time')
        entry.update(status='ok', wall_fps=round(180e6/wall,2),
                     service_fps=round(180e6/sum(total),2),
                     execute_us=stats([v[4] for v in data]), prepare_us=stats([v[5] for v in data]),
                     total_us=stats(total), over_budget=sum(t*fps>1000000 for t in total),
                     passes_fps=[round(60e6/sum(total[i:i+60]),2) for i in range(0,180,60)])
    expected = {(c+'-c1s1r1',m) for c in BASE for m in ('decode','gx2','tv','mirror')}
    return dict(baseline_complete=expected<=groups.keys(), cases=result)


def save(path, prefix):
    report = analyze(path)
    lines = ['''<!doctype html><meta charset="utf-8"><title>WarpU Decoder Lab</title>
<style>body{background:#102637;color:#edfaff;font:16px system-ui;margin:4%}
table{border-collapse:collapse;font-variant-numeric:tabular-nums}th,td{padding:9px;text-align:right;border-bottom:1px solid #396072}
th,h2{color:#69decb}p{max-width:80ch}b{color:#ffcb78}</style><h1>WarpU · Decoder Lab</h1>''']
    if not report['baseline_complete']:
        lines.append('<b>Неполная серия. Показаны только сохранённые результаты.</b>')
    lines.append('<p>На каждый режим приходится 180 измерений после 60 кадров прогрева. FPS по часам включает обслуживание приложения. FPS обработки учитывает только работу внутри шага. Время в мс.</p>')
    for mode,title in [('decode','Декодирование без вывода'),('gx2','GX2 без показа'),('tv','ТВ'),('mirror','ТВ + GamePad')]:
        lines.append(f'<h2>{title}</h2><table><tr><th>Тест</th><th>ТВ</th><th>FPS по часам</th><th>FPS обработки</th><th>H.264 P95</th><th>Подготовка P99</th><th>Шаг P99</th><th>Сверх бюджета</th></tr>')
        for c in report['cases']:
            if c['mode']!=mode:
                continue
            lines.append(f"<tr><td>{c['clip']}</td><td>{c['tv_height']}p</td>")
            if c['status']!='ok':
                lines.append(f"<td colspan=6><b>{c['status']} · кадр {c['failed_at']}</b></td></tr>")
                continue
            lines.append(f"""<td>{c['wall_fps']}</td><td>{c['service_fps']}</td>
<td>{c['execute_us']['p95']/1000:.2f}</td><td>{c['prepare_us']['p99']/1000:.2f}</td>
<td>{c['total_us']['p99']/1000:.2f}</td><td>{c['over_budget']} / 180</td></tr>""")
        lines.append('</table>')
    lines.append('<p>c1 — CABAC, c0 — CAVLC, s — число срезов, r — предел опорных кадров. ТВ показывает высоту буфера GX2. Время шага вывода включает синхронизацию. Превышение бюджета не означает потерю кадра. Частота вывода на экран и задержка до фотона требуют отдельной проверки.</p>')
    Path(str(prefix)+'.json').write_text(json.dumps(report,indent=2),encoding='utf8')
    page = Path(str(prefix)+'.html')
    page.write_text(''.join(lines),encoding='utf8')
    return page
