#pragma once

#include "../config.h"
#include <client.h>

void menu_status(const char *title, const char *detail, bool error);
void menu_pair(const char *pin, const char *host);
void menu_update(PCONFIGURATION config, GS_CLIENT client, PSERVER_DATA server);
bool menu_touch_take(int *x, int *y);
void menu_close(void);
void menu_free_apps(PAPP_LIST apps);
