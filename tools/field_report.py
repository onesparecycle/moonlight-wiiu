# SPDX-License-Identifier: GPL-3.0-or-later
"""Render a self-contained, camera-free WarpU Field Lab report."""
from html import escape
from math import isfinite

MODES = {'base':'Текущий профиль', 'lim601':'BT.601 · ограниченный', 'lim709':'BT.709 · ограниченный',
         'full601':'BT.601 · полный', 'full709':'BT.709 · полный'}
FIELDS = {'dark':('Тёмно-серый','303030'), 'gray':('Серый','909090'),
          'red':('Красный','cc3030'), 'green':('Зелёный','30cc30'), 'blue':('Синий','3030cc')}
FILTERS = {'mtfpoint':('Точечный','#0b678b'), 'mtfline':('Линейный','#b54f19'),
           'mtfgate':('Адаптивный','#6748ba')}
REASONS = {
    'incomplete':'Недостаточно кадров с различимыми плашками. Проверьте, что видны все четыре угла экрана.',
    'unstable':'Цвет менялся во время проверки. Закрепите камеру, зафиксируйте фокус, экспозицию и баланс белого.',
    'reference_drift':'Локальный эталон заметно изменился. Проверьте освещение, автояркость и баланс белого.',
    'low_contrast':'На эталоне слились оттенки серого или основные цвета. Проверьте фокус и отражения.',
    'clipping':'Камера перестала различать оттенки в тенях или светах. Попробуйте другую экспозицию.',
    'ambiguous':'Разница между двумя лучшими вариантами слишком мала. Камера не позволяет уверенно выбрать один.',
    'no_gain':'Выигрыш относительно текущего профиля не превысил погрешность измерений.',
    'tail_regression':'У части плашек ошибка выросла. Ухудшение видно по 95-му процентилю.',
    'shadow_regression':'У кандидата выросла ошибка на тёмных плашках.',
    'highlight_regression':'У кандидата выросла ошибка на светлых плашках.',
    'camera_disagreement':'Вторая камера не подтвердила выбор первой.',
    'field_regression':'На однотонной заливке ошибка выросла больше допустимого. Выигрыша на таблице недостаточно.',
    'partial':'Проверьте пропущенные этапы ниже и повторите серию с тем же освещением.',
    'better':'Профиль показал преимущество в первом проходе. Нужна повторная проверка в обратном порядке.',
}
# Camera samples use the chart layout from lab_target.CELLS, excluding the five tags.
TAGS = (0, 4, 9, 50, 59)
HEAT = ('#d7f6f1','#a1e4dc','#59c4c0','#f9dc88','#ffb26d','#f88362')
STYLE = """
*{box-sizing:border-box}
body{margin:0;color:#15364d;background:#f3f7fa;font:16px/1.53 system-ui,sans-serif;font-variant-numeric:tabular-nums;overflow-wrap:anywhere}
main{width:min(1080px,94%);margin:auto;padding:22px 0 42px}
header,.row,.brand,.legend{display:flex;align-items:center;gap:12px;flex-wrap:wrap}
header,.row{justify-content:space-between}
header{margin-bottom:20px}
.brand{font-size:21px;letter-spacing:-.7px;font-weight:800;gap:9px}
.brand i{width:34px;height:34px;background:linear-gradient(120deg,#13558b 0 34%,#f3f7fa 34% 39%,#0b968f 39% 66%,#f3f7fa 66% 71%,#e99537 71%);border-radius:11px}
small,.muted,footer{font-size:14px;color:#516c7c}
.kicker{font-size:12px;letter-spacing:1.55px;font-weight:760;text-transform:uppercase;color:#096967}
section,.hero,.note{background:#fff;border:1px solid #d6e4ed;border-radius:22px;padding:clamp(16px,3vw,34px);margin-bottom:18px}
.note{padding:14px 20px;background:#fff2cf;border-color:#e9c779;color:#6b4107}
.demo{background:#ffdf77;color:#41340d;border:0;border-left:7px solid #bd6307}
.hero{background:linear-gradient(135deg,#fff,#e4f6f6);border-color:#b9dedd}
p{margin:.5em 0;max-width:46rem}
h1,h2,h3{letter-spacing:-.035em;line-height:1.15;text-wrap:balance;margin:.25em 0 .45em}
h1{font-size:clamp(29px,4vw,47px)}
h2{font-size:clamp(24px,3vw,33px)}
h3{font-size:21px}
.duo,.cards,.stages,.pair{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:18px}
.duo{align-items:center;grid-template-columns:1.15fr 1fr}
.cards{grid-template-columns:repeat(3,minmax(0,1fr));margin-top:22px;gap:10px}
.cards>div,.tile,.chart{background:#f3f7fa;border-radius:15px;padding:16px}
.hero .cards>div{background:#ffffffdb}
.cards b{font-size:25px;display:block;letter-spacing:-.04em}
.stages{margin-top:20px}
.tile,.field,.cards>div,.chart{break-inside:avoid}
.feature{background:#103955;color:white;border-radius:18px;padding:22px}
.feature small{color:#c6deeb}
.meter{height:10px;background:#d9e7ed;border-radius:9px;margin:6px 0 13px;overflow:hidden}
.meter i{height:100%;display:block;background:#007f78;border-radius:9px}
.feature .meter{height:14px;background:#365c73}
.feature .meter i{background:#60e5cf}
.feature .first i{background:#a5c5e0}
.feature .row{margin-top:9px}
.feature b{font-size:21px}
.chip{display:inline-block;width:17px;height:17px;border-radius:5px;margin-right:8px;vertical-align:-1px}
.legend{font-size:13px;margin:16px 0;gap:7px 16px}
.field{border-top:1px solid #d9e7ed;padding-top:21px;margin-top:22px}
.heat{display:grid;grid-template-columns:repeat(10,minmax(0,1fr));gap:3px;margin:12px 0}
.heat span{display:grid;place-items:center;aspect-ratio:1.25;border-radius:5px;font-weight:680;color:#17364a;font-size:12px}
.mark{background:#ebf0f3}
.none{display:grid;place-items:center;color:#516c7c;text-align:center;padding:24px;background:#f6fafb;border-radius:14px}
svg{display:block;width:100%;max-width:660px}
table{width:100%;border-collapse:collapse;font-size:14px;margin:10px 0}
td,th{padding:9px 5px;text-align:right;border-bottom:1px solid #d4e4ed}
td:first-child,th:first-child{text-align:left}
th{font-weight:550;color:#436276}
summary{cursor:pointer;color:#096967;font-weight:700;margin:14px 0 8px}
pre{padding:14px;background:#123750;color:#c5ffef;border-radius:14px;white-space:pre-wrap}
footer{text-align:center;padding:6px}
@media(max-width:820px){.duo,.stages,.pair{grid-template-columns:1fr}.pair{gap:10px}.heat{gap:2px}.heat span{aspect-ratio:1.7}.hero{background:#e8f7f7}}
@media(max-width:540px){body{font-size:15px}main{padding-top:14px}.cards{gap:5px}.cards b{font-size:20px}.cards>div{padding:10px}.cards small{display:block;min-height:3.1em}.cards small,header small{font-size:12px}.tile,.chart{padding:12px}.heat span{aspect-ratio:1;font-size:10px}td,th{font-size:12px;padding:7px 2px}.row{gap:4px}.brand{font-size:18px}}
@media print{body{background:white;font-size:12px;print-color-adjust:exact}main{width:100%}.duo,.pair,.stages{grid-template-columns:1fr 1fr}section{padding:14px}.heat span{font-size:9px}h2,h3,summary{break-after:avoid}}
"""


