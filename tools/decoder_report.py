# SPDX-License-Identifier: GPL-3.0-or-later
"""Read only local WarpU decoder reports. No camera or network required."""
import argparse
import csv
import hashlib
import json
from pathlib import Path
import re
from math import ceil
from statistics import median

HEADER = 'clip,mode,tv_height,run,frame,bytes,execute_us,prepare_us,total_us,wall_us,status'.split(',')
OUTPUT = 'submit_id,output_id,output_us,first_output_at,pending_tail'.split(',')
HEADER_V2 = HEADER + OUTPUT
BASE = ('480p60', '720p60', '900p60', '1080p30', '1080p60')
EXPANDED = ('360p30', '360p60', '480p30', '480p60', '540p30', '540p60',
            '720p30', '720p60', '900p60', '1080p30', '1080p60')
MODES = ('decode', 'gx2', 'tv', 'mirror')
DEFAULT = '-c1s1r1'
VARIANTS = ('-c0s1r1', '-c1s2r1', '-c1s4r1', '-c1s1r3')


def _suite(profiles, extended):
    # decoder_lab.c iterates all clips once per phase. X adds variants only to decode.
    order = []
    for mode in MODES:
        for profile in profiles:
            order.append((profile + DEFAULT, mode))
            if extended and mode == 'decode' and profile in ('720p60', '1080p60'):
                order.extend((profile + variant, mode) for variant in VARIANTS)
    return order


SUITES = [(profiles, _suite(profiles, extended))
          for profiles in (BASE, EXPANDED) for extended in (False, True)]
CASES = {key for _, suite in SUITES for key in suite}


def stats(times):
    ordered = sorted(times)
    return {f'p{q}':ordered[ceil(q*len(times)/100)-1] for q in (50,95,99,100)}


def _output_stats(rows, samples, fps, spare_us):
    """Validate the one-pending-surface contract before reporting latency."""
    first = rows[0][3]
    if first not in (1, 2):
        raise ValueError('Invalid decoder priming')
    lag = first - 1
    for i, (submit, output, duration, primed, pending) in enumerate(rows):
        if (submit != i+61 or output != submit-lag or primed != first or
                pending != (lag if i == 179 else 0)):
            raise ValueError('Inconsistent decoder output sequence')
        # A previous surface spans the entire preceding step, the main loop
        # gap and preparation of the current submission. Step 60 is warm-up
        # and outside the measured wall time, so that gap has no upper bound.
        extra = duration - samples[i][5]
        if extra < 0 or (lag == 0 and extra):
            raise ValueError('Invalid decoder output time')
        if lag and i:
            gap = extra - samples[i-1][6]
            if gap < 0 or gap > spare_us:
                raise ValueError('Inconsistent delayed output time')
            spare_us -= gap
    times = [r[2] for r in rows]
    return dict(first_output_at=first, lag_frames=lag, pending_tail=rows[-1][-1],
                output_us=stats(times), output_over_budget=sum(t*fps > 1000000 for t in times))


