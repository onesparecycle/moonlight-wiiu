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
    KEY(DOWN); KEY(PLUS); KEY(LEFT); KEY(DOWN); KEY(RIGHT); KEY(A); KEY(B);
    assert(page==HOME && !ui_prefs.ru && !ui_prefs.contrast);
    FILE *f=fopen(UI_STORE,"wb");
    assert(f && fwrite("WUI1",1,4,f)==4 && !fclose(f));
    locale_loaded=false; locale_load();
    assert(!ui_prefs.ru && !ui_prefs.contrast);
    remove(UI_STORE);
}
