#!/usr/bin/env python3
"""Validate the donor review ledger against the local notes and refreshed index."""
import argparse
from datetime import datetime
import json
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
DEFAULT_INDEX = ROOT / "docs" / "donor-index.json"
LEDGER = ROOT / "docs" / "donor-register.md"
REPOS = {
    "GaryOderNichts/moonlight-wiiu": ("MW", "donor-early.md", "donor-recent.md"),
    "Mendeln00/lichii-wiiu-gamepad": ("LW", "lichii-001-100.md", "lichii-101-200.md"),
    "JoaoGabrielSantosFranco/steamlink-muos": ("SL", "donor-steam-relay.md"),
}
URL_RE = re.compile(r"https://github\.com/([^/]+/[^/]+)/(issues|pull)/(\d+)")
ROW_RE = re.compile(r"^\|\s*(MW|LW|SL)\s*\|\s*#?(\d+)\s*\|\s*(issue|PR)\s*\|\s*([^|]+?)\s*\|\s*(\d{4}-\d\d-\d\d)\s*\|\s*(.*?)\s*\|$")


def note_map():
    notes = {}
    for filename in ("donor-early.md", "donor-recent.md", "lichii-001-100.md", "lichii-101-200.md", "donor-steam-relay.md"):
        path = ROOT / "docs" / filename
        for line in path.read_text(encoding="utf-8").splitlines():
            if not line.startswith("|"):
                continue
            m = URL_RE.search(line)
            if not m:
                continue
            repo, area, number = m.group(1), m.group(2), int(m.group(3))
            cells = line.strip().strip("|").split("|")
            if len(cells) < 3:
                continue
            disposition = cells[-1].strip()
            disposition = re.sub(r"\[([^]]+)\]\([^)]+\)", r"\1", disposition)
            disposition = re.sub(r"[`*]", "", disposition)
            disposition = " ".join(disposition.split())
            notes[(repo, number)] = {"file": filename, "area": area, "disposition": disposition}
    return notes


def classify(record):
    code = record.get("code")
    if code in ("MW", "LW", "SL"):
        repo = next(repo for repo, details in REPOS.items() if details[0] == code)
    else:
        match = URL_RE.fullmatch(record.get("url", ""))
        if not match:
            raise ValueError("record code or URL is not a supported public tracker reference")
        repo, area, url_number = match.groups()
        if repo not in REPOS:
            raise ValueError("record belongs to an unreviewed repository")
    number = int(record.get("n", -1))
    if code not in ("MW", "LW", "SL"):
        if int(url_number) != number:
            raise ValueError("URL number does not match record number")
    else:
        area = "pull" if record.get("kind") == "pr" else "issues" if record.get("kind") == "issue" else None
        if area is None:
            raise ValueError("record kind must be issue or pr")
    expected_area = "pull" if record.get("kind") == "pr" else "issues" if record.get("kind") == "issue" else None
    if expected_area != area:
        raise ValueError("record kind does not match URL path")
    updated = record.get("updated", "")
    datetime.strptime(updated, "%Y-%m-%dT%H:%M:%SZ")
    code = REPOS[repo][0]
    source = ("donor-early.md" if code == "MW" and number <= 45 else
              "donor-recent.md" if code == "MW" else
              "lichii-001-100.md" if code == "LW" and number <= 100 else
              "lichii-101-200.md" if code == "LW" and number <= 200 else
              "donor-steam-relay.md" if code == "SL" else "supplemental")
    return repo, number, code, "PR" if record["kind"] == "pr" else "issue", updated[:10], source


def rows_from(index_path):
    records = json.loads(index_path.read_text(encoding="utf-8"))
    if not isinstance(records, list):
        raise ValueError("refreshed index must be a JSON list")
    notes = note_map()
    seen = set()
    output = []
    for record in records:
        repo, number, code, kind, updated, source = classify(record)
        key = (repo, number)
        if key in seen:
            raise ValueError(f"duplicate item: {code} #{number}")
        seen.add(key)
        note = notes.get(key)
        if source == "supplemental":
            supplemental = {
                201: "Research on battery, charging, power, headset and volume in a Toffee fork. For RC4 verify VPAD values independently before mapping them into DSU.",
                202: "Hardware tests on the Toffee fork confirmed signals and test vibration. Use separate Wii U checks for battery and feedback.",
                203: "Game vibration was measured with the Toffee fork and proposed Lichii sender. Count valid motor queries separately, send no reply and verify that the input lease is unchanged."
            }
            if code == "LW" and kind == "PR" and number in supplemental:
                disposition = supplemental[number]
            else:
                raise ValueError(f"no prior review mapping for {code} #{number}")
        elif not note:
            raise ValueError(f"index item has no previous review note: {code} #{number}")
        else:
            if note["area"] != ("pull" if kind == "PR" else "issues"):
                raise ValueError(f"prior review has a different item type for {code} #{number}")
            if note["file"] != source:
                raise ValueError(f"wrong source note for {code} #{number}: {note['file']}")
            disposition = note["disposition"]
            if code == "LW" and number == 83:
                disposition += (" Later comments report battery, charge and vibration tests on a Toffee fork. See LW #203 for the proposed Lichii sender. Keep Wii U motor output disabled on DSU.")
        output.append((code, number, kind, record.get("state", ""), updated, source, disposition))
    if len(output) != 295:
        raise ValueError(f"expected 295 refreshed records, found {len(output)}")
    expected_counts = {"MW": 91, "LW": 203, "SL": 1}
    actual_counts = {code: sum(r[0] == code for r in output) for code in expected_counts}
    if actual_counts != expected_counts:
        raise ValueError(f"repository counts mismatch: {actual_counts}")
    if ("GaryOderNichts/moonlight-wiiu", 61) in seen:
        raise ValueError("unavailable Moonlight #61 must not be fabricated as a record")
    return sorted(output, key=lambda x: (x[0], x[1]))


