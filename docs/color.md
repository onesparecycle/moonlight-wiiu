# WarpU RC3.9.3 · SDR on the GamePad

[Русская инструкция](color-ru.md) · [Offline test chart](../server/color.html) · [Quick controls](quick.md)

If dark scenes look gray and highlights look dim, start with both **Display levels** and **Color matrix** on **Auto**. Existing profiles get these defaults automatically. Keep the Sunshine request and your host display settings unchanged for the first comparison.

![Display color on the GamePad, rendered by the host tests](color.png)

## Compare on a console

1. On the host, use an SDR desktop with HDR, night tint and automatic brightness disabled for this test. Open the downloaded file `Desktop/server/color.html` in a browser and select **Full screen**. The patches are labeled with original 8-bit RGB gray values. Open **Desktop** from WarpU. Start at 854 × 480 with the same host, bitrate and network throughout.
2. On the GamePad, press **L + R + Plus**, then release all three. Stay on **Resume**. Hold **X** for the RC3.9 conversion. The panel and HUD disappear. Release **X** for the current conversion. Repeat while new frames arrive. Use **B** for an unobstructed view of the current conversion. On the separate **Quit host app?** screen X confirms quitting, so use B to leave that screen first.
3. Compare 0 against 16, and 235 against 255. Deep blacks, visible steps near both ends and neutral gray matter more than maximum saturation. The very closest steps can merge because of the screen, encoding or ambient light. Look at the TV separately. Its HDMI black level can affect it independently of the GamePad.
4. To change one setting, disconnect. From Home press **Plus**, **X**, **L** in sequence. The **Display color** page is 7 of 7. Use Left/Right to change a value. **A** applies temporarily, **Plus** saves, **B** discards. Reconnect for the next comparison. You can also highlight **Video range** in basic settings and press X.

| What you see | Next check |
|---|---|
| Black is gray, white is dim | Try **Limited** under Display levels. It expands an incoming limited signal. |
| Several dark and bright patches merge into solid black and white | Try **Full**. Forcing Limited on an already full signal clips both ends. |
| Grays look correct but faces or greens look off | Compare **BT.601** with **BT.709**. Keep the levels fixed. |
| Holding X makes no difference | Check for **Legacy**, missing Steam metadata or a stalled stream. An already full-range stream can have similar grays in both modes. |
| Only the TV looks wrong | Check the Wii U HDMI output and TV input range as a pair before adjusting the stream. |

## Compare both paths on the same display

Open [compare.html](../server/compare.html) full screen in SDR. In Quick controls, press Right on Resume. The left grid goes through capture, H.264 and the stream shader. The right grid is drawn locally in RGB. Compare matching squares on the same panel. Press B to return to the panel. If only the left grid looks faded, investigate range first. A mismatch on both sides warrants checking display settings. These are visual references, not calibrated measurements.

## Three separate controls

| Key | Choices | Meaning |
|---|---|---|
| `color_range` | `limited` (default), `full` | Range requested from the Sunshine encoder. A request alone cannot establish what the host sent. |
| `video_levels` | `auto` (default), `limited`, `full`, `legacy` | How WarpU interprets incoming samples on both active displays. Legacy uses the former coefficients and ignores matrix selection. |
| `video_matrix` | `auto` (default), `bt601`, `bt709` | The SDR Y′CbCr to R′G′B′ conversion used for this picture. |

A display override wins for its own field. Otherwise the decoder callback reads explicit H.264 VUI range and matrix data when present. Matrix codes 5 and 6 use BT.601 weights, code 1 uses BT.709. Absent fields retain the last valid value independently until decoder setup runs again. An explicit unsupported value clears that field’s history. Unknown fields without history fall back to the corresponding Sunshine request. For Steam, a supported StartVideoData SDR hint fills unknown fields after VUI. Without such a hint, two unknowns preserve the old conversion. If only levels are known, the fallback matrix is BT.601. If only the matrix is known, the fallback levels are full. No HDR or BT.2020 conversion is claimed.

The decoder attaches eight constants to each completed texture. Both display passes use that texture's conversion. This preserves delayed pictures across metadata changes without a CPU pass over pixels. A temporary X preview uses the same stream and leaves settings intact.

## Read the evidence

With logs enabled, copy the session files to the computer and run `python3 tools/inspect_logs.py path/to/logs --html report.html` from Desktop. The report shows the last recorded decoder selection and its source. It flags a difference between the requested and selected range. A temporary X preview does not rewrite these values. Older logs can lack color records.

