# Repeatable Desktop trials on Wii U

[По-русски](#проверка-на-wii-u) · [Live reference](live.md) · [Controller, picture and stereo checks](doctor-host.md)

This client repeats real Desktop sessions on the **selected, already paired Sunshine computer**. It compares three temporary 854 × 480, 60 FPS profiles. The console remains responsible for authorization, checking the computer and Desktop app, starting each stream, and measuring it. Python 3.8+ needs no third-party packages.

## Practice without hardware

Run in the project directory with both Python tools in the same folder.

```sh
python3 tools/warpu_qa.py --mock --log practice.jsonl
```

This uses a virtual clock and console. It asks for no code and creates no socket. Every row says `simulated: true`. The numbers are examples. Open [server/live.html](../server/live.html) offline and select the new JSONL file to inspect it. Use a new filename for each command.

## Before the first real run

1. On a private home LAN, connect the Wii U through Ethernet. Connect the computer by Ethernet too if possible. Use the same subnet. Do not forward ports. Live authenticates messages but the measurements are visible on the LAN.
2. Run Sunshine, unlock the desktop and leave one active display. Close other streamed games yourself. Choose one repeatable, continuously moving scene with continuous stereo sound. A looping local game recording at 60 FPS works. Keep it visible throughout all runs. Avoid a static desktop, browser video protection and unrelated downloads. Keep private windows off the shared screen.
3. On Wii U choose **Sunshine**, connect, pair and select **Apps → Desktop**. Use **Direct** with GamePad enabled. Leave Recovery and resolve configuration warnings. Test ordinary playback once. If controls or audio fail, use [Doctor](doctor-host.md) first. Reconnect to the paired computer and leave the console at Home.
4. On Home press **Down → ZR**, then choose **Full WarpU test** with Left or Right. Press **X**, verify the displayed computer, then **A** to authorize. This grants temporary control of trials, including an SD write check. The code is shown locally. Keep it out of screenshots, recordings, terminal arguments and issue reports.
5. On the computer run the command below with the **console's** private IPv4 address. Type the code at the hidden prompt. Press **B twice** on the GamePad to return to Home before submitting the code. Put your moving scene back in front. Leave the GamePad and other Live clients alone while the test runs.

```sh
python3 tools/warpu_qa.py 192.168.1.25 --log bench-01.jsonl
```

Each pass needs 15 seconds of warmup plus a 60-second measurement. Three passes take at least 3 minutes 45 seconds. Keep the computer awake. A local authorization lasts ten minutes from activation. The script cannot extend it. Afterward, **Down → ZR → Y** closes Live on Wii U. Check your restored settings. Sunshine's Desktop app stays open.

## What changes during the test

| Profile | Video, kbit/s | Input interval | Audio buffer | Audio cap | Newest frame |
|---|---:|---:|---:|---:|---|
| `smooth` | 3000 | 8 ms | 1024 samples | 60 ms | Off |
| `response` | 3500 | 4 ms | 512 samples | 40 ms | On |
| `quality` | 5000 | 8 ms | 1024 samples | 60 ms | Off |

The driver checks SD and network first with `probe`. It applies a temporary profile, requests `start`, checks that the session owns the running stream, waits for `trial_s >= 75`, requests `stop` once and verifies the console returned to Home with the next `run` counter. It then asks for `results`. A disconnected Home can show `paired=0` between trials. The next launch rechecks the original computer and Desktop. The final `restore` requests the original plan. Nothing in this sequence saves a profile or closes the host app.

Choose a subset in order and repeat it for a consistency check. The limit is six trials per authorization. The script reserves 125 seconds before each start. A long startup or late entry may leave too little time for the last trial. Start a fresh authorization and run just the missing profiles.

```sh
python3 tools/warpu_qa.py 192.168.1.25 --profiles response,quality --cycles 2 --log bench-02.jsonl
```

## Reading a result

Each JSONL line contains the same Live envelope plus `profile`, `cycle` and simulation flags. Action snapshots describe the moment **before** dispatch. Look at accepted `results` rows for complete measurements. Each should have a unique increasing `run`. A successful command can still produce a failed performance test.

| Field | How to use it |
|---|---|
| `last_ms`, `frames` | Require 60000 ms and 3594–3606 draws. Divide by 60 for the observed average FPS. |
| `p95_gap_us`, `gap50` | The 95th percentile of intervals between draws must be positive and ≤20000 µs. The console pass flag additionally enforces p99 ≤22 ms, worst <30 ms, no consecutive intervals ≥25 ms and zero display drops. |
| `lost`, `trims` | Lost telemetry samples and audio trims must both be zero. These counters do not measure packet loss. |
| `pass` | The console also checks the worst interval, decode and SD errors, audio blocks and the availability of audio and display queue measurements. Require 1. |

Compare repeated runs of the same scene. A single failed profile does not prevent measuring the others. Choose the most consistent passing profile, then check the picture and controls in a real game. These are client draw and queue measurements. Measuring input-to-display latency requires a separate timed physical test. For a useful comparison, record both the button and screen in the same high-frame-rate camera view.

Exit codes are 0 for all trials passing, 3 for completed trials with a performance failure, 1 for an interrupted protocol or file problem, 2 for invalid arguments and 130 for Ctrl+C when cleanup completes.

## If it stops early

- Exceptions and Ctrl+C trigger best-effort cleanup. If the Start reply is lost, the client checks status for up to ten seconds before cleanup. It only requests a stop when the test owns a stream with the expected run number, frame rate and bitrate. It never retries an action. A lost acknowledgement can mean the console acted anyway. Check the console before restarting.
- A launch or disconnect may temporarily block replies. Status polling tolerates missed packets. After 100 seconds without a complete trial, a changed session, an early return to Home, or an unconfirmed stop, the client does not start another stream.
- To disconnect locally, use **L + R + Plus → Disconnect**. Avoid **Quit host app**. Return to Home, close Live with **Down → ZR → Y** and check settings. Reconnect and authorize a fresh code if needed.
- Log files are exclusive new files with mode 0600 on POSIX. Use a private folder on Windows. The driver keeps numeric metrics and fixed labels, discarding arbitrary text, addresses, application names and the code. Review logs before sharing. For automation, `--code-fd N` reads an inherited private descriptor.

## Проверка на Wii U

1. На компьютере запустите Sunshine и зациклите один и тот же подвижный ролик на 60 FPS со звуком. Оставьте его на переднем плане. Подключите Wii U и компьютер к одной доверенной сети.
2. На Wii U подключитесь к привязанному ПК, выберите **Программы → Desktop** и прямой ввод. Включите GamePad. Закройте активные игры на компьютере, выйдите из режима восстановления и устраните предупреждения.
3. На главном экране нажмите **вниз → ZR**, выберите **Полный тест WarpU**. Нажмите **X**, сверьте адрес компьютера и подтвердите кнопкой **A**. Запишите адрес самой консоли. Держите код в секрете.
4. Выполните команду из раздела выше со своим адресом Wii U и новым именем журнала. Введите код в скрытом приглашении. Перед нажатием Enter дважды нажмите **B** на GamePad. Оставьте ролик на переднем плане.
5. Каждый профиль проходит 15 секунд прогрева и минуту измерения. В журнале смотрите строки `results`. Для полного успешного замера нужны `last_ms=60000` и `pass=1`. Метка `simulated=true` означает учебный пример без консоли.
6. По окончании проверьте возврат настроек и выключите доступ через **вниз → ZR → Y**. При сбое сначала проверьте состояние консоли. Если поток ещё идёт, откройте меню игры через **L + R + Plus** и выберите **Отключиться**. Сеанс доступа истекает через десять минут.
