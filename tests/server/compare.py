# SPDX-License-Identifier: GPL-3.0-or-later
"""Offline browser checks. Run with Python Playwright, Chromium and a C11 compiler."""
from pathlib import Path
import os
import subprocess
import tempfile
from playwright.sync_api import sync_playwright, expect

root = Path(__file__).resolve().parents[2]
url = (root / "server/compare.html").as_uri()


def fixture(tmp):
    # Feed the exact event log from the WarpU writer to the browser. The
    # virtual clock in the telemetry harness includes a long stall at the end.
    for header in ("coreinit/fastmutex.h", "coreinit/thread.h", "coreinit/time.h",
                   "gx2/mem.h", "gx2/texture.h", "gx2/utils.h", "gx2r/surface.h"):
        (tmp / header).parent.mkdir(exist_ok=True)
        (tmp / header).touch()
    subprocess.run([os.environ.get("CC", "cc"), "-std=gnu11", "-O1", "-pthread",
                    "-I", str(tmp), "-I", "src/wiiu", "-I", "third_party/moonlight-common-c/src",
                    '-DLOG_DIR="logs"', "-DDETAIL_LIMIT=8192", "tests/telemetry/test.c",
                    "-o", str(tmp / "test")], cwd=root, check=True)
    subprocess.run([str(tmp / "test")], cwd=tmp, check=True, timeout=30)
    for path in (tmp / "logs").glob("*-events.csv"):
        text=path.read_text()
        if ",trial_frames,3540\n" in text:
            return text
    raise AssertionError("no RC3.4 trial in telemetry fixture")


def file(text):
    return {"name":"personal-machine-events.csv", "mimeType":"text/csv", "buffer":text.encode()}