def number(value):
    return type(value) in (float,int) and isfinite(value)


def fmt(value, digits=2, sign=False):
    if not number(value):
        return '—'
    return format(value, ('+' if sign else '') + f'.{digits}f').replace('.',',')


def cards(items):
    return '<div class="cards">'+''.join(
        f'<div><small>{label}</small><b>{value}</b></div>' for label,value in items)+'</div>'


def meter(label, value, scale, first=False):
    width = max(0,min(100,100*value/scale)) if number(value) else 0
    return (f'<div class="row"><span>{label}</span><b>{fmt(value)}</b></div>'
            f'<div class="meter {"first" if first else ""}"><i style="width:{width:.2f}%"></i></div>')


def comparison(trial, compact=False):
    scores = trial.get('scores',{})
    chosen = trial.get('candidate')
    order = [k for k in MODES if k in scores and (not compact or k in ('base',chosen))]
    if not order:
        return '<p>Нет измерений таблицы.</p>'
    scale = max([1]+[scores[k]['mae'] for k in order if number(scores[k].get('mae'))])
    body = ''.join(meter(MODES[k],scores[k].get('mae'),scale,k=='base') for k in order)
    if compact:
        return body
    body += '<table><tr><th>Режим</th><th>P95</th><th>Тени</th><th>Света</th></tr>'
    for k in order:
        body += (f'<tr><td>{MODES[k]}</td>'+''.join(f'<td>{fmt(scores[k].get(v))}</td>'
                 for v in ('p95','shadow_mae','highlight_mae'))+'</tr>')
    body += '</table>'
    extras = ('drift','noise','gain','threshold','separation','repeat_p95')
    labels = ('Дрейф','Шум','Выигрыш','Порог','Отрыв от второго места','Изменение при повторе P95')
    return body + ''.join(f'<div class="row"><small>{label}</small><b>{fmt(trial[k])}</b></div>'
                          for k,label in zip(extras,labels) if number(trial.get(k)))