def make_ledger(rows):
    lines = [
        "# Donor review register", "",
        "Snapshot refreshed 23 December 2026. Each public item maps to a prior review note or supplemental decision. "
        "Only item numbers, type, state, date and review actions appear here. See [RC3.4 tracker changes](donor-rc34.md) for the comparison and its limits.", "",
        "| Code | Item | Type | Indexed state | Updated | Previous review mapping and RC action |",
        "|---|---:|---|---|---|---|",
    ]
    for code, number, kind, state, updated, source, disposition in rows:
        # Item IDs are public tracker numbers. Avoid storing titles and URLs in the ledger.
        escaped = disposition.replace("|", "&#124;")
        reference = "supplemental review" if source == "supplemental" else f"[{source}]({source})"
        lines.append(f"| {code} | #{number} | {kind} | {state} | {updated} | {reference} — {escaped} |")
    lines += [
        "", "## Coverage and limitations", "",
        "The refreshed index contains 91 Moonlight Wii U items, 203 Lichii items and one Steam Link report for 295 records total. "
        "Lichii #201 through #203 supplement the earlier 1–200 tables. Moonlight #61 still has no public record. "
        "The public lists for Moonlight #60 and #64 still contain one fewer comment apiece than the counters report. The missing content is unknown.", "",
        "The Lichii #83 comment update and #203 describe a Toffee fork. RC4 keeps Wii U battery mapping until independent validation. "
        "The proposed Lichii sender and the Toffee receiver have separate requirements. WarpU counts motor queries without advertising or activating a motor.", "",
        "MW = GaryOderNichts/moonlight-wiiu · LW = Mendeln00/lichii-wiiu-gamepad · SL = JoaoGabrielSantosFranco/steamlink-muos.", "",
    ]
    return "\n".join(lines)


def check_ledger(rows, text):
    expected = {(r[0], r[1]): r for r in rows}
    seen = {}
    for line in text.splitlines():
        m = ROW_RE.match(line)
        if not m:
            continue
        code, number, kind, state, updated, disposition = m.groups()
        key = (code, int(number))
        if key in seen:
            raise ValueError(f"duplicate ledger row: {code} #{number}")
        seen[key] = (code, int(number), kind, state, updated)
        if key not in expected:
            raise ValueError(f"ledger item not in index: {code} #{number}")
        if seen[key] != expected[key][:5]:
            raise ValueError(f"ledger metadata differs from index: {code} #{number}")
        if not disposition.strip() or not disposition.endswith(expected[key][6].replace("|", "&#124;")):
            raise ValueError(f"missing or stale disposition: {code} #{number}")
    if set(seen) != set(expected):
        missing = sorted(set(expected) - set(seen))
        raise ValueError(f"ledger is missing {len(missing)} item(s): {missing[:5]}")
    for phrase in ("295 records total", "Moonlight #61", "Moonlight #60 and #64", "RC4 keeps Wii U battery mapping", "Lichii #83 comment update"):
        if phrase not in text:
            raise ValueError(f"ledger limitation missing: {phrase}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--index", type=Path, default=DEFAULT_INDEX, help="refreshed records JSON")
    parser.add_argument("--write-ledger", action="store_true", help="regenerate docs/donor-register.md")
    args = parser.parse_args()
    try:
        rows = rows_from(args.index)
        if args.write_ledger:
            LEDGER.write_text(make_ledger(rows), encoding="utf-8")
        check_ledger(rows, LEDGER.read_text(encoding="utf-8"))
    except (OSError, ValueError, KeyError, TypeError, json.JSONDecodeError) as error:
        print(f"donor ledger check failed: {error}", file=sys.stderr)
        return 1
    print(f"donor ledger OK: {len(rows)} records across MW 91, LW 203, SL 1")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
