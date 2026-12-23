#!/usr/bin/env python3
"""Export the checked donor review register as searchable offline HTML."""
import argparse
import html
from pathlib import Path
import re
import sys

import check_donors

PUBLIC_REPOS = {
    "MW": "GaryOderNichts/moonlight-wiiu",
    "LW": "Mendeln00/lichii-wiiu-gamepad",
    "SL": "JoaoGabrielSantosFranco/steamlink-muos",
}


def tracker_url(code, number, kind):
    area = "pull" if kind == "PR" else "issues"
    return "https://github.com/{}/{}/{}".format(PUBLIC_REPOS[code], area, number)


def render(rows):
    body = []
    for code, number, kind, state, updated, source, disposition in rows:
        href = html.escape(tracker_url(code, number, kind), quote=True)
        # Search text and visible content are both escaped. Tracker titles and user data
        # are intentionally absent; the only outbound references are public item URLs.
        searchable = html.escape("{} {} {} {} {} {}".format(code, number, kind, state, updated, disposition), quote=True)
        description = html.escape(disposition, quote=True)
        body.append(
            '<tr class="item" data-repo="{}" data-type="{}" data-state="{}" data-search="{}">'
            '<td>{}</td><td><a href="{}" target="_blank" rel="noopener noreferrer">#{}</a></td>'
            '<td>{}</td><td>{}</td><td>{}</td><td>{}</td></tr>'.format(
                code, kind.lower(), html.escape(state, quote=True), searchable, code, href, number,
                kind, html.escape(state), updated, description)
        )
    body_html = "\n".join(body)
    return """<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Donor review register</title>
<style>
:root{color-scheme:light dark;font:15px/1.5 system-ui,sans-serif}body{max-width:1280px;margin:2rem auto;padding:0 1rem;color:CanvasText;background:Canvas}
h1,h2{line-height:1.2}p{max-width:90ch}.scope{border-left:4px solid #4779bb;padding:.25rem 1rem;margin:1.5rem 0;background:color-mix(in srgb,CanvasText 5%,Canvas)}
.filters{position:sticky;top:0;display:flex;flex-wrap:wrap;gap:.7rem;align-items:end;padding:.8rem;background:Canvas;border:1px solid GrayText;z-index:2}
label{display:grid;gap:.2rem}input,select{font:inherit;padding:.35rem}.count{margin-left:auto;font-weight:600}
.table-wrap{overflow:auto}table{border-collapse:collapse;width:100%;margin-top:1rem}th,td{text-align:left;vertical-align:top;padding:.55rem;border-bottom:1px solid GrayText}thead{position:sticky;top:4.7rem;background:Canvas;z-index:1}th{white-space:nowrap}td:first-child,td:nth-child(-n+5){white-space:nowrap}td:last-child{min-width:28rem}
a{color:LinkText}tr[hidden]{display:none}.note{font-size:.92rem;color:GrayText}
</style></head><body>
<h1>Donor review register</h1>
<p>295 public tracker items mapped to earlier review notes or supplemental decisions. The table uses public item numbers and review actions. It omits tracker titles and identities. Links open public issue or pull request pages.</p>
<section class="scope"><h2>Historical RC1 dispositions</h2><p>Each row records the prior RC1 decision or a proposed verification step. Physical checks remain open unless supported by measurements. The previous note file is shown in the action text where available.</p></section>
<section class="scope"><h2>RC2 changes</h2><p>RC2 adds stall-inclusive playback analysis with per-window rates, effective FPS, frame interval tails, gap counts and offline graphs. Steam audio draining now runs independently of video submission, with lifecycle tests for video stalls and worker startup failure.</p></section>
<section class="scope"><h2>RC3 candidate</h2><p>RC3 includes touch and button navigation, per-host presets, an app grid with local artwork, Wake on LAN and in-stream controls. Host tests passed. Physical validation is pending.</p></section>
<section class="scope"><h2>RC4 deferred</h2><p>Planned interoperability checks include stock Steam pairing and playback, validated DSU battery and charge reporting, and any receiver-gated rumble. Validate Wii U battery values independently before adopting any Toffee-specific mapping. LW #203 describes vibration on a Toffee fork with the proposed Lichii sender. RC3.4 counts motor queries without answering them. Do not copy Toffee-specific audio workarounds into the Wii U path without evidence.</p>
<p class="note">The 23 December 2026 snapshot covers 91 Moonlight, 203 Lichii and one Steam Link item. Moonlight #61 has no retrievable public record. The public comment-count check found one unavailable comment each for Moonlight #60 and #64. Their contents remain unknown.</p></section>
<div class="filters" role="group" aria-label="Filter donor items">
<label>Search<input id="q" type="search" placeholder="Item, action, state…" autocomplete="off"></label>
<label>Repository<select id="repo"><option value="">All</option><option value="MW">MW · Moonlight Wii U</option><option value="LW">LW · Lichii</option><option value="SL">SL · Steam Link</option></select></label>
<label>Type<select id="kind"><option value="">All</option><option value="issue">Issue</option><option value="pr">Pull request</option></select></label>
<label>Status<select id="state"><option value="">All</option></select></label><span id="count" class="count" aria-live="polite"></span>
</div>
<p class="note">Search matches the item number, repository code, type, status, date and review action. MW covers Moonlight Wii U, LW covers Lichii and SL covers Steam Link.</p>
<div class="table-wrap"><table><thead><tr><th>Repo</th><th>Public item</th><th>Type</th><th>Indexed status</th><th>Updated</th><th>Historical RC1 disposition / test plan</th></tr></thead><tbody>
""" + body_html + """
</tbody></table></div>
<script>
(()=>{const rows=[...document.querySelectorAll('tr.item')],q=document.querySelector('#q'),repo=document.querySelector('#repo'),kind=document.querySelector('#kind'),state=document.querySelector('#state'),count=document.querySelector('#count');
for(const value of [...new Set(rows.map(r=>r.dataset.state))].sort()){const o=document.createElement('option');o.value=value;o.textContent=value;state.append(o)}
function update(){const term=q.value.trim().toLowerCase();let shown=0;for(const row of rows){const ok=(!term||row.dataset.search.toLowerCase().includes(term))&&(!repo.value||row.dataset.repo===repo.value)&&(!kind.value||row.dataset.type===kind.value)&&(!state.value||row.dataset.state===state.value);row.hidden=!ok;if(ok)shown++}count.textContent=shown+' of '+rows.length+' items'}
for(const control of [q,repo,kind,state])control.addEventListener('input',update);update()})();
</script></body></html>
"""


