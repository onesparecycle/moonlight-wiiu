// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
static void locale_flows(void)
{
    FT_Face probe=NULL;
    assert(!FT_New_Memory_Face(ft_lib,fallback_sans,sizeof fallback_sans,0,&probe));
    assert(FT_Get_Char_Index(probe,0x401) && FT_Get_Char_Index(probe,0x451));
    for (int i=0x410;i<=0x44f;++i) assert(FT_Get_Char_Index(probe,i));
    FT_Done_Face(probe);
    for (int i=1;i<COUNT(locale_ru);++i) assert(strcmp(locale_ru[i-1][0],locale_ru[i][0])<0);
    assert(page==HOME && !ui_prefs.ru && !ui_prefs.contrast);
    KEY(DOWN); KEY(PLUS); assert(page==APPEARANCE);
    KEY(RIGHT); assert(visible("Язык меню")); KEY(B);
    assert(page==ABOUT && !ui_prefs.ru);
    tap_footer(VPAD_BUTTON_PLUS); tap(250,165); tap(240,300);
    assert(ui_prefs.ru && ui_prefs.contrast); shot("39-ru-language");
    tap_footer(VPAD_BUTTON_A); assert(page==ABOUT);
    ui_prefs=(UiPrefs){0}; locale_loaded=false;
    KEY(B); assert(page==HOME && ui_prefs.ru && ui_prefs.contrast);
    char *old_app=c.app;
    c.app="Play"; dirty=true; press(0);
    assert(visible("Play") && visible("Играть"));
    c.app=old_app; dirty=true; press(0); shot("39-ru-home");
    KEY(Y); assert(page==ADDRESS && visible("IP-адрес")); shot("39-ru-ip");
    KEY(PLUS); assert(editor.mode==IP_DIGITS && visible("Цифры"));
    shot("39-ru-digits");
    KEY(B); KEY(X); assert(page==KEYBOARD && visible("Имя компьютера"));
    strcpy(host_text,"8.8.8.8"); KEY(A);
    assert(editor.mode==IP_CONFIRM && visible("Проверка IP") && state==STATE_CONNECTED);
    KEY(B); KEY(B); assert(page==HOME);
    menu_startup("Reading warpu.conf"); assert(visible("Запуск WarpU"));
    menu_status("Connecting","Play",false); assert(visible("Play"));
    menu_pair("0185","Play"); assert(visible("Play"));
    KEY(LEFT); assert(visible("Проверка потока")); KEY(B);
    have_report=true;
    mock_trial=(TrialResult){.width=854,.height=480,.fps=60,.bitrate=3500,
        .duration_us=TRIAL_US,.frames=3540,.p50_us=16667,.p95_us=17103,.p99_us=20450,
        .worst_us=266811,.gap33=16,.gap50=9,.gap100=2,.logged=true,.drops=2,.trims=1};
    KEY(LEFT); assert(visible("Полная минута")); KEY(X); assert(visible("Интервалы кадров"));
    KEY(B); KEY(B); assert(page==HOME);
    have_report=false; mock_trial=(TrialResult){0};
    KEY(PLUS); assert(page==OPTIONS);
    for (int i=0;i<18;i++) KEY(DOWN);
    KEY(Y); assert(page==RECOVERY); shot("39-ru-recovery"); KEY(B);
    KEY(STICK_R); assert(page==HELP);
    for (int i=0;i<H_COUNT;++i) {
        assert(visible(tr(help_cards[help.topic].name)));
        if (help.topic==H_START) shot("39-ru-help");
        KEY(DOWN);
    }
    KEY(Y); assert(page==DOCTOR); shot("39-ru-doctor"); KEY(B); KEY(B);
    quick_reset(false,false);
    uint32_t chord=VPAD_BUTTON_L|VPAD_BUTTON_R|VPAD_BUTTON_PLUS;
    assert(quick_input(chord,chord) && quick_input(0,0));
    quick_canvas=true;
    progress=0; lease=DSU_SUBSCRIBED;
    assert(quick_prepare() && visible("Меню игры") && visible("DSU активен"));
    assert(visible("Зажмите X для цветов RC3.9"));
    assert(visible("Прогрев 0 / 15 с") && visible("Закрыть игру"));
    shot("39-ru-quick");
    progress=32; lease=DSU_WAITING;
    assert(quick_prepare() && visible("Тест 17 / 60 с") && visible("Ждём DSU"));
    lease=DSU_INACTIVE; progress=TRIAL_TOTAL;
    assert(quick_prepare() && visible("Тест завершён"));
    assert(quick_input(VPAD_BUTTON_UP,VPAD_BUTTON_UP));
    assert(quick_input(VPAD_BUTTON_A,VPAD_BUTTON_A));
    assert(quick_prepare() && visible("Закрыть игру на ПК?"));
    quick_reset(false,true);
    progress=TRIAL_OFF; quick_canvas=false;
    dirty=true; press(0);
    KEY(DOWN); KEY(PLUS); KEY(LEFT); KEY(DOWN); KEY(RIGHT); KEY(A); KEY(B);
    assert(page==HOME && !ui_prefs.ru && !ui_prefs.contrast);
    FILE *f=fopen(UI_STORE,"wb");
    assert(f && fwrite("WUI1",1,4,f)==4 && !fclose(f));
    locale_loaded=false; locale_load();
    assert(!ui_prefs.ru && !ui_prefs.contrast);
    remove(UI_STORE);
}
