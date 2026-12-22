#ifndef ASCIIWALL_SETTINGS_APPEARANCE_H
#define ASCIIWALL_SETTINGS_APPEARANCE_H

#include <windows.h>
#include <commctrl.h>
#include "../host/environment.h"

void settings_set_text(HWND control, const WCHAR *text);

enum { FONT_BODY, FONT_HEADER, FONT_HEADING, FONT_LINK, FONT_TITLE, FONT_SMALL, FONT_COUNT };

typedef struct {
    COLORREF canvas, rail, panel, text, muted, line, edge, accent, on_accent, selection, selected_text;
} SettingsPalette;

typedef struct {
    const HFONT *fonts;
    UINT dpi;
    BOOL high_contrast;
    const SettingsPalette *colors;
    BOOL show_focus;
} SettingsAppearance;

// All layout distances are in 96-DPI units. Convert edges only at the HWND / GDI boundary.
enum { SETTINGS_ROW = 48, SETTINGS_NAV_STEP = 44, SETTINGS_BUTTON = 34, SETTINGS_GAP = 8 };
enum { SETTINGS_COMPACT_VERSION_WIDTH = ASCIIWALL_DEV ? 112 : 84 };
typedef struct {
    int width, height, rail, top, footer, pad, left, right, content_height;
    int tab_line, desktop, playback, desktop_rows, playback_rows;
    BOOL compact, stacked;
} SettingsLayout;

typedef enum {
    SETTINGS_NAVIGATION, SETTINGS_PRESET_CARD, SETTINGS_VERSION_LINK, SETTINGS_SAVE_BUTTON, SETTINGS_TAB
} SettingsButtonKind;

typedef struct {
    SettingsButtonKind kind;
    const WCHAR *label, *description;
    int preset;
    BOOL active;
} SettingsButton;

SettingsPalette settings_palette(BOOL dark, BOOL high_contrast);
BOOL settings_dark_mode(void);
BOOL settings_create_fonts(UINT dpi, HFONT fonts[FONT_COUNT]);
BOOL settings_draw_button(SettingsAppearance theme, const DRAWITEMSTRUCT *item, SettingsButton button);
BOOL settings_draw_control(SettingsAppearance theme, const NMCUSTOMDRAW *draw, COLORREF background, BOOL link);
void settings_draw_combo(SettingsAppearance theme, HWND combo, HDC dc);
void settings_draw_chrome(SettingsAppearance theme, HDC dc, const SettingsLayout *layout, const WCHAR *version);
void settings_draw_screen(SettingsAppearance theme, HDC dc, const SettingsLayout *layout);

#endif
