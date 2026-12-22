#ifndef ASCIIWALL_SETTINGS_STORE_DIALOG_H
#define ASCIIWALL_SETTINGS_STORE_DIALOG_H

#include "store_update.h"

// Publish the modeless notice before disabling its owner or showing it.
// The owner destroys the notice on completion or shutdown.
BOOL settings_store_notice(HINSTANCE instance, HWND window, HWND *active_notice);
void settings_store_feedback(HINSTANCE instance, HWND window, StoreUpdateState result);

#endif
