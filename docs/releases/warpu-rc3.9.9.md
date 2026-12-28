## WarpU RC3.9.9 · Network Lab + Decoder 2.0

This experimental build pairs WarpU with [WarpU Home](https://github.com/onesparecycle/WarpUHome/tree/lab/windows-rc399). Ordinary Sunshine remains supported. Home feedback and adaptive experiments are opt-in. No real Wii U performance claim is made.

- **Network Lab** replays synthetic losses, bursts, jitter, late packets and congestion through the client's actual RTP queue and Reed–Solomon implementation. Every delivered payload is checked. The public study covers 120 deterministic runs, 72,000 frames and 846,000 packets. Inspect missed deadlines alongside lost frames.
- **Decoder 2.0** records the ID of the texture actually returned by the decoder, the submission that produced it, time to output and any unconfirmed tail. Compare step and output P99 on the console, in Studio or in the matching Home kit. Keep v1 CSVs in a separate series.
- **WarpU Home** can correlate opted-in receiver windows with sender timing. The paired Auto Lab replays recorded batch timings in the receiver. Its Windows build and decoder kits are available in [Home Actions](https://github.com/onesparecycle/WarpUHome/actions?query=branch%3Alab%2Fwindows-rc399). Use the same Home revision throughout a comparison. The opt-in Frame age policy skips a stale decoded frame only when a newer one is available.

### What the offline study shows

At 1% independent packet loss, 0% FEC missed 163 of 1,800 frames. With 20% FEC every frame met its deadline in those three runs. Four-packet bursts still cost 45 frames at 20% FEC. In the 7.5 Mbps model, 20% FEC pushed the offered load past capacity. All frames arrived but 1,797 were late. This unbounded queue illustrates a trade-off. Do not select real hardware defaults from these numbers.

### Downloads

| File | Purpose |
| --- | --- |
| WarpU-RC3.9.9-Aroma.zip | Full SD kit for the Wii U Menu under Aroma, with Studio and 19 clips |
| WarpU-RC3.9.9-HBL.zip | Full SD kit for Homebrew Launcher with RPX, metadata, Studio and 19 clips |
| warpu-rc3.9.9.wuhb | Standalone Aroma application, requires matching clips for Decoder Lab |
| WarpU-Network-Lab.html | Standalone synthetic results in Russian, download and open locally |
| WarpU-Network-Lab-RC3.9.9.zip | Windows x64 replay tool, native sources, offline report, JSON, CSV and bilingual guide |
| WarpU-Optical-Lab-RC3.9.9.zip | Windows and macOS camera companion |
| WarpU-Lab-RC3.9.9.md | Studio and decoder instructions |
| WarpU-Field-Lab-Demo.html | Synthetic optical rehearsal |
| WarpU-Studio-RC3.9.9.png | Studio preview |
| WarpU-lamp.png | Optional optical marker |
| WarpU-RC3.9.9-Git.zip | Incremental Git bundle from 3521330, the RC3.9.8 release |
| SHA256SUMS.txt | SHA-256 for all eleven assets above |

### Первый запуск

Скачайте один полный комплект для Aroma или HBL. Сохраните warpu.conf, keys и runtime. Уберите предыдущий исполняемый файл и перенесите все 19 клипов из нового комплекта. Для автономной проверки декодера отключите Live и нажмите вниз → ZR → плюс → Y. Откройте три CSV вместе в Studio.

Для первого знакомства без консоли откройте WarpU-Network-Lab.html. [Подробная инструкция](https://github.com/onesparecycle/moonlight-wiiu/blob/warpu-rc3.9.9/docs/network-lab.md) объясняет, как повторить тест по журналу отправителя и сопоставить его с записью Wii U. Реальную задержку, стабильность 480p60 и цвет экрана ещё предстоит измерить. Оптические тесты могут содержать резкие вспышки.
