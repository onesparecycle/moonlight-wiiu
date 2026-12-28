#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Run WarpU's native RTP/FEC queue with synthetic payloads and an offline link."""
import argparse
import csv
from hashlib import sha256
from html import escape
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
SEEDS = (913, 4129, 71837)
PROFILES = {
    "clean": ("Чистый канал", {}),
    "half": ("Потери 0,5%", dict(loss_ppm=5000)),
    "one": ("Потери 1%", dict(loss_ppm=10000)),
    "three": ("Потери 3%", dict(loss_ppm=30000)),
    "burst": ("Серии по 4 пакета", dict(loss_ppm=2500, burst=4)),
    "jitter": ("Разброс до 5 мс", dict(jitter_us=5000)),
    "wide": ("Разброс до 20 мс", dict(jitter_us=20000)),
    "hold": ("2% задержаны на 20 мс", dict(reorder_ppm=20000, reorder_us=20000)),
    "busy": ("Узкий канал 7,5 Мбит/с", {}),
    "mixed": ("12 Мбит/с + потери 1% + разброс до 9 мс", dict(loss_ppm=10000, jitter_us=9000)),
}
INPUT = ("id,seed,frames,fps,packet_size,blocks,data_shards,fec_percent,gap_us,delay_us,"
         "jitter_us,loss_ppm,burst,reorder_ppm,reorder_us,start_seq").split(",")
OUTPUT = ("sent,dropped,reordered,rejected,delivered,lost,recovered,late,"
          "p50_us,p95_us,max_us,verified_bytes").split(",")


def require(ok, message):
    if not ok:
        raise ValueError(message)


def table(filename, columns, rows):
    with filename.open("x", encoding="ascii", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=columns, lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)


def schedule(root):
    """Check the Home export. The native reader also validates every shard and time."""
    raw = root / "schedule.csv"
    meta = root / "schedule.json"
    require(meta.stat().st_size <= 4096 and raw.stat().st_size <= 64_000_000, "Oversize schedule")
    data = json.loads(meta.read_text(encoding="ascii"))
    require(isinstance(data, dict) and data.get("schema") == "warpu.schedule.v1"
            and data.get("sha256") == sha256(raw.read_bytes()).hexdigest(), "Schedule digest or version")
    limits = dict(frames=(1, 8192), fps=(1, 240), packet_size=(64, 1472),
                  data_packets=(1, 1000000), packets=(1, 1000000), udp_bytes=(80, 1520))
    for k, (low, high) in limits.items():
        require(type(data.get(k)) is int and low <= data[k] <= high, "Invalid " + k)
    require(data["packet_size"] % 16 == 0 and data["frames"] <= data["data_packets"] <= data["packets"]
            and data["udp_bytes"] - data["packet_size"] in (16, 48),
            "Invalid packet geometry")
    return {k: data[k] for k in (*limits, "sha256")}


def scenarios(meta):
    """One reproducible set of impairment draws per packet ordinal, per seed."""
    size = meta["packet_size"]
    for profile, (_, changes) in PROFILES.items():
        kbps = {"busy": 7500, "mixed": 12000}.get(profile, 100000)
        gap = (meta["udp_bytes"] * 8000 + kbps - 1) // kbps
        for fec in ([0] if "sha256" in meta else [0, 10, 20, 40]):
            for seed in SEEDS:
                yield dict(id=f"{profile}-{fec}-{seed}", seed=seed, frames=meta["frames"],
                           fps=meta["fps"], packet_size=size, blocks=1, data_shards=10,
                           fec_percent=fec, gap_us=gap, delay_us=800 + gap, jitter_us=0, loss_ppm=0,
                           burst=1, reorder_ppm=0, reorder_us=0, start_seq=65520) | changes