def _read(path):
    groups = {}
    outputs = {}
    sizes = {}
    digest = hashlib.sha256()
    previous = None
    if Path(path).stat().st_size > 4 * 2**20:
        raise ValueError('CSV too large')
    with Path(path).open(encoding='utf-8-sig', newline='') as f:
        rows = csv.DictReader(f, strict=True)
        if rows.fieldnames not in (HEADER, HEADER_V2):
            raise ValueError('Expected WarpU decoder CSV')
        v2 = rows.fieldnames == HEADER_V2
        counters = HEADER[2:-1] + (OUTPUT if v2 else [])
        for r in rows:
            clip, mode = r['clip'], r['mode']
            if None in r or None in r.values() or (clip, mode) not in CASES:
                raise ValueError('Invalid decoder case')
            if r['status'] not in ('ok','setup','missing','decode'):
                raise ValueError('Invalid decoder status')
            if any(not re.fullmatch('[0-9]{1,11}', r[k]) for k in counters):
                raise ValueError('Invalid counter')
            values = [int(r[k]) for k in counters]
            if not all(0<=v<=10**10 for v in values):
                raise ValueError('Invalid counter')
            key = (clip, mode)
            if (previous != key and key in groups) or len(groups.get(key, ())) >= 180:
                raise ValueError('Repeated decoder case')
            previous = key
            if v2:
                if r['status'] != 'ok' and any(values[8:]):
                    raise ValueError('Invalid failure output')
                outputs.setdefault(key, []).append(values[8:])
            row = (*values[:8], r['status'])
            groups.setdefault(key, []).append(row)
            # Keep the digest stable across quoting, padding and v2 columns
            # so stripping the added fields cannot create another capture.
            digest.update(repr((key, row)).encode('ascii'))
    order = list(groups)
    matches = [(p, suite) for p, suite in SUITES if suite[:len(order)] == order]
    if not matches:
        raise ValueError('Нарушен порядок тестов. Используйте исходный CSV с карты SD.')
    result = []
    for (clip,mode), data in groups.items():
        fps = int(clip.split('-')[0].split('p')[1])
        entry = dict(clip=clip, mode=mode, target=fps, tv_height=data[0][0])
        result.append(entry)
        if len(data)==1 and data[0][-1]!='ok':
            tv, run, frame, size, exc, prep, total, wall, status = data[0]
            if any((run, size, exc, prep, total, wall)) or frame >= 240:
                raise ValueError('Invalid failure marker')
            entry.update(status=status, failed_at=frame)
            continue
        if len(data)!=180 or any((run,frame)!=(1+i//60,i%60) or status!='ok' or
                tv!=data[0][0] or not size or not (0<=exc<=prep<=total) or not total or
                wall!=data[0][7] for i,(tv,run,frame,size,exc,prep,total,wall,status) in enumerate(data)):
            raise ValueError('Incomplete case '+clip)
        frames = tuple(v[3] for v in data)
        if frames != sizes.setdefault(clip, frames[:60]) * 3 or max(frames) > 512*1024:
            raise ValueError('Изменились размеры кадров ' + clip)
        wall = data[0][7]
        total = [v[6] for v in data]
        if wall < sum(total):
            raise ValueError('Inconsistent wall time')
        if v2:
            entry.update(_output_stats(outputs[(clip, mode)], data, fps, wall-sum(total)))
        entry.update(status='ok', wall_us=wall, service_us=sum(total), wall_fps=round(180e6/wall,2),
                     service_fps=round(180e6/sum(total),2),
                     execute_us=stats([v[4] for v in data]), prepare_us=stats([v[5] for v in data]),
                     total_us=stats(total), over_budget=sum(t*fps>1000000 for t in total),
                     passes_fps=[round(60e6/sum(total[i:i+60]),2) for i in range(0,180,60)])
    report = dict(schema_version=2 if v2 else 1,
                  baseline_complete=any(order == suite for _, suite in matches), cases=result)
    return report, digest.hexdigest(), sizes, matches


def load_run(path):
    """Return report, normalized measurement digest, GOP sizes and compatible suites."""
    try:
        return _read(path)
    except csv.Error as exc:
        raise ValueError('Повреждён CSV декодера') from exc


def analyze(path):
    return load_run(path)[0]


def _output_note(version):
    if version == 1:
        return '<p>CSV v1. Идентификаторы выходных кадров отсутствуют. Задержку до готовой текстуры оценить нельзя.</p>'
    return '''<p>CSV v2 · «Текстура» измеряет время от подачи кадра до возврата его подтверждённой текстуры.
Сдвиг 1 означает, что текстура вернулась со следующим вызовом. Тогда время включает предыдущую отрисовку
и паузу цикла. Первый выход в измеряемом окне может относиться к последнему кадру прогрева.
«Осталось» показывает число кадров без подтверждения перед очисткой. Задержка для них неизвестна.
Высокая частота обработки совместима со сдвигом на кадр.</p>'''


def save(path, prefix):
    report = analyze(path)
    lines = ['''<!doctype html><meta charset="utf-8"><title>WarpU Decoder Lab</title>
<style>body{background:#102637;color:#edfaff;font:16px system-ui;margin:4%}
table{border-collapse:collapse;font-variant-numeric:tabular-nums}th,td{padding:9px;text-align:right;border-bottom:1px solid #396072}
th,h2{color:#69decb}p{max-width:80ch}b{color:#ffcb78}</style><h1>WarpU · Decoder Lab</h1>''']
    if not report['baseline_complete']:
        lines.append('<b>Неполная серия. Показаны только сохранённые результаты.</b>')
    lines.append('<p>На каждый режим приходится 180 измерений после 60 кадров прогрева. FPS по часам включает обслуживание приложения. FPS обработки учитывает только работу внутри шага. Время в мс.</p>')
    lines.append(_output_note(report['schema_version']))
    for mode,title in [('decode','Декодирование без вывода'),('gx2','GX2 без показа'),('tv','ТВ'),('mirror','ТВ + GamePad')]:
        lines.append(f'<h2>{title}</h2><table><tr><th>Тест</th><th>ТВ</th><th>FPS по часам</th><th>FPS обработки</th><th>H.264 P95</th><th>Подготовка P99</th><th>Шаг P99</th><th>Шаг сверх бюджета</th><th>Текстура P99</th><th>Сдвиг, кадров</th><th>Осталось</th></tr>')
        for c in report['cases']:
            if c['mode']!=mode:
                continue
            lines.append(f"<tr><td>{c['clip']}</td><td>{c['tv_height']}p</td>")
            if c['status']!='ok':
                lines.append(f"<td colspan=9><b>{c['status']} · кадр {c['failed_at']}</b></td></tr>")
                continue
            lines.append(f"""<td>{c['wall_fps']}</td><td>{c['service_fps']}</td>
<td>{c['execute_us']['p95']/1000:.2f}</td><td>{c['prepare_us']['p99']/1000:.2f}</td>
<td>{c['total_us']['p99']/1000:.2f}</td><td>{c['over_budget']} / 180</td>""")
            if 'output_us' in c:
                lines.append(f"<td>{c['output_us']['p99']/1000:.2f}</td>"
                             f"<td>{c['lag_frames']}</td><td>{c['pending_tail']}</td></tr>")
            else:
                lines.append('<td colspan="3">—</td></tr>')
        lines.append('</table>')
    lines.append('<p>c1 — CABAC, c0 — CAVLC, s — число срезов, r — предел опорных кадров. ТВ показывает высоту буфера GX2. Время шага вывода включает синхронизацию. Превышение бюджета не означает потерю кадра. Частота вывода на экран и задержка до фотона требуют отдельной проверки.</p>')
    Path(str(prefix)+'.json').write_text(json.dumps(report,indent=2),encoding='utf8')
    page = Path(str(prefix)+'.html')
    page.write_text(''.join(lines),encoding='utf8')
    return page


def _summary(clip, mode, samples):
    """The unit of replication is one file, never a 60-frame pass within it."""
    statuses = [s['status'] if s else 'absent' for s in samples]
    item = dict(clip=clip, mode=mode, statuses=statuses)
    if any(s != 'ok' for s in statuses):
        return dict(item, state='error' if set(statuses) - {'ok', 'absent'} else 'incomplete')
    target = samples[0]['target']
    wall = [s['wall_fps'] for s in samples]
    # Compare P99s within each run. Never subtract unrelated percentiles.
    item.update(target=target, min_wall_fps=min(wall), max_wall_fps=max(wall),
                median_wall_fps=round(median(wall), 2),
                min_service_fps=min(s['service_fps'] for s in samples),
                worst_p99_us={k: max(s[k]['p99'] for s in samples)
                              for k in ('execute_us', 'prepare_us', 'total_us')},
                over_budget=sum(s['over_budget'] for s in samples))
    if all('output_us' in s for s in samples):
        item.update(max_lag_frames=max(s['lag_frames'] for s in samples),
                    first_output_at=[s['first_output_at'] for s in samples],
                    worst_output_p99_us=max(s['output_us']['p99'] for s in samples),
                    pending_tail=sum(s['pending_tail'] for s in samples),
                    output_over_budget=sum(s['output_over_budget'] for s in samples))
    # A synced 59.94 Hz display is not a failed 60 fps test. Display phases
    # include VSync, so do not equate step P99 there with the decode budget.
    slow = [v < .99 * target for v in wall]
    tails = [s['total_us']['p99'] * target > 1e6 for s in samples]
    if all(slow):
        state = 'slow'
    elif any(slow):
        state = 'variable'
    elif mode in ('decode', 'gx2') and any(tails):
        state = 'tail' if all(tails) else 'variable'
    else:
        state = 'within'
    item['state'] = state
    if state in ('slow', 'tail'):
        if state == 'slow' and item['min_service_fps'] >= .99 * target:
            item['check'] = 'loop'
        elif all(s['execute_us']['p99'] * target > 1e6 for s in samples):
            item['check'] = 'execute'
        elif all(s['prepare_us']['p99'] * target > 1e6 for s in samples):
            item['check'] = 'prepare'
        else:
            item['check'] = mode
    return item


STATES = {
    'incomplete': 'Повторите полную серию в том же режиме.',
    'error': 'Есть ошибка. Проверьте столбец статусов и повторите тест.',
    'variable': 'Результаты расходятся. Повторите при тех же условиях.',
    'slow': 'Во всех прогонах частота ниже порога.',
    'tail': 'Во всех прогонах P99 шага выходит за бюджет.',
    'within': 'В пределах критерия для этой фазы.',
}
CHECKS = {
    'loop': 'Проверьте время между шагами. Внутри шага средняя скорость достаточна.',
    'execute': 'Проверьте пики времени H264DECExecute.',
    'prepare': 'Проверьте путь до готовой текстуры, включая H264DEC.',
    'decode': 'Проверьте путь декодирования без вывода.',
    'gx2': 'Проверьте отрисовку и ожидание GX2.',
    'tv': 'Проверьте вывод на ТВ и синхронизацию.',
    'mirror': 'Проверьте дополнительную отрисовку GamePad и синхронизацию.',
}


def compare(paths):
    """Summarize compatible A or X captures from the standard or Decoder 52 kit."""
    paths = list(paths)
    if len(paths) < 3:
        raise ValueError('Нужно не менее трёх независимых CSV.')
    runs, sources, frames, heights = [], set(), {}, set()
    suites = None
    for i, path in enumerate(paths, 1):
        try:
            run, source, sizes, matches = load_run(path)
        except ValueError as exc:
            raise ValueError(f'Прогон {i} · {exc}') from exc
        if not run['cases']:
            raise ValueError(f'Прогон {i} пуст. Выполните серию до конца.')
        if source in sources:
            raise ValueError(f'Прогон {i} повторяет предыдущий CSV. Нужна другая запись.')
        if runs and run['schema_version'] != runs[0]['schema_version']:
            raise ValueError('Сравните разные версии CSV отдельно.')
        sources.add(source)
        heights.update(c['tv_height'] for c in run['cases'])
        if len(heights) != 1 or 0 in heights:
            raise ValueError('Изменился или неизвестен размер буфера ТВ. Зафиксируйте режим ТВ.')
        suites = matches if suites is None else [s for s in suites if s in matches]
        if not suites:
            raise ValueError('Смешаны разные пакеты или базовые и расширенные тесты. Сравните их отдельно.')
        for name, sequence in sizes.items():
            if frames.setdefault(name, sequence) != sequence:
                raise ValueError('Разные размеры кадров ' + name + '. Проверьте набор клипов.')
        runs.append(dict(run, normalized_sha256=source))
    profiles, order = suites[0]
    tv_height = heights.pop()
    complete = all(run['baseline_complete'] for run in runs)
    summary = []
    for i, (clip, mode) in enumerate(order):
        samples = [r['cases'][i] if len(r['cases']) > i else None for r in runs]
        summary.append(_summary(clip, mode, samples))
    results = []
    for profile in profiles:
        stages = [s for s in summary if s['clip'] == profile + DEFAULT]
        issue = next((s for s in stages if s['state'] != 'within'), None)
        if not complete:
            results.append(dict(profile=profile, state='incomplete', first_stage=None))
        elif issue:
            results.append(dict(profile=profile, state=issue['state'], first_stage=issue['mode'],
                                check=issue.get('check')))
        else:
            results.append(dict(profile=profile, state='within', first_stage=None))
        results[-1]['source_above_tv'] = int(profile.split('p')[0]) > tv_height
    return dict(schema='warpu.decoder.compare.v1', tv_height=tv_height, captures=len(runs),
                suite_size=len(order) if len(suites) == 1 else None, complete=complete,
                criteria=dict(min_fps_ratio=.99, check_step_p99=['decode','gx2']),
                runs=runs, summary=summary, profiles=results)


def save_comparison(paths, prefix):
    report = compare(paths)
    count = report['captures']
    lines = ['''<!doctype html><html lang="ru"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>WarpU · Сравнение декодера</title>
<style>body{background:#102637;color:#edfaff;font:16px/1.5 system-ui;margin:4%}
table{width:100%;border-collapse:collapse;font-variant-numeric:tabular-nums}
td,th{padding:.5em;text-align:right;border-bottom:1px solid #396072}
th:first-child,td:first-child{text-align:left}section{overflow:auto}
th,h2,.within{color:#69decb}p{max-width:85ch}strong,.alert{color:#ffcb78}</style>
<h1>WarpU · Сравнение декодера</h1>''',
             f"<p>Прогонов {count} · буфер ТВ {report['tv_height']}p · "
             f"тестов в серии {report['suite_size'] or 'неизвестно'}</p>"]
    if not report['complete']:
        lines.append('<p><strong>Неполная серия. Выводы по профилям отложены. '
                     'Показаны данные для проверки сохранённых этапов.</strong></p>')
    else:
        lines.append('<h2>Где впервые возникло отклонение</h2>')
        for item in report['profiles']:
            phase = item['first_stage'] or 'все фазы'
            text = STATES[item['state']] + ' ' + CHECKS.get(item.get('check'), '')
            css = 'within' if item['state'] == 'within' else 'alert'
            scaling = ' · уменьшение для ТВ' if item['source_above_tv'] else ''
            lines.append(f"<p><b class='{css}'>{item['profile']}{scaling} · {phase}</b> {text}</p>")
    lines.append(_output_note(report['runs'][0]['schema_version']))
    lines.append('''<p>Порог частоты по часам равен 99% цели с допуском на 59,94 Гц.
У decode и gx2 дополнительно проверяется P99 полного шага в каждом прогоне.
Готовность текстуры показана отдельно. Приведены наибольшие P99 и сдвиг, остатки сложены по прогонам.
У tv и mirror шаг включает ожидание синхронизации. Первое отклонение подсказывает,
что проверить. Последующие фазы тоже могут содержать ошибки.</p>
<h2>Все фазы и варианты кодирования</h2>
<p>Указаны медиана и диапазон FPS по часам, худшие P99 в мс,
число шагов сверх бюджета и статусы по порядку файлов. Пропуски и ошибки
исключают весь тест из расчёта. Каждый прогон содержит 180 измеренных шагов на тест.</p>
<section><table><thead><tr><th>Клип</th><th>Фаза</th><th>FPS</th><th>Мин–макс</th>
<th>H.264</th><th>Подготовка</th><th>Шаг</th><th>Сверх</th>
<th>Текстура</th><th>Сдвиг, кадров</th><th>Осталось</th><th>Статусы</th></tr></thead><tbody>''')
    for s in report['summary']:
        lines.append(f"<tr><td>{s['clip']}</td><td>{s['mode']}</td>")
        if 'median_wall_fps' in s:
            p = s['worst_p99_us']
            lines.append(f"<td>{s['median_wall_fps']:.2f}</td>"
                         f"<td>{s['min_wall_fps']:.2f}–{s['max_wall_fps']:.2f}</td>"
                         f"<td>{p['execute_us']/1000:.2f}</td><td>{p['prepare_us']/1000:.2f}</td>"
                         f"<td>{p['total_us']/1000:.2f}</td><td>{s['over_budget']}/{180*count}</td>")
        else:
            lines.append('<td colspan="6">—</td>')
        if 'worst_output_p99_us' in s:
            lines.append(f"<td>{s['worst_output_p99_us']/1000:.2f}</td>"
                         f"<td>{s['max_lag_frames']}</td><td>{s['pending_tail']}</td>")
        else:
            lines.append('<td colspan="3">—</td>')
        css = 'within' if s['state'] == 'within' else 'alert'
        lines.append(f"<td class='{css}'>{' · '.join(s['statuses'])}<br>{STATES[s['state']]}</td></tr>")
    lines.append('''</tbody></table></section>
<p>c1 — CABAC, c0 — CAVLC, s — число срезов, r — предел опорных кадров.
Варианты проверены только в decode. Базовые профили используют c1s1r1.
Время H.264 входит в подготовку, а подготовка входит в шаг.</p>
<p>absent означает незаписанный тест, setup — отказ запуска, decode — ошибку обработки,
missing — отсутствие результата. Режим ТВ и размеры кадров сверены по CSV.
Высота буфера ТВ не подтверждает разрешение HDMI. Проверьте, что использовалась одна сборка и одна консоль. CSV не содержит их идентификаторов.</p>
<p>Локальный тест не измеряет сеть, потери кадров на экране и задержку ввода.
Проверьте выбранный режим в игре с камерой.</p></html>''')
    page = Path(str(prefix) + '.html')
    Path(str(prefix) + '.json').write_text(json.dumps(report, indent=2), encoding='utf8')
    page.write_text(''.join(lines), encoding='utf8')
    return page


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description='WarpU · Один CSV декодера или три и более для сравнения')
    parser.add_argument('csv', nargs='+', type=Path)
    parser.add_argument('--out', default='WarpU-Decoder', help='Префикс имён HTML и JSON')
    args = parser.parse_args()
    try:
        print(save(args.csv[0], args.out) if len(args.csv) == 1 else save_comparison(args.csv, args.out))
    except (OSError, ValueError) as error:
        parser.error(str(error))