def valid_map(d):
    data = d.get('delta_rgb')
    return (isinstance(data,list) and len(data)==55 and all(
        isinstance(v,list) and len(v)==3 and all(number(c) for c in v) for v in data))


def acceptable(pair):
    # A saved report can be incomplete. Never print a copyable configuration
    # for an absent map or a result contradicting the recorded tolerance.
    base, candidate = pair.get('base') or {}, pair.get('candidate') or {}
    margin = pair.get('threshold', 0)
    return (valid_map(base) and valid_map(candidate) and number(margin) and margin>=0 and
            all(number(base.get(k)) and number(candidate.get(k)) and
                candidate[k] <= base[k]+margin for k in ('mae','p95')))


def heatmap(name, data):
    if not valid_map(data):
        return f'<div class="none">{name} · замер отсутствует</div>'
    rows = data['delta_rgb']
    head = (f'<div><b>{name}</b><br><small>MAE {fmt(data.get("mae"))} · P95 {fmt(data.get("p95"))}</small>'
            '<div class="heat">')
    it = iter(rows)
    for i in range(60):
        if i in TAGS:
            head += '<span class="mark" title="Метка камеры">·</span>'
            continue
        rgb = next(it)
        level = sum(map(abs,rgb))/3
        shade = HEAT[sum(level>=x for x in (2,4,6,9,12))]
        title = ' '.join(f'{k} {fmt(v,1,True)}' for k,v in zip('RGB',rgb))
        head += f'<span style="background:{shade}" title="{title}">{fmt(level,0)}</span>'
    bias = ' · '.join(f'{k} {fmt(sum(channel)/55,1,True)}' for k,channel in zip('RGB',zip(*rows)))
    return head+f'</div><small>Средний сдвиг {bias}</small></div>'