def check_trace(out, cases, meta):
    """Reconcile the independent event export with every native queue summary."""
    runs = []
    with (out / "results.csv").open(newline="", encoding="ascii") as result, \
         (out / "frames.csv").open(newline="", encoding="ascii") as frames:
        summary, events = csv.DictReader(result), csv.DictReader(frames)
        require(summary.fieldnames == INPUT + OUTPUT, "Wrong native runner version")
        for case in cases:
            row = next(summary, {})
            require(all(str(v) == row.get(k) for k, v in case.items()), "Missing or mixed runs")
            metrics = {k: int(row[k]) for k in OUTPUT}
            total = meta.get("packets", case["frames"] * (10 + case["fec_percent"] // 10))
            require(total == metrics["sent"], "Packet total mismatch")
            latencies, longest, streak, repaired, verified, late = [], 0, 0, 0, 0, 0
            for index in range(1, case["frames"]+1):
                e = next(events, {})
                require(e.get("id") == case["id"] and e.get("frame") == str(index)
                        and e.get("delivered") in ("0", "1"), "Frame trace order")
                streak += 1
                if e["delivered"] == "1":
                    latency = int(e["latency_us"])
                    require(int(e["arrival_us"]) - int(e["start_us"]) == latency >= 0, "Frame timestamp")
                    latencies.append(latency)
                    repaired += int(e["recovered"])
                    verified += int(e["verified_bytes"])
                    require(int(e["late"]) == int(latency * case["fps"] > 1000000), "Deadline mismatch")
                    if int(e["late"]):
                        late += 1
                    else:
                        streak = 0
                else:
                    require(e["arrival_us"] == e["latency_us"] == "" and e["verified_bytes"] == e["recovered"]
                            == e["late"] == "0", "Incomplete frame credited")
                longest = max(streak, longest)
            latencies.sort()
            n = len(latencies)
            require((n, case["frames"]-n, repaired, verified, late) ==
                    tuple(metrics[k] for k in ("delivered","lost","recovered","verified_bytes","late")),
                    "Event counters disagree")
            if case["id"].startswith("clean-"):
                data = meta.get("data_packets", case["frames"] * 10)
                require(n == case["frames"] and verified == data * (case["packet_size"] - 16)
                        and not repaired and not metrics["dropped"], "Clean channel integrity failed")
            for p, k in [(50, "p50_us"), (95, "p95_us"), (100, "max_us")]:
                require(metrics[k] == (latencies[(n*p+99)//100-1] if n else 0), "Latency mismatch")
                if not n:
                    metrics[k] = None
            runs.append(dict(case=case, **metrics, on_time=n-late, longest_miss=longest))
        require(next(summary, None) is None and next(events, None) is None, "Trailing runs")
    return runs


def summarize(runs, meta):
    groups = {}
    for run in runs:
        group = run["case"]["id"].rsplit("-", 1)[0]
        groups.setdefault(group, []).append(run)
    rows = []
    for group, items in groups.items():
        profile, level = group.split("-")
        count = len(items) * meta["frames"]
        totals = {k:sum(r[k] for r in items) for k in
                  ("on_time", "lost", "late", "recovered", "sent", "dropped", "verified_bytes")}
        rates = [round(100 * r["on_time"] / meta["frames"], 3) for r in items]
        p95 = [r["p95_us"] for r in items if r["p95_us"] is not None]
        rows.append(dict(profile=profile, fec=None if "sha256" in meta else int(level), frames=count,
                         on_time_pct=round(100 * totals["on_time"] / count, 3), seed_range=[min(rates), max(rates)],
                         worst_p95_us=max(p95, default=None), longest_miss=max(r["longest_miss"] for r in items),
                         **totals))
    return rows


def render(doc):
    m = doc["source"]
    home = "sha256" in m
    origin = ("Расписание WarpU Home · FEC из записи" if home else "Синтетическая серия · 10 пакетов данных на кадр")
    parts = []
    for r in doc["summary"]:
        label = PROFILES[r["profile"]][0]
        level = "Home" if home else str(r["fec"])+"%"
        percent = r["on_time_pct"]
        p = r["worst_p95_us"]
        p95 = "—" if p is None else f"{p/1000:.2f}"
        low, high = r["seed_range"]
        parts.append(f"""<tr data-level="{level}"><th>{escape(label)}</th><td>{level}</td>
<td class="bar" style="--pct:{percent}%">{percent:.2f}%</td><td>{low:.2f}–{high:.2f}</td>
<td>{r["lost"]}</td><td>{r["late"]}</td><td>{r["longest_miss"]}</td><td>{p95}</td>
<td>{r["recovered"]}</td><td>{r["dropped"]} / {r["sent"]}</td></tr>""")
    filters = "" if home else """<label>Сравнить FEC <select onchange="document.querySelectorAll('tbody tr').forEach(row=>row.hidden=this.value!='all'&amp;&amp;row.dataset.level!=this.value)"><option value="all">Все уровни</option><option>0%</option><option>10%</option><option>20%</option><option>40%</option></select></label>"""
    return f"""<!doctype html><html lang="ru"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>WarpU · Network Lab</title><style>
*{{box-sizing:border-box}}body{{background:#f0f7fa;color:#143447;margin:auto;padding:3vw;max-width:1320px;font:16px/1.5 system-ui,sans-serif}}
small{{color:#006e81;letter-spacing:.13em;font-weight:700}}h1{{line-height:1.08;font-size:clamp(34px,5vw,58px);margin:10px 0}}
p{{max-width:82ch}}section{{overflow-x:auto;background:white;border-radius:16px;margin:18px 0;box-shadow:0 6px 20px #103c5710}}
table{{width:100%;border-collapse:collapse;font:14px/1.4 system-ui;font-variant-numeric:tabular-nums}}
th,td{{padding:.72em;text-align:right;border-bottom:1px solid #e6eef1}}th:first-child{{text-align:left;min-width:190px}}
td{{white-space:nowrap}}thead{{background:#123a50;color:white}}tbody tr:nth-child(4n+1){{border-top:2px solid #b9d1da}}
.bar{{font-weight:750;background:linear-gradient(to right,#a7ecdd var(--pct),#ffddce var(--pct))}}
select{{padding:.5em 1em;color:inherit;font:inherit;border:1px solid #78a7ba;border-radius:10px}}tr:hover td{{color:#005d91}}
</style><small>WARPU  /  RC3.9.9  /  ОФЛАЙН</small><h1>Успевает ли кадр?</h1>
<strong>{origin}</strong><p>{m["frames"]} кадров × {len(SEEDS)} прогона на строку · {m["fps"]} fps ·
порог {1000/m["fps"]:.2f} мс · UDP {m["udp_bytes"]} байт. Очередь RTP и восстановление данных работают на коде клиента.
Канал и содержимое пакетов моделируются. Измерений Wii U здесь нет.</p>{filters}
<section><table><thead><tr><th>Канал</th><th>FEC</th><th>Вовремя</th><th>Разброс, %</th>
<th>Нет кадра</th><th>Поздно</th><th>Подряд¹</th><th>p95², мс</th><th>Возвр.³</th><th>Потери / пакеты</th></tr></thead>
<tbody>{''.join(parts)}</tbody></table></section>
<p>¹ Самая длинная серия пропусков срока, включая опоздавшие кадры. Разброс показывает минимум и максимум по трём прогонам.</p>
<p>² Худший p95 среди прогонов с доставкой. От запланированного начала кадра до сборки последнего блока без учёта времени CPU, декодера и дисплея. При полной потере задержка неизвестна.</p>
<p>³ Пакеты данных, восстановленные до прихода оригинала в завершённых кадрах. Перестановка тоже вызывает восстановление. Потери справа включают пакеты FEC.</p>
<p>В модели учитывается размер UDP без заголовков IP и Ethernet. Очередь канала не ограничена. Сравните чистый и узкий каналы. Дополнительные пакеты повышают шанс восстановления, но занимают полосу. Проверьте вывод на реальном Ethernet перед изменением профиля.</p></html>"""


def execute(dest, runner=None, source=None, frames=600):
    require(not dest.exists(), "Use a fresh output directory")
    meta = schedule(source) if source else dict(frames=frames, fps=60, packet_size=1392, udp_bytes=1408)
    require(1 <= meta["frames"] <= 8192, "Frame count out of range")
    cases = list(scenarios(meta))
    with tempfile.TemporaryDirectory() as temp:
        temp = Path(temp)
        if not runner:
            runner = temp / "rtplab"
            subprocess.run(["sh", str(HERE / "build.sh"), str(runner)], check=True)
        args = [str(runner.resolve()), "--trace", "frames.csv"]
        if source:
            shutil.copyfile(source / "schedule.csv", temp / "schedule.csv")
            require(sha256((temp / "schedule.csv").read_bytes()).hexdigest() == meta["sha256"], "Schedule changed")
            args += ["--schedule", "schedule.csv"]
        table(temp / "scenarios.csv", INPUT, cases)
        with (temp / "scenarios.csv").open("rb") as inp, (temp / "results.csv").open("xb") as out:
            subprocess.run(args, cwd=temp, stdin=inp, stdout=out, check=True, timeout=600)
        runs = check_trace(temp, cases, meta)
        doc = dict(schema="warpu.network.v1", simulated=True, source=meta, runs=runs, summary=summarize(runs, meta))
        (temp / "report.json").write_text(json.dumps(doc, indent=2, allow_nan=False)+"\n", encoding="ascii")
        (temp / "index.html").write_text(render(doc), encoding="utf-8")
        dest.mkdir()
        for name in ("scenarios.csv", "results.csv", "frames.csv", "report.json", "index.html"):
            shutil.copyfile(temp / name, dest / name)
        return doc


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--home", type=Path, help="directory with schedule.json and schedule.csv")
    group.add_argument("--frames", type=int, default=600)
    a = parser.parse_args()
    try:
        result = execute(a.out, a.runner, a.home, a.frames)
        print(len(result["runs"]), "offline runs verified.", a.out / "index.html")
    except (ValueError, OSError, subprocess.SubprocessError) as error:
        sys.exit(str(error))
