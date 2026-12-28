# Network Lab · WarpU RC3.9.9

## Сначала без консоли

Откройте **study/index.html** из архива Network Lab. В отдельном файле релиза **WarpU-Network-Lab.html** тот же отчёт. Смотрите сразу на три колонки. Сколько кадров пришло вовремя, сколько кадров отсутствует и сколько собрано с опозданием. «Подряд» покажет самый длинный провал. Фильтр сверху оставляет один уровень FEC для всех каналов.

В чистом сценарии кадр содержит десять пакетов данных по 1376 полезных байт. При 60 fps это 6,60 Мбит/с. С заголовками RTP и видео передача требует 6,76 Мбит/с UDP, с 20% FEC уже 8,11 Мбит/с. Поэтому на узком канале в 7,5 Мбит/с даже идеальная доставка может создать устойчивое отставание. На реальном адаптере Wii U проверяйте запас полосы отдельно. Эта модель исключает прочий трафик, заголовки IP и Ethernet, ограничения очереди роутера и работу ОС.

## Как повторить

Распакуйте архив полностью. Нужен Python 3.10 или новее. Используйте новое имя выходной папки при каждом запуске. Windows x64 в архиве GitHub Release получает готовый rtplab.exe. На macOS и Linux установите компилятор C. Команда соберёт утилиту во временной папке. Сеть и права администратора для прогона не требуются.

```powershell
py -3.13 tools/network_lab/report.py --runner tools/network_lab/rtplab.exe --out first-run
```

```sh
python3 tools/network_lab/report.py --out first-run
```

Откройте first-run/index.html. Для быстрой проверки можно добавить `--frames 60`. Вернуться к исходному опыту можно без дополнительных параметров.

## Парный прогон с WarpU Home