def fields_html(fields):
    result = ('<section><div class="kicker">02 · Однотонные заливки</div><h2>Где меняется цвет</h2>'
              '<p>Каждая карта повторяет расположение 55 участков экрана. Цифра в ячейке — средняя абсолютная '
              'ошибка трёх каналов, округлённая до целого. Точки отмечают места маркеров. '
              'На всех картах одна шкала. Чем теплее цвет, тем больше ошибка.</p><div class="legend">')
    result += ''.join(f'<span><i class="chip" style="background: {c}"></i>{label}</span>'
                      for c,label in zip(HEAT,('0–2','2–4','4–6','6–9','9–12','12 и выше')))
    result += ('</div><p class="muted">Положительный сдвиг означает, что при трансляции камера видит больше '
               'красного, зелёного или синего, чем на локальной заливке. Сдвиги разных знаков могут компенсироваться '
               'в среднем. Проверяйте и отдельные области.</p>')
    if not fields:
        return result+'<p class="none">Заливки не измерены.</p></section>'
    for key,(title,swatch) in FIELDS.items():
        pair = fields.get(key,{})
        result += f'<div class="field"><h3><i class="chip" style="background:#{swatch}"></i>{title}</h3>'
        if not pair:
            result += '<p class="muted">Нет измерений.</p></div>'
            continue
        result += '<div class="pair">'+heatmap('Текущий профиль',pair.get('base') or {})
        result += heatmap('Кандидат',pair.get('candidate') or {})+'</div>'
        if pair.get('candidate') and not acceptable(pair):
            result += '<p class="note">Заливка не прошла проверку. Сверьте обе карты и допуск.</p>'
        if number(pair.get('threshold')):
            result += f'<p class="muted">Допуск по MAE и P95 для этой заливки · {fmt(pair["threshold"])}</p>'
        result += '</div>'
    return result+'</section>'


def curves(spatial):
    lines = []
    for key,(label,stroke) in FILTERS.items():
        curve = spatial.get(key,{}).get('mtf')
        if isinstance(curve,list) and len(curve)==17 and all(map(number,curve)):
            lines.append((curve,label,stroke))
    if not lines:
        return '<p class="none">Нет полных частотных кривых.</p>'
    top = max([1.1]+[max(curve) for curve,_,_ in lines])
    svg = ('<svg viewBox="0 0 380 224" role="img" aria-label="Передача контраста в зависимости от частоты">'
           '<g fill="#36566a" font-size="12">')
    for y in (0,.25,.5,.75,1):
        spot = 189-y*170/top
        color = '#7495a8' if y==.5 else '#c6d9e3'
        svg += (f'<path d="M37 {spot}h326" stroke="{color}" stroke-dasharray="4 3"/>'
                f'<text x="32" y="{spot+4}" text-anchor="end">{int(y*100)}%</text>')
    for x in range(6):
        svg += f'<text x="{37+65.2*x}" y="208" text-anchor="middle">{fmt(x/10,1)}</text>'
    svg+='</g>'
    for i,(curve,label,stroke) in enumerate(lines):
        pts = ' '.join(f'{37+j*326/16:.1f},{189-y*170/top:.1f}' for j,y in enumerate(curve))
        dash = ('','7 3','2 3')[i]
        svg += f'<polyline points="{pts}" stroke="{stroke}" stroke-width="2.5" stroke-dasharray="{dash}" fill="none"/>'
    return svg+'</svg><div class="legend">'+''.join(
        f'<span><i class="chip" style="background:{color}"></i>{name}</span>' for _,name,color in lines)+'</div>'


