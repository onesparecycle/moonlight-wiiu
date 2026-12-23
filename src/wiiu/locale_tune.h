// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <string.h>

// Desktop is the exact Sunshine app name. Keep it unchanged in every hint.
static inline const char *tr_tune(const char *text)
{
    static const char *const labels[][2]={
        {"Calibrate","Автоподбор"},
        {"Preview results","Итоги"},
        {"Calibration","Калибровка"},
        {"Three Desktop runs","Три теста Desktop"},
        {"Measured on client","Замеры на Wii U"},
        {"Smooth","Плавность"},
        {"Responsive","Отклик"},
        {"Quality","Качество"},
        {"Goal","Цель"},
        {"Review","Проверить"},
        {"Start","Начать"},
        {"Apply","Применить"},
        {"Suggested","Рекомендуем"},
        {"Passed","Пройдено"},
        {"Check","Проверить"},
        {"Connect to a paired Sunshine PC first.","Подключитесь к компьютеру, уже сопряжённому с WarpU через Sunshine."},
        {"Choose Desktop in Apps and come back.","Выберите Desktop в списке приложений и вернитесь к калибровке."},
        {"Enable GamePad and choose Direct first.","Включите GamePad и выберите прямой ввод."},
        {"Resolve settings warnings and leave Recovery first.","Устраните ошибки настроек и выйдите из режима восстановления."},
        {"Test stopped. Original settings restored. Check Desktop and reconnect.","Тест прерван. Настройки возвращены. Проверьте Desktop и подключитесь снова."},
        {"Test profile applied in memory. Press Minus to save it.","Профиль применён временно. Для сохранения нажмите минус."},
        {"3000 kbps   /   FIFO   /   8 ms","3000 кбит/с   /   По очереди   /   8 мс"},
        {"3500 kbps   /   Newest   /   4 ms","3500 кбит/с   /   Свежий кадр   /   4 мс"},
        {"5000 kbps   /   FIFO   /   8 ms","5000 кбит/с   /   По очереди   /   8 мс"},
        {"SDL 512 / 40 ms","SDL 512 / 40 мс"},
        {"SDL 1024 / 60 ms","SDL 1024 / 60 мс"},
        {"Prefer steady frames and fewer drops.","Важнее всего ровная смена кадров с минимумом пропусков."},
        {"Prefer short queues and faster polling. This is not a latency measurement.","Короткие очереди и частый опрос. Тест не измеряет задержку до экрана."},
        {"Prefer the highest bitrate that passed the checks.","Выбрать самый высокий битрейт среди профилей, прошедших тест."},
        {"No reliable result. Keep your original settings.","Нет надёжного результата. Лучше оставить прежние настройки."},
        {"A applies the suggested profile in memory. B keeps your original settings.","A временно применит рекомендацию. B оставит прежние настройки."},
        {"X starts three reconnects. Disconnect in Quick controls to cancel.","X запустит три подключения. Отмена через «Отключиться» в быстром меню."},
        {"Loop the motion test with audio. Allow 4 minutes. Keep the scene running.","Запустите тест движения со звуком по кругу. Оставьте его на четыре минуты."}
    };
    for (size_t i=0;i<sizeof labels/sizeof labels[0];++i)
        if (!strcmp(text,labels[i][0])) return labels[i][1];
    return text;
}