In the events CSV, `color_range` and `color_space` use the Moonlight request enums (0 limited / 1 full, 0 BT.601 / 1 BT.709). `effective_levels` uses 1 limited, 2 full, 3 legacy. `effective_matrix` uses 0 legacy, 1 BT.601, 2 BT.709. Sources in `levels_source` and `matrix_source` are 0 request, 1 H.264 VUI, 2 manual override, 3 Steam fallback, 4 last valid VUI, 5 Steam StartVideoData. The list records changes, so inspect the sequence if colors alternate.

## Why this build exists

RC3.9 fed normalized luma straight into the shader and subtracted 0.5 from both chroma channels. For 8-bit limited video the expected luma is (Y − 16) / 219 and chroma is centered at 128 and divided by 224. For full range both divisors are 255 and luma starts at zero. The new constants also use the selected SDR matrix. See [ITU-T H.273 §8.3](https://www.itu.int/rec/T-REC-H.273) and [Microsoft's 8-bit YUV reference](https://learn.microsoft.com/en-us/windows/win32/medfound/recommended-8-bit-yuv-formats-for-video-rendering). Related reports in the original Wii U project include [issue 46](https://github.com/GaryOderNichts/moonlight-wiiu/issues/46) and [pull request 56](https://github.com/GaryOderNichts/moonlight-wiiu/pull/56).

The color change was developed from WarpU RC3.9, the WUT decoder interface and standard SDR equations. The implementation and UI tasks used separate contexts with no external streaming fork as input. The reviewer had previously examined another fork. No new donor branch, code or assets were imported.

## Reproduce the host checks

From the source root, run the following commands. The first two use the C compiler and Python standard library. The third needs FFmpeg with libx264 and ffprobe. The last requires Playwright, Chromium and Pillow.

```sh
python3 tests/color/run.py
python3 tests/color/gx2.py
python3 tests/color/h264.py
python3 tests/color/pattern.py
```

The packaged shader test interprets its specific arithmetic instructions with values from the production C code. The optional H.264 test samples the center of 28 flat patches in an 854 × 480 synthetic frame at QP 12, for four range/matrix combinations. On FFmpeg 7.1.6 the largest absolute RGB channel error was 1 code value in each case. The legacy values were 36 and 50 for limited BT.601 and BT.709, 26 and 42 for full. These results describe the synthetic patch centers only. Validation of the WUT callback, actual GX2 output, frame timing, GamePad panel and TV is pending.

After changing a shader, regenerate the paired header with the [decaf-emu](https://github.com/decaf-emu/decaf-emu/releases/tag/release) Latte assembler and `xxd` as described in `src/wiiu/shaders/build-shaders.sh`. The console build consumes the checked-in header.

## RC3.9.3 · adaptive chroma

The same display path handles Sunshine, Steam Remote Play and the Switch relay through Sunshine. Point sampling stays on Y. Adaptive uses point UV, linear UV and a linear Y sample centered on the current two-by-two block. The blend toward interpolated UV is min(1, ((Y − block_mean) / 32)²) in eight-bit code units. This keeps aligned blocks intact when luma is flat. Four texture reads per output pixel replace two. There is no extra frame buffer. The original pixel shader remains available if the adaptive shader cannot be loaded.

Set chroma_filter to 2 for Adaptive (default), 1 for Linear or 0 for Point. Hold L or R on Resume to preview Point or Adaptive. Legacy levels force Point during ordinary playback. Use the [phone checklist](physical-lab.md) to compare render cost and clarity. No measured console throughput is claimed.

Reproduce from the source root with Python 3, a C compiler, FFmpeg with libx264, Pillow and NumPy. Run tests/color/gated.py for packed instructions, cube.py for flat patch centers, scenes.py for QP 18 UI and stripes, and motion.py for a synthetic 3.5 Mbps target. The long four-neighbor luma-guided model in motion.py is an offline comparator. The console implements the cheaper gated variant only. Small differences across x264 runs are expected.

Steam fallback reads the initial SDR signal from field 6 in CStartVideoDataMsg. It does not negotiate new capabilities or parse optional per-frame Steam headers. See the [public protocol schema](https://github.com/SteamDatabase/Protobufs/blob/master/steam/steammessages_remoteplay.proto) and [Chung, Liang and Wang on screen content reconstruction](https://pubmed.ncbi.nlm.nih.gov/30307864/) for context. The gate is an independent heuristic.