def spatial_html(spatial):
    out = ('<section><div class="kicker">03 · Резкость</div><h2>Как передаются мелкие детали</h2>'
           '<p>На графике по горизонтали растёт частота в циклах на отсчёт выпрямленного изображения. '
           'По вертикали показана доля исходного контраста наклонной границы. MTF50 — частота, '
           'на которой контраст падает до половины. Чем она выше, тем дольше сохраняется контраст.</p>')
    if not spatial:
        return out+'<p class="none">Для оценки нужен наклонный край в фокусе.</p></section>'
    out+='<div class="stages"><div class="chart">'+curves(spatial)+'</div><div>'
    for k,(label,stroke) in FILTERS.items():
        mode=spatial.get(k)
        if not mode:
            out+=f'<p class="muted">{label} · нет измерения</p>'
            continue
        value = fmt(mode.get('mtf50_cyc_per_sample'),3)
        if mode.get('mtf50_capped',0):
            value += ' (предел)'
        out += (f'<div class="row"><b><i class="chip" style="background:{stroke}"></i>{label}</b>'
                f'<b>MTF50 {value}</b></div>')
        for name,title in [('chroma_contrast','Цветные полосы'),('text_rms','Текст')]:
            values=mode.get(name) or []
            out+=f'<div class="muted">{title} · '+(' / '.join(fmt(v,1) for v in values) or '—')+'</div>'
        out+=f'<small>Кадров в выборке · {fmt(mode.get("samples"),0)}</small><hr style="border:1px solid #d9e7ed">'
    return out+('</div></div><p class="muted">Полосы идут от широких к узким, текст от мелкого к крупному. '
                'Числа показывают разброс сигнала. Шум и ореолы тоже могут его увеличить. '
                'Предел 0,5 означает, что пересечение не найдено в измеряемом диапазоне. '
                'На результат влияют камера, фокус и масштаб. По этому графику фильтр автоматически не выбирается.</p></section>')


