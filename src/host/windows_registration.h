#ifndef ASCIIWALL_WINDOWS_REGISTRATION_H
#define ASCIIWALL_WINDOWS_REGISTRATION_H

#include <windows.h>

BOOL autostart_set(BOOL on);
BOOL autostart_get(BOOL *on);
BOOL screensaver_set(BOOL on);
BOOL screensaver_get(BOOL *on);
BOOL screensaver_start_now(void);
void refresh_windows_package_registrations(void);

#endif
