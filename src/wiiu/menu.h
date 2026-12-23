#pragma once

#include "../config.h"
#include <client.h>

void menu_startup(const char *detail);
void menu_status(const char *title, const char *detail, bool error);
void menu_pair(const char *pin, const char *host);
void menu_update(PCONFIGURATION config, GS_CLIENT client, PSERVER_DATA server);
bool menu_touch_take(int *x, int *y);
void menu_open_recovery(void);
void menu_open_hosts(PCONFIGURATION config);
bool menu_take_endpoint(const char *address, char out[16]);
void menu_close(void);
#if defined(__WIIU__) || defined(WARPU_LIVE_TEST)
#define WARPU_LIVE
void menu_live_stream(PCONFIGURATION config);
void menu_live_shutdown(void);
bool menu_qa_running(void);
#endif
void menu_free_apps(PAPP_LIST apps);
bool menu_tuning(void);
bool menu_tune_host(PSERVER_DATA server);
int menu_tune_desktop(GS_CLIENT client,PSERVER_DATA server);
void menu_tune_return(PCONFIGURATION config,bool complete);

// A launch belongs to one menu action. It never replaces the saved desktop.
typedef struct {
    int id;
    char name[256];
    bool motion;
} SwitchLaunch;
bool menu_take_switch(SwitchLaunch *out);