def render(report):
    """Render a warpu.field.v1 dict. No paths, camera identifiers or raw images."""
    demo = report.get('simulated') is True or report.get('reason')=='simulation'
    complete = report.get('complete') is True
    color = report.get('color') or {}
    passes = color.get('passes') or []
    trial = passes[0] if passes else {}
    fields = report.get('fields') or {}
    settings = report.get('settings') or {}
    reason = report.get('reason') or color.get('reason')
    samples = report.get('samples') or []
    problems = report.get('problems') or []
    candidate = color.get('selected')
    approved = (not demo and report.get('simulated') is False and complete and reason=='confirmed'
                and color.get('confirmed') is True and len(passes)>=2 and candidate in MODES and candidate!='base'
                and settings.get('video_matrix')=='bt'+candidate[-3:]
                and settings.get('video_levels')==('limited' if candidate.startswith('lim') else 'full')
                and all(acceptable(fields.get(k) or {}) for k in FIELDS))
    page=['<!doctype html><html lang="ru"><head><meta charset="utf-8">',
          '<meta name="viewport" content="width=device-width,initial-scale=1">',
          '<meta http-equiv="Content-Security-Policy" content="default-src \'none\'; style-src \'unsafe-inline\'">',
          '<title>WarpU · Field Lab</title><style>',STYLE,'</style></head><body><main>',
          '<header><div class="brand"><i></i>WarpU <span class="kicker">Field Lab</span></div>',
          '<small>Оптическая проверка GamePad</small></header>']
    if demo:
        page.append('<div class="note demo"><b>Демонстрация · синтетические данные.</b> '
                    'Камера и консоль не участвовали. Эти цифры нельзя переносить на реальное устройство.</div>')
    if demo:
        title = 'Пример измерения цвета'
        desc = (f'В этой модели в двух проходах победил режим {MODES[candidate]}.'
                if candidate in MODES and color.get('confirmed') else 'В этой модели нет подтверждённого победителя.')
    elif approved:
        title = 'Улучшение подтвердилось'
        desc = f'{MODES[candidate]} снизил ошибку в обоих проходах. Все пять заливок прошли проверку.'
    else:
        title = 'Оставьте текущий профиль' if complete else 'Проверка не завершена'
        desc = REASONS.get(reason,REASONS['partial'])
    page += [f'<div class="hero"><div class="duo"><div><div class="kicker">{"Демо" if demo else "Решение"}</div>',
             f'<h1>{title}</h1><p>{desc}</p></div><div class="feature"><small>Ошибка MAE · первый проход · меньше лучше</small>',
             comparison(trial,True),'</div></div>',
             cards([('Выигрыш MAE',fmt(trial.get('gain'))),('Порог',fmt(trial.get('threshold'))),
                    ('При повторе',fmt(passes[1].get('gain') if len(passes)>1 else None))])]
    if approved:
        page.append('<p>Автоматической записи на SD нет. Сохраните копию исходного профиля и проверьте эти значения '
                    'на том же компьютере и GamePad.</p><pre>video_matrix = '+settings['video_matrix']+
                    '\nvideo_levels = '+settings['video_levels']+'</pre>')
    page.append('</div>')
    if problems:
        page.append('<div class="note"><b>Что проверить</b><ul>'+''.join(
            f'<li>{escape(str(problem))}</li>' for problem in problems)+'</ul></div>')
    page += ['<section><div class="kicker">01 · Диапазон и матрица</div><h2>Цвет на одной панели</h2>',
             '<p>Локальную таблицу рисует сама Wii U. Её копия проходит через сервер, видеокодек и клиент. '
             'Камера снимает обе по очереди на одном GamePad. Разница показывает, как меняет цвет видеотракт. '
             'Собственный оттенок панели может присутствовать в обоих кадрах. Для проверки точности самого '
             'дисплея нужен независимый эталон.</p>',
             '<p class="muted">MAE — среднее абсолютное отклонение каналов RGB по 55 плашкам в шкале камеры от 0 до 255. '
             'Для 95% измерений ошибка не превышает P95. Тени и света оцениваются отдельно.</p><div class="stages">']
    for i,title in enumerate(('Выбор кандидата','Контрольный проход')):
        if i<len(passes):
            page.append(f'<div class="tile"><h3>{title}</h3>'+comparison(passes[i])+'</div>')
        else:
            page.append(f'<div class="none">{title} · нет результатов</div>')
    page += ['</div><p>Чтобы перейти к повтору, выигрыш над текущим режимом и отрыв от второго места '
             'должны превысить порог. Он учитывает шум, дрейф эталона и минимум в два уровня. '
             'В повторе кандидат и текущий профиль меняются местами. Затем однотонные заливки помогают '
             'обнаружить локальные ухудшения.</p></section>',
             fields_html(fields), spatial_html(report.get('spatial') or {}),
             '<section><div class="kicker">04 · Съёмка</div><h2>Качество исходных данных</h2>']
    if samples:
        totals = [sum(row[k] for row in samples if number(row.get(k))) for k in ('accepted','discarded','elapsed_ms')]
        page.append(cards([('Принято',fmt(totals[0],0)),('Отклонено',fmt(totals[1],0)),
                           ('Съёмка',fmt(totals[2]/1000,1)+' с')]))
        page.append('<p>В отклонённые попадают и кадры ожидания новой мишени. '
                    'По этому счётчику нельзя судить о сетевых потерях или пропусках кадров в игре.</p>')
        page.append('<details><summary>Показать журнал замеров</summary><table><tr><th>Этап</th><th>Принято</th>'
                    '<th>Отброшено</th><th>мс</th></tr>')
        for row in samples:
            label = str(row.get('mode','—'))
            if row.get('field') in FIELDS:
                label += ' · '+FIELDS[row['field']][0]
            page.append('<tr><td>'+escape(label)+'</td>'+''.join(
                f'<td>{fmt(row.get(k),0)}</td>' for k in ('accepted','discarded','elapsed_ms'))+'</tr>')
        page.append('</table></details>')
    else:
        page.append('<p>Счётчики камеры отсутствуют.</p>')
    page.append('<p>Для сопоставимого повтора оставьте прежние яркость GamePad, освещение, угол и расстояние. '
                'Все четыре метки должны оставаться в кадре. Отключите автоматическую коррекцию экспозиции '
                'и баланса белого, если камера позволяет.</p></section>')
    page.append('<footer>WarpU · Field Lab · '+('Демонстрация' if demo else 'Локальный отчёт')+'</footer></main></body></html>')
    return ''.join(page)