with tempfile.TemporaryDirectory() as d, sync_playwright() as pw:
    real = fixture(Path(d))
    browser = pw.chromium.launch(executable_path=os.environ.get("CHROMIUM"))
    p = browser.new_page(viewport={"width":1280, "height":900}, offline=True)
    errors = []
    p.on("pageerror", lambda e: errors.append(str(e)))
    p.on("request", lambda r: errors.append(r.url) if r.url != url else None)
    p.goto(url)
    select=p.locator("#files")
    cards=p.locator("article")
    delta=p.locator("thead th").get_by_text("Change",exact=True)
    fps=p.locator('[data-metric="rate"] td')
    status=p.locator("#status")
    p.click("#examples")
    expect(cards).to_have_count(2)
    expect(p.locator("#demo")).to_contain_text("Simulated")
    expect(fps).to_have_text(["58.00","59.77","+1.77"])
    p.click("#swap")
    expect(fps).to_have_text(["59.77","58.00","-1.77"])
    expect(p.locator("#note")).to_contain_text("3000 → 3500")
    for width in (320,390,854,1280):
        p.set_viewport_size({"width":width,"height":800})
        assert p.evaluate("document.documentElement.scrollWidth <= innerWidth"),width
    select.set_input_files(file(real))
    expect(cards).to_have_count(1)
    expect(p.locator("#demo")).to_be_hidden()
    expect(fps).to_have_text(["59.00"])
    expect(p.locator('[data-metric="worst_us"] td')).to_have_text("1016.67")
    expect(p.locator('[data-metric="p99_us"] td')).to_have_text("16.67")
    expect(cards).to_contain_text("Full window")
    def metric(name):
        return p.locator('[data-metric="'+name+'"] td')
    expect(metric("av_audio_first_us")).to_have_text("5.00")
    expect(metric("av_video_last_us")).to_have_text("8.00")
    expect(metric("av_audio_change_us")).to_have_text("+22.00")
    expect(metric("av_video_change_us")).to_have_text("+4.00")
    expect(metric("av_stale")).to_have_text("1")
    assert "personal-machine" not in p.content()
    assert p.evaluate("document.querySelector('#files').files.length===0")
    # Support drag-and-drop and LF or CRLF line endings.
    p.evaluate("""text=>{
      const dt=new DataTransfer();
      dt.items.add(new File([text],'private-events.csv'));
      window.dispatchEvent(new DragEvent('drop',{dataTransfer:dt,cancelable:true}));
    }""", "\ufeff"+real.replace("\n","\r\n"))
    expect(delta).to_be_visible()
    expect(fps).to_have_text(["59.00","59.00","0.00"])
    assert "private-events" not in p.content()
    select.set_input_files([file(real.replace(",trial_duration_us,60000000",",trial_duration_us,59000000")),
                            file(real.replace(",trial_lost,0",",trial_lost,2"))])
    expect(cards).to_have_count(4)
    p.select_option("#second","3")
    expect(delta).to_have_count(0)
    expect(cards.nth(2)).to_contain_text("Short run")
    expect(fps).to_have_text(["59.00","60.00"])
    p.select_option("#first","4")
    expect(cards.nth(3)).to_contain_text("Data loss")
    expect(p.locator("#note")).to_contain_text("Differences hidden")
    p.get_by_role("button",name="Remove Run 4").click()
    expect(cards).to_have_count(3)
    p.click("#clear")
    expect(cards).to_have_count(0)
    expect(p.locator("tbody tr")).to_have_count(0)
    expect(p.locator("#examples")).to_be_visible()
    without_stop="\n".join(real.splitlines()[:-1])+"\n"
    without_done="\n".join(row for row in real.splitlines() if ",trial_done," not in row)+"\n"
    without_bitrate="\n".join(row for row in real.splitlines() if ",bitrate_kbps," not in row)+"\n"
    select.set_input_files([file(log) for log in (without_stop,without_done,without_bitrate,real.rstrip())])
    expect(cards).to_have_count(4)
    expect(delta).to_have_count(0)
    for i in [0,1,3]:
        expect(cards.nth(i)).to_contain_text("Incomplete ending")
    expect(cards.nth(2)).to_contain_text("Missing settings")
    p.click("#clear")
    invalid = ["wrong,header,columns\n", "elapsed_us,event,value\n0,stop,0\n",
               real.replace(",trial_version,1",",trial_version,2"),
               real.replace(",trial_frames,3540",",trial_frames,3.54"),
               real.replace(",trial_errors,0",",trial_errors,-1"),
               real.replace(",trial_p99_us,16667",",trial_p99_us,9000000"),
               real.replace(",trial_lost,0",",trial_lost,0\n0,trial_lost,0"),
               real.replace(",trial_frames,3540",",trial_frames,<img src=private>")]
    select.set_input_files([file(log) for log in invalid])
    expect(status).to_contain_text("File 8")
    expect(cards).to_have_count(0)
    assert "private>" not in p.content()
    assert "personal-machine" not in p.content()
    select.set_input_files([file(real.replace(",trial_frames,3540",",trial_frames,2")),
                            file(real.replace(",trial_frames,3540",",trial_frames,8194"))])
    expect(status).to_contain_text("File 2")
    expect(cards).to_have_count(0)
    zero_packet=real.replace(",packet_bytes,1392",",packet_bytes,0")
    steam=zero_packet.replace(",packet_bytes,0",",packet_bytes,0\n0,steam,1")
    missing_packet=steam.replace("0,packet_bytes,0\n","")
    select.set_input_files([file(log) for log in (real,steam,zero_packet,missing_packet)])
    expect(cards).to_have_count(4)
    expect(cards.nth(1)).to_contain_text("Steam")
    expect(cards.nth(1)).to_contain_text("Packet size N/A")
    expect(p.locator("#note")).to_contain_text("1392 → N/A")
    expect(delta).to_be_visible()
    for i in [2,3]:
        expect(cards.nth(i)).to_contain_text("Missing settings")
    p.click("#clear")
    legacy="\n".join(row for row in real.splitlines() if ",av_" not in row)+"\n"
    ax=steam.replace("0,steam,1","0,steam,1\n0,audio_backend_ax,1\n0,audio_ax_underruns,2\n0,audio_ax_resyncs,0\n0,audio_ax_silent_frames,960\n0,display_age_ms,20")
    select.set_input_files([file(ax),file(legacy)])
    expect(cards).to_have_count(2)
    expect(metric("av_audio_change_us")).to_have_text(["+22.00","—","—"])
    expect(metric("audio_ax_resyncs")).to_have_text(["0","—","—"])
    expect(metric("audio_ax_silent_frames")).to_have_text(["20.00","—","—"])
    expect(p.locator("#note")).to_contain_text("AX")
    expect(p.locator("#observations")).to_contain_text("underruns")
    p.click("#clear")
    select.set_input_files(file(legacy))
    expect(cards).to_have_count(1)
    expect(metric("av_stale")).to_have_count(0)
    p.click("#clear")
    select.set_input_files([file(real)]*9)
    expect(cards).to_have_count(8)
    expect(status).to_contain_text("Eight runs loaded")
    p.click("#clear")
    select.set_input_files(file(" "*8388609))
    expect(status).to_contain_text("exceeds")
    p.reload()
    expect(cards).to_have_count(0)
    assert not errors,errors
    browser.close()
    print("Offline run comparison passed, including C telemetry round trip, A/B changes, privacy, invalid inputs and incomplete data")
