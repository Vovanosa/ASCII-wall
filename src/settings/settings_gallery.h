#ifndef ASCIIWALL_SETTINGS_GALLERY_H
#define ASCIIWALL_SETTINGS_GALLERY_H

#include "settings_layout.h"

#define ID_DISCOVER_CARD 620

typedef struct {
    unsigned id;
    const WCHAR *title;
    size_t entry; // Lazy poster and option lookup. SIZE_MAX is the configured Lua script.
    BOOL tunable;
} WallpaperItem;

WallpaperItem gallery_item(size_t slot, BOOL custom);
HWND gallery_show(SettingsLibrary *library, BOOL gallery, BOOL custom);
int gallery_slot(const SettingsLibrary *library, int id, HWND source);
void gallery_hover(SettingsLibrary *library, HWND h, UINT m);
BOOL gallery_key(const SettingsLibrary *library, HWND source, WPARAM key, int width);
void gallery_draw(SettingsAppearance theme, const DRAWITEMSTRUCT *item, const WCHAR *title,
                  HBITMAP poster, BOOL hovered, BOOL active, BOOL playing);

#endif
