#ifndef ASCIIWALL_SETTINGS_APPEARANCE_H
#define ASCIIWALL_SETTINGS_APPEARANCE_H

#include <windows.h>

enum { FONT_BODY, FONT_HEADER, FONT_HEADING, FONT_LINK, FONT_COUNT };

typedef struct {
    const HFONT *fonts;
    UINT dpi;
    BOOL high_contrast;
} SettingsAppearance;

typedef enum {
    SETTINGS_NAVIGATION, SETTINGS_PRESET_CARD, SETTINGS_VERSION_LINK, SETTINGS_SAVE_BUTTON
} SettingsButtonKind;

typedef struct {
    SettingsButtonKind kind;
    const WCHAR *label, *description;
    int preset;
    BOOL active;
} SettingsButton;

COLORREF settings_foreground(BOOL high_contrast);
BOOL settings_create_fonts(UINT dpi, HFONT fonts[FONT_COUNT]);
BOOL settings_draw_button(SettingsAppearance theme, const DRAWITEMSTRUCT *item, SettingsButton button);
void settings_draw_chrome(SettingsAppearance theme, HDC dc, RECT client, HICON icon, const WCHAR *version);

#endif
