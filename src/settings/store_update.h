#ifndef ASCIIWALL_STORE_UPDATE_H
#define ASCIIWALL_STORE_UPDATE_H

#include <windows.h>

#define STORE_UPDATE_TIMER 1

typedef enum {
    STORE_UPDATE_IDLE,
    STORE_UPDATE_CHECKING,
    STORE_UPDATE_CURRENT,
    STORE_UPDATE_AVAILABLE,
    STORE_UPDATE_FAILED
} StoreUpdateState;

BOOL store_update_supported(void);
StoreUpdateState store_update_begin(HWND owner, BOOL manual);
StoreUpdateState store_update_poll(HWND owner);
void store_update_cancel(HWND owner);
BOOL store_update_open_listing(HWND owner);

#endif
