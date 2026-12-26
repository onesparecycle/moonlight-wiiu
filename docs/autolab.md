# WarpU Optical Lab · RC3.9.4

Один ролик, два экрана, один запуск. На компьютере нужна обычная графическая сессия. Анализ локальный. Запись содержит всё вокруг экранов, поэтому для разбора передавайте только отчёт JSON. Тест использует крупные контрастные меняющиеся полосы. Если они вызывают дискомфорт, прервите тест клавишей Esc.

## Подготовка

1. Установите сборку для своего загрузчика по START-HERE.txt. В Windows или macOS откройте терминал в папке Desktop из архива. В отдельном архиве помощника откройте корень распакованного архива.
2. Используйте Python 3.11 или 3.12. На Mac выполните команды ниже. На Windows создайте окружение через `py -3.12 -m venv .venv` и замените `.venv/bin/python` на `.venv\Scripts\python.exe`. Установка пакетов требует интернета.

```sh
python3 -m venv .venv
.venv/bin/python -m pip install -r tools/requirements-lab.txt
```

3. Выберите на ПК основной экран 16∶9, который захватывает Sunshine. Отключите HDR, Night Shift, True Tone, автоматическую яркость и уведомления. Оставьте неизменными параметры кодировщика и яркость GamePad. На Wii U выберите сопряжённый Sunshine → Apps → Desktop, Direct с GamePad. Проверьте обычную трансляцию и вернитесь на Home с подключённым компьютером. Завершите другие игровые сеансы до теста.
4. Поставьте iPhone горизонтально на упор. Основная камера 1×, оригинальная запись 1080p 120 fps, при достаточном освещении можно 240. Монитор слева, GamePad справа, центры на одной горизонтали. Подвиньте GamePad к камере, чтобы каждый экран занял хотя бы четверть ширины кадра. Нужны все четыре угла каждого дисплея с запасом. Избегайте отражений, пересветов, полос и смаза. Зафиксируйте фокус и экспозицию, по возможности также баланс белого. Не меняйте ракурс. Если оба дисплея не в фокусе, отодвиньте телефон и увеличьте освещённость без бликов.
5. На Home нажмите Down → ZR → Full WarpU test → X, проверьте имя ПК и подтвердите кнопкой A. Только в своей доверенной сети. Разрешение временно даёт доступ к запуску тестов и проверке SD. Запустите команду с адресом Wii U и наберите временный код в скрытом поле, пока не нажимая Enter.

```sh
.venv/bin/python tools/autolab.py run 192.168.1.25
```

6. Дважды нажмите B, чтобы скрыть код и выйти на Home. Только теперь включите видеозапись и нажмите Enter. В течение примерно минуты не трогайте устройства. Дождитесь всех цветных заливок и закрытия окна. Остановите запись. Откройте Live и отключите доступ кнопкой Y. При сбое связи проверьте состояние на консоли и завершите тест вручную, если он ещё идёт.
7. Скопируйте неизменённый оригинал MOV на компьютер. Экспорт с замедлением до 30 fps, мессенджеры и монтаж меняют время событий. Одна запись на запуск. Сохраните ролик до проверки результата.

```sh
.venv/bin/python tools/autolab.py analyze IMG_1234.MOV --out test01
```

Откройте test01.html. В test01.json есть исходные разности по ячейкам и задержки отдельных событий. Выбирайте новое имя для каждой записи. Код возврата 2 обозначает частичный результат или ошибку аргументов. При отсутствии меток проверьте захват именно полноэкранного окна, масштаб, ориентацию и резкость. Для повторной проверки только цвета можно снять GamePad крупно отдельно, сохранив тот же порядок действий. В отчёте тогда не будет задержки.

## Как читать результаты

- Временный профиль response задаёт 854 × 480, 60 fps, 3500 кбит/с. Тест управляет только собственным сеансом Sunshine Desktop. Закрытие возвращает исходные настройки. Steam и другие источники этим API не запускаются.
- Четыре маркера ArUco задают плоскость каждого экрана. Пятый рисует Wii U поверх кадра. Событие кодируется полосами с инверсией и проверкой чётности. Для каждого фильтра нужны хотя бы 8 из 12 пар. Измеряется оптическая разность монитор → GamePad по временным меткам кадров. Интервал камеры при 120 fps составляет 8,33 мс, при 240 fps — 4,17 мс. Развёртка, выдержка, монитор и обработка камеры добавляют погрешность. Задержка кнопки сюда не входит. Разницу меньше интервала камеры лучше перепроверить серией. Маркер требует дополнительной отрисовки, общей для всех трёх вариантов.
- Цвет сравнивается на одной панели. Для каждой из 55 зон берутся медианы RGB внутри ячейки и по времени. Из стрима вычитается среднее двух локальных эталонов. Числа отражают значения камеры в шкале 0–255. Это относительная проверка тракта, без абсолютных ΔE, ICC и коррекции гаммы. Для каждой из пяти заливок показаны собственный пространственный разброс и остаток после вычитания местного эталона.
- Base сохраняет текущую конфигурацию. Legacy служит контролем. Для рекомендации проверяются четыре принудительных комбинации диапазона и матрицы. Требуется выигрыш MAE больше максимума из двух уровней и p95 дрейфа, без ухудшения p95 ошибки и с допуском на тени и света. Порог дрейфа 6 и прочие границы экспериментальные. Сплошные цвета слабо различают фильтры на границах. Помощник не выбирает фильтр по этому тесту.
- Если предложены параметры, повторите съёмку с тем же сервером. Согласованные значения можно перенести в профиль конкретного компьютера и повторить запуск для проверки base. Если исходный профиль был legacy, сначала верните video_levels и video_matrix в auto для сравнения. Профиль SD автоматически не меняется.

## Reproduction and API

Run from the Desktop directory with Python 3.11–3.12, a GUI and the dependencies in tools/requirements-lab.txt. Pair Sunshine Desktop first. See docs/qa.md for consent and cleanup. Use a single original landscape 120/240 fps movie, monitor left and GamePad right at equal height. Start recording after hiding the code and before submitting the prompt. Run the two commands above. Keep the HTML and JSON locally. No network connection is needed for analysis.

Only an owned, running Full WarpU test accepts the additional signed commands. Use native and endref for identical local charts, base for configured playback, point/linear/gated for sampling, lim601/lim709/full601/full709 for matrix and range, legacy for old coefficients, and normal to release the overlay. Prefix dark, gray, red, green or blue with n for native or s for streamed. The desktop must display the corresponding target during each streamed step. The mode tag follows the renderer snapshot. Local quick controls take precedence. No persistent writes to profiles.

Run `python tests/autolab/test.py` from the source tree to simulate perspective, an H.264 camera and 50 ms delay. The simulated host and console use the same Python board definition. The test checks the generated native header, not physical GPU output. Use `python tools/lab_target.py` to print the generated header. Timing includes panel response relative to the monitor and is not end-to-end controller latency.
