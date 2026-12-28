// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "decoder_lab.h"

static bool decoder_page,bench_cancelled;

static void decoder_draw(void)
{
    bool ru=ui_prefs.ru;
    header("Auto Lab  /  Decoder 52");
    ui_face(ui_rect(62,115,1156,465),26,UI_NORMAL);
    centered(85,184,32,1110,TAG,bench.running ? "H.264   /   RAM" :
        bench.error ? bench.error : bench_cancelled ? (ru ? "Остановлено" : "Stopped") :
        *bench.filename ? (ru ? "Тест завершён" : "Complete") :
        (ru ? "Локальный тест H.264" : "Local H.264 test"));
    if (bench.passes==3) {
        label(115,255,28,1060,INK,"%s %u / 3    %s    %s",ru ? "Прогон" : "Pass",
              bench.pass,bench.mode,bench_cases[bench.index].name);
        label(115,318,27,1060,INK,"OK  %u / %u     %s  %u",bench.completed,bench.count,
              ru ? "Ошибок за серию" : "Failures in series",bench.failed+bench.prior_failed);
        for (unsigned i=0;i<3;i++) if (bench.files[i])
            label(115+345*i,382,24,330,TAG,"decoder-%03u.csv",bench.files[i]);
        paragraph(115,484,24,1050,MUTED,bench.running ?
            (ru ? "B остановит всю серию. Не извлекайте SD." : "B stops all passes. Keep the SD card inserted.") :
            bench.error || bench_cancelled ?
            (ru ? "Серия неполная. Проверьте SD и повторите тест." : "Incomplete series. Check SD and retry.") :
            (ru ? "Выберите эти три CSV вместе в WarpU Studio." : "Select all three CSV files together in WarpU Studio."));
    } else if (*bench.filename) {
        label(115,255,28,1060,INK,"%s    %s    %s",bench.filename,bench.mode,bench_cases[bench.index].name);
        label(115,318,27,1060,INK,"OK  %u / %u     %s  %u",bench.completed,bench.count,
              ru ? "Ошибки" : "Failed",bench.failed);
        if (bench.fps_tenths)
            label(115,382,26,1060,TAG,"%s  %d.%d fps    P99  %d us",
                  ru ? "Шаг обработки" : "Processing step",bench.fps_tenths/10,
                  bench.fps_tenths%10,bench.p99_us);
        paragraph(115,484,24,1050,MUTED,bench.running ?
            (ru ? "B остановит тест даже во время показа видео." : "Press B to stop even during playback.") :
            (ru ? "Откройте CSV с SD в WarpU Studio. Папка wiiu/apps/warpu." :
                  "Open the SD report in WarpU Studio from wiiu/apps/warpu."));
    } else {
        paragraph(115,265,26,1050,INK,ru ?
            "Без ПК и камеры. Сначала декодер, затем GX2, ТВ и ТВ с GamePad. От 360p30 до 1080p60." :
            "No PC or camera. Decoder, GX2, TV, then TV with GamePad. From 360p30 to 1080p60.");
        paragraph(115,420,24,1050,MUTED,ru ?
            "X добавит CAVLC, срезы и опорные кадры. Y запустит три расширенных прогона. Нужна SD с папкой decoder." :
            "X adds CAVLC, slices and references. Y runs three extended passes. Requires decoder folder on SD.");
    }
    if (bench.completed) {
        unsigned tenths=(bench.output_p99_us/10+5)/10;
        label(115,427,24,1060,INK,"%s  %u.%u %s     %s",
              ru ? "Последний успех · текстура P99" : "Last success · texture P99",
              tenths/10,tenths%10,ru ? "мс" : "ms",
              bench.lag_frames ? (ru ? "Отставание на 1 кадр" : "One frame behind") :
                                 (ru ? "Без сдвига" : "Same submission"));
    }
    const struct key_hint keys[]={{"B",bench.running ? "Stop" : "Back"},{"A",ru ? "Базовый 44" : "Standard 44"},
                                  {"X",ru ? "Полный 52" : "Full 52"},{"Y","3x"}};
    footer(keys,bench.running ? 1 : COUNT(keys));
}

static void decoder_update(uint32_t buttons)
{
    if (buttons&VPAD_BUTTON_B) {
        if (bench.running) { bench_stop(); bench_cancelled=true; }
        else { decoder_page=false; dirty=true; return; }
    } else if (!bench.running && (buttons&(VPAD_BUTTON_A|VPAD_BUTTON_X|VPAD_BUTTON_Y))) {
        bench_cancelled=false;
        bench_start(buttons&VPAD_BUTTON_Y ? BENCH_REPEAT : (buttons&VPAD_BUTTON_X)!=0);
    } else if (bench.running) {
        bench_tick();
        if (bench.running && bench.frames) return;
    }
    decoder_draw();
    Font_Draw_TVDRC();
}
