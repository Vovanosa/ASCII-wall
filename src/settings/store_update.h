#ifndef ASCIIWALL_STORE_UPDATE_H
#define ASCIIWALL_STORE_UPDATE_H

#include <windows.h>

#define STORE_UPDATE_TIMER 1
#define STORE_UPDATE_RESULT (WM_APP + 3)
#define STORE_UPDATE_NOTICE_MS 5000

typedef enum {
    STORE_UPDATE_IDLE,
    STORE_UPDATE_CHECKING,
    STORE_UPDATE_READY,
    STORE_UPDATE_CURRENT,
    STORE_UPDATE_INSTALLED,
    STORE_UPDATE_DEFERRED,
    STORE_UPDATE_DRAFT_PENDING,
    STORE_UPDATE_FAILED
} StoreUpdateState;

void store_update_init(void);
BOOL store_update_supported(void);
StoreUpdateState store_update_begin(HWND owner, BOOL manual);
StoreUpdateState store_update_poll(HWND owner, BOOL can_install);
StoreUpdateState store_update_install(HWND owner);
void store_update_cancel(HWND owner);

#endif