1. Используйте клиент из этого релиза и [ветку Home для RC3.9.9](https://github.com/onesparecycle/WarpUHome/tree/lab/windows-rc399). В Windows нужны сборки **WarpU Home Windows comparison** и **WarpU Auto Lab** с одним SHA Home. Убедитесь, что в warpu-lab.yml закреплён SHA клиента из релиза. Сохраните рабочую конфигурацию и ключи. Для сравнения достаточно портативной сборки.
2. Начните с Ethernet на компьютере и консоли, 854×480, 60 fps, H.264 SDR. Запишите активные битрейт, FEC, размер пакета и режим кодера. На консоли откройте Feature Lab, включите **Home feedback** и запись **Per frame**. Примените до подключения. Обратная связь по умолчанию выключена. Включение Live и удалённого управления для этого теста не требуется.
3. Полностью завершите Home в трее. Запустите с [WARPU_SENDER_TRACE=1](https://github.com/onesparecycle/WarpUHome/blob/lab/windows-rc399/docs/warpu/telemetry.md). Обновите список после сопряжения. Одно подключение, один и тот же игровой эпизод, 75 секунд. Отключитесь штатно. Сохраните папку warpu-sender и три файла с общим именем с SD, оканчивающиеся на -frames.csv, -summary.csv и -events.csv.
4. В **WarpU Lab → Sender timing** запустите **Match frames with Wii U**. Этот отчёт сводит отправку, декодирование и возврат рендера по номеру сессии и кадра. Затем **Measure sender trace** покажет доступные счётчики клиента из transport.csv. Пропущенный отчёт не означает нулевые потери. Часы компьютера и консоли не синхронизированы.
5. Нажмите **Network Lab · Replay 60 fps / 1392** для записи с такими настройками. Выберите папку Home. Откроется модель по реальному расписанию отправки, с синтетическим содержимым. Для других параметров и macOS используйте [инструкции экспорта](https://github.com/onesparecycle/WarpUHome/blob/lab/windows-rc399/tools/warpu_lab/network-lab.md). После экспорта добавьте к команде запуска `--home PATH_TO_SCHEDULE_FOLDER` вместо `--frames`.
6. Повторите AB BA AB с **одним** изменением. Например, для проверки Frame age выберите Auto при выключенном Newest frame. Для отдельной серии сравните фиксированный FEC с WARPU_ADAPT_FEC=1 на совместимом Home. Сохраните версию обоих компонентов. Проведите контрольный прогон без записи на SD. Соединение с обычным Sunshine по-прежнему поддерживается.

Если Windows отправляет пакеты по одному, сохраните также fallback.csv из нового Home. При отсутствии этих меток времени, нескольких блоках FEC в одном кадре, потере записей или смене размера экспорт остановится. Эти случаи нельзя точно восстановить по имеющимся таблицам. Используйте обычный отчёт отправителя. Не удаляйте проблемные кадры вручную. Не публикуйте исходные логи, ключи или папку runtime.

## Decoder 2.0

В автономном режиме с Live off нажмите вниз → ZR → плюс. A запускает 44 случая, X запускает 52, Y выполняет 3 × 52. Все 19 файлов WDB должны соответствовать сборке. По завершении выберите три CSV в Studio или в Auto Lab. В CSV v2 первые 60 подач прогревают декодер. Далее фиксируются подачи 61–240. Если декодер отдаёт изображение на вызов позже, это текстуры 60–239. Последняя подача остаётся без измерения, что отмечено в pending_tail. Старые CSV открывайте отдельной серией.

Сравните P99 шага цикла и P99 ожидания текстуры от начала подачи соответствующего кадра. Второе значение может включать отрисовку предыдущего кадра и паузу цикла. Для оценки момента появления изображения на панели используйте камеру. Для дифференциального сравнения цвета достаточно одной камеры и одной панели.

## Reproduce and inspect the experiment

Run the command above from the extracted Network Lab archive or a client checkout. On Windows, build from the checkout with tools/network_lab/windows.ps1 in PowerShell with MinGW-w64 and Python on PATH. The release archive includes the Windows runner and its corresponding source. On Linux and macOS the Python command compiles the runner on demand. No SDK, packet capture, elevated privilege or network connection is needed. The standalone HTML report works offline.

The full study has ten link conditions, four nominal redundancy levels, three deterministic seeds and 600 frames per run. Each packet ordinal consumes three random draws. Different FEC levels change the mapping from packet ordinals to frames, so only the impairment sequence is shared. A narrow, unbounded serialization queue accumulates delay across frames. Service is rounded up to whole microseconds per UDP datagram. The first datagram pays one service interval plus 800 µs. Jitter is additive uniform delay. Bursts start with probability 0.25% on eligible packets and remove four consecutive packets. The hold case delays 2% by 20 ms. Inspect scenarios.csv for exact values.

The queue and Reed–Solomon code are compiled from the client's source. The sender builds valid synthetic data and parity. It starts with an established RTP sequence window near wraparound. Delivered frames must match generated payload bytes, order and headers. A recovered shard can precede a delayed original. Rejected packets include surplus parity. The deadline is one frame period from planned frame start. Reported p95 is the largest nearest-rank p95 among seeds with at least one delivered frame. Empty populations have no latency. The range is the observed spread across seeds, not a confidence interval. Queue CPU cost, network driver behavior, real decoder cadence and display scanout are outside this model.

The paired Windows kit offers two distinct checks under Sender timing. **Match frames with Wii U** joins real paired captures. **Network Lab** replays the Home batch schedule in the native client queue. For other modes export using Home's tools/warpu_lab/network_lab.py. The replay uses the schedule's packet counts and send offsets. In scheduled mode the data_shards and fec_percent columns in scenarios.csv and results.csv are placeholders. The real geometry is in schedule.csv. The reported byte count covers padded synthetic data. Elapsed times include captured host work before each send, then a simulated link. Never subtract clocks across machines.

### Custom inputs

Edit a copy of study/scenarios.csv. Run this from a POSIX shell in the extracted kit. Use a fresh trace path. An invalid row stops processing and invalidates the run.

```sh
sh tools/network_lab/build.sh ./rtplab
./rtplab --trace individual.csv < my-scenarios.csv > summary.csv
```

Keep the header. Each row uses integer fields. packet_size excludes 16 bytes of RTP overhead. Use a multiple of 16 from 64 to 1472. blocks is 1–4 with equal data_shards per block. Total shards per block cannot exceed 255. Redundancy rounds up. gap_us is minimum spacing between transmission starts. delay_us includes first packet serialization and propagation. jitter_us, loss_ppm, burst, reorder_ppm and reorder_us control the injected impairments. The native limit is 36,000 frames and one million packets per row. Home export is limited to 8,192 frames and one block per frame.

Keep results.csv, frames.csv, report.json and scenarios.csv together. For a meaningful live test retain both Git revisions, compare one change at a time in AB BA AB order and repeat without logging. No hardware performance or color improvement is implied by these simulations.