def selftest(rows):
    assert len(rows) == 295
    output = render(rows)
    assert output.count('<tr class="item"') == 295
    assert "Mendeln00/lichii-wiiu-gamepad/pull/203" in output
    assert sum(r[2] == "PR" for r in rows) == 134
    assert sum(r[3] == "merged" for r in rows) == 122
    assert "Moonlight #61" in output and "Moonlight #60 and #64" in output
    assert "RC2 changes" in output and "RC3 candidate" in output and "RC4 deferred" in output
    assert "target=\"_blank\" rel=\"noopener noreferrer\"" in output
    assert not re.search(r"<script\b[^>]*\bsrc\s*=", output, re.I)
    sample = [("MW", 7, "issue", "open", "2026-01-01", "test.md", '<img src=x onerror=alert(1)>')]
    safe = render(sample)
    assert "&lt;img src=x onerror=alert(1)&gt;" in safe and '<img src=x' not in safe


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--index", type=Path, default=check_donors.DEFAULT_INDEX, help="sanitized donor index JSON")
    parser.add_argument("--output", type=Path, help="write standalone HTML report to this file")
    parser.add_argument("--selftest", action="store_true", help="run small exporter safety and coverage checks")
    args = parser.parse_args()
    try:
        rows = check_donors.rows_from(args.index)
        if args.selftest:
            selftest(rows)
            print("donor report selftest OK")
        if args.output:
            args.output.write_text(render(rows), encoding="utf-8")
            print("wrote {} ({} records)".format(args.output, len(rows)))
        elif not args.selftest:
            parser.error("provide --output FILE or --selftest")
    except (OSError, ValueError, KeyError, TypeError) as error:
        print("donor report failed: {}".format(error), file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
