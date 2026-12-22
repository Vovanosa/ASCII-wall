#include "settings_gallery.h"
#include "../discover/resources.h"

WallpaperItem gallery_item(size_t slot, BOOL custom) {
    if (!slot) return (WallpaperItem){ 0, custom ? L"Custom Lua" : L"Campfire",
                                       SIZE_MAX, !custom };
    size_t entry = slot - 1, count;
    discover_options(entry, &count);
    return (WallpaperItem){ discover_wallpaper_id(entry), discover_name(entry), entry, count != 0 };
}

// Return the visible Alchemy card for the warning tooltip.
HWND gallery_show(SettingsLibrary *library, BOOL gallery, BOOL custom) {
    HWND warning_target = NULL;
    if (!gallery) library->hot = NULL;
    for (size_t slot = 0; slot < LIBRARY_SIZE; slot++) {
        HWND card = library->cards[slot];
        if (gallery) {
            WallpaperItem item = gallery_item(slot, custom);
            settings_set_text(card, item.title);
            if (item.id == ID_DISCOVER_LEGACY_ALCHEMY) warning_target = card;
        }
        ShowWindow(card, gallery ? SW_SHOWNA : SW_HIDE);
    }
    return warning_target;
}

int gallery_slot(const SettingsLibrary *library, int id, HWND source) {
    if (!source || id < ID_DISCOVER_CARD || id >= ID_DISCOVER_CARD + LIBRARY_SIZE) return -1;
    int slot = id - ID_DISCOVER_CARD;
    return library->cards[slot] == source ? slot : -1;
}

void gallery_hover(SettingsLibrary *library, HWND h, UINT m) {
    if (m == WM_MOUSELEAVE && library->hot == h) {
        library->hot = NULL;
        InvalidateRect(h, NULL, FALSE);
    }
    if (m == WM_MOUSEMOVE && library->hot != h &&
        gallery_slot(library, GetDlgCtrlID(h), h) >= 0) {
        TRACKMOUSEEVENT track = { sizeof track, TME_LEAVE, h };
        TrackMouseEvent(&track);
        if (library->hot) InvalidateRect(library->hot, NULL, FALSE);
        library->hot = h;
        InvalidateRect(h, NULL, FALSE);
    }
}

BOOL gallery_key(const SettingsLibrary *library, HWND source, WPARAM key, int width) {
    int slot = gallery_slot(library, GetDlgCtrlID(source), source);
    if (slot < 0) return FALSE;
    int cols = settings_library_columns(width);
    int next = key == VK_LEFT ? slot-1 : key == VK_RIGHT ? slot+1 :
               key == VK_UP ? slot-cols : key == VK_DOWN ? slot+cols :
               key == VK_HOME ? 0 : key == VK_END ? LIBRARY_SIZE-1 : slot;
    if (next == slot) return FALSE;
    SetFocus(library->cards[max(0,min(next,LIBRARY_SIZE-1))]);
    return TRUE;
}

void gallery_draw(SettingsAppearance theme, const DRAWITEMSTRUCT *item, const WCHAR *title,
                  HBITMAP poster, BOOL hovered, BOOL active, BOOL playing) {
    HDC dc = item->hDC;
    int saved = SaveDC(dc);
    if (!saved) return;
    RECT bounds = item->rcItem, photo = bounds;
    BOOL hot = hovered || (item->itemState & ODS_SELECTED);
    BOOL focused = theme.show_focus && (item->itemState & ODS_FOCUS);
    SetBkMode(dc, TRANSPARENT);
    SetDCBrushColor(dc, hot ? theme.colors->selection : theme.colors->canvas);
    FillRect(dc, &bounds, GetStockObject(DC_BRUSH));
    photo.bottom -= MulDiv(38, theme.dpi, 96);
    if (poster) discover_paint_thumbnail(dc, &photo, poster);
    else {
        SetDCBrushColor(dc, theme.colors->panel);
        FillRect(dc, &photo, GetStockObject(DC_BRUSH));
        SelectObject(dc, theme.fonts[FONT_BODY]);
        SetTextColor(dc, theme.colors->muted);
        DrawTextW(dc, L"No preview available", -1, &photo, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    RECT name = bounds;
    name.top = photo.bottom;
    name.left += MulDiv(5, theme.dpi, 96);
    name.right -= MulDiv(5, theme.dpi, 96);
    if (active) {
        SelectObject(dc, theme.fonts[FONT_SMALL]);
        SetTextColor(dc, hot ? theme.colors->selected_text : theme.colors->accent);
        DrawTextW(dc, playing ? L"\x2713 In use" : L"Assigned", -1, &name,
                  DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        name.right -= MulDiv(64, theme.dpi, 96);
    }
    SelectObject(dc, theme.fonts[FONT_BODY]);
    SetTextColor(dc, hot ? theme.colors->selected_text : theme.colors->text);
    DrawTextW(dc, title, -1, &name, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
    if (active || hot || focused) {
        SetDCBrushColor(dc, focused ? theme.colors->text : theme.colors->accent);
        for (int i = 0; i < MulDiv(focused ? 3 : 2, theme.dpi, 96); i++) {
            FrameRect(dc, &bounds, GetStockObject(DC_BRUSH));
            InflateRect(&bounds, -1, -1);
        }
        if (focused) DrawFocusRect(dc, &bounds);
    }
    RestoreDC(dc, saved);
}
