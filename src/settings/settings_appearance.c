#define WIN32_LEAN_AND_MEAN
#include "settings_appearance.h"

static int px(UINT dpi, int value) { return MulDiv(value, dpi, 96); }

static void fill_color(HDC dc, const RECT *bounds, COLORREF color) {
    SetDCBrushColor(dc, color);
    FillRect(dc, bounds, GetStockObject(DC_BRUSH));
}

SettingsPalette settings_palette(BOOL dark, BOOL high_contrast) {
    if (high_contrast) {
        COLORREF bg = GetSysColor(COLOR_WINDOW), fg = GetSysColor(COLOR_WINDOWTEXT);
        COLORREF accent = GetSysColor(COLOR_HIGHLIGHT), selected = GetSysColor(COLOR_HIGHLIGHTTEXT);
        return (SettingsPalette){ bg, bg, bg, fg, fg, fg, fg, accent, selected, accent, selected };
    }
    if (dark) return (SettingsPalette){
        RGB(34,35,38), RGB(29,30,33), RGB(48,49,53), RGB(246,246,247), RGB(199,202,210),
        RGB(69,70,76), RGB(143,146,153), RGB(255,178,99), RGB(36,25,14), RGB(68,53,40), RGB(255,245,233)
    };
    return (SettingsPalette){
        RGB(249,249,250), RGB(239,240,242), RGB(255,255,255), RGB(29,32,38), RGB(78,83,94),
        RGB(219,222,228), RGB(123,127,136), RGB(167,60,8), RGB(255,255,255), RGB(250,229,210), RGB(67,36,13)
    };
}

BOOL settings_dark_mode(void) {
    DWORD light = 1, bytes = sizeof light;
    return RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                        L"AppsUseLightTheme", RRF_RT_REG_DWORD, NULL, &light, &bytes) == ERROR_SUCCESS && !light;
}

SettingsLayout settings_layout(int width, int height, int scroll_width, BOOL screen, BOOL single, BOOL store) {
    SettingsLayout l = { .width = width, .height = height };
    l.compact = width < 848 || height < 400;
    l.rail = l.compact ? 0 : 200;
    l.top = l.compact ? 48 : 0;
    l.footer = height - (l.compact ? 52 : 60);
    l.pad = l.compact ? 16 : 24;
    l.tab_line = l.pad + 90;
    l.desktop = l.tab_line + 48;
    l.desktop_rows = 3 + store;
    l.playback = l.desktop + l.desktop_rows * SETTINGS_ROW + 56;
    l.playback_rows = 2 + single;
    l.stacked = width < 480;
    l.content_height = screen ? l.playback + l.playback_rows * SETTINGS_ROW + (l.stacked ? 80 : 0) + 44 : 376;
    int space = width - l.rail;
    if (l.content_height > l.footer - l.top) space -= scroll_width;
    int content = min(960, space - 2 * l.pad);
    l.left = (space - content) / 2;
    l.right = l.left + content;
    return l;
}

static RECT scaled(UINT dpi, int x, int y, int w, int h) {
    return (RECT){ px(dpi,x), px(dpi,y), px(dpi,x+w), px(dpi,y+h) };
}

static void panel(HDC dc, RECT bounds, COLORREF bg, COLORREF edge, int radius) {
    SelectObject(dc, GetStockObject(DC_PEN));
    SelectObject(dc, GetStockObject(DC_BRUSH));
    SetDCPenColor(dc, edge);
    SetDCBrushColor(dc, bg);
    RoundRect(dc, bounds.left, bounds.top, bounds.right, bounds.bottom, radius, radius);
}

static void outline(HDC dc, RECT r, COLORREF color, UINT dpi) {
    SetDCBrushColor(dc, color);
    for (int i = 0; i < px(dpi, 1); i++) {
        FrameRect(dc, &r, GetStockObject(DC_BRUSH));
        InflateRect(&r, -1, -1);
    }
}

static int CALLBACK variable_font(const LOGFONTW *font, const TEXTMETRICW *metric, DWORD kind, LPARAM found) {
    *(BOOL *)found = TRUE;
    return 0;
}

static void draw_label(HDC dc, HFONT font, RECT bounds, const WCHAR *label,
                       COLORREF color, UINT flags) {
    SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    DrawTextW(dc, label, -1, &bounds, flags | DT_NOPREFIX);
}

BOOL settings_create_fonts(UINT dpi, HFONT fonts[FONT_COUNT]) {
    static const int heights[] = { 14, 17, 23, 14, 26, 13 };
    BOOL variable = FALSE;
    HDC dc = GetDC(NULL);
    if (dc) {
        LOGFONTW face = { .lfCharSet = DEFAULT_CHARSET, .lfFaceName = L"Segoe UI Variable" };
        EnumFontFamiliesExW(dc, &face, variable_font, (LPARAM)&variable, 0);
        ReleaseDC(NULL, dc);
    }
    for (int i = 0; i < FONT_COUNT; i++) {
        int weight = i == FONT_BODY || i == FONT_LINK || i == FONT_SMALL ? FW_NORMAL : FW_SEMIBOLD;
        fonts[i] = CreateFontW(-px(dpi, heights[i]), 0, 0, 0, weight,
            FALSE, i == FONT_LINK, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, variable ? L"Segoe UI Variable" : L"Segoe UI");
        if (!fonts[i]) {
            for (int j = 0; j < i; j++) DeleteObject(fonts[j]);
            return FALSE;
        }
    }
    return TRUE;
}

BOOL settings_draw_button(SettingsAppearance theme, const DRAWITEMSTRUCT *item,
                          SettingsButton button) {
    if (item->CtlType != ODT_BUTTON) return FALSE;
    RECT bounds = item->rcItem;
    RECT focus = bounds;
    InflateRect(&focus, -px(theme.dpi, 4), -px(theme.dpi, 4));
    HDC dc = item->hDC;
    int saved = SaveDC(dc);
    BOOL pressed = (item->itemState & ODS_SELECTED) != 0;
    BOOL disabled = (item->itemState & ODS_DISABLED) != 0;
    const SettingsPalette *p = theme.colors;
    if (button.kind == SETTINGS_TAB) {
        fill_color(dc, &bounds, p->canvas);
        draw_label(dc, theme.fonts[FONT_BODY], bounds, button.label, p->text, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        if (button.active) {
            RECT line = bounds;
            line.top = bounds.bottom - px(theme.dpi, 3);
            fill_color(dc, &line, theme.high_contrast ? p->text : p->accent);
        }
    } else if (button.kind == SETTINGS_NAVIGATION) {
        BOOL active = !disabled && (button.active || pressed);
        COLORREF fg = disabled ? (theme.high_contrast ? GetSysColor(COLOR_GRAYTEXT) : p->muted) : active ? p->selected_text : p->text;
        fill_color(dc, &bounds, p->rail);
        if (active) panel(dc, bounds, p->selection, p->selection, px(theme.dpi, 10));
        if (active) {
            RECT marker = { bounds.left, bounds.top + px(theme.dpi, 8), bounds.left + px(theme.dpi, 3), bounds.bottom - px(theme.dpi, 8) };
            fill_color(dc, &marker, theme.high_contrast ? fg : p->accent);
        }
        RECT label = bounds;
        label.left += px(theme.dpi, 15);
        draw_label(dc, theme.fonts[FONT_BODY], label, button.label, fg,
                   DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    } else if (button.kind == SETTINGS_PRESET_CARD) {
        int choice = button.preset;
        BOOL active = button.active || pressed;
        COLORREF frame = active ? p->accent : p->line, panel = active ? p->selection : p->panel;
        COLORREF name = active ? p->selected_text : p->text, detail = active ? name : p->muted;
        fill_color(dc, &bounds, frame);
        RECT inside = bounds;
        InflateRect(&inside, -px(theme.dpi, active ? 2 : 1), -px(theme.dpi, active ? 2 : 1));
        fill_color(dc, &inside, panel);
        if (!theme.high_contrast) {
            static const COLORREF swatches[] = { RGB(61, 43, 54), RGB(30, 49, 77), RGB(41, 64, 84),
                RGB(50, 80, 66), RGB(37, 76, 53), RGB(100, 54, 35) };
            static const COLORREF ink[] = { RGB(255, 185, 108), RGB(191, 215, 251), RGB(231, 242, 255),
                RGB(221, 240, 171), RGB(252, 218, 121), RGB(245, 175, 101) };
            static const WCHAR *glyphs[] = { L".:*", L")", L"* ·", L"* /", L"o", L"~" };
            RECT swatch = { px(theme.dpi, 8), px(theme.dpi, 6), px(theme.dpi, 42), px(theme.dpi, 36) };
            fill_color(dc, &swatch, swatches[choice]);
            draw_label(dc, theme.fonts[FONT_HEADER], swatch, glyphs[choice], ink[choice],
                       DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
        RECT title = { px(theme.dpi, 52), px(theme.dpi, 3), bounds.right - px(theme.dpi, 8), px(theme.dpi, 24) };
        RECT description = { px(theme.dpi, 52), px(theme.dpi, 22), bounds.right - px(theme.dpi, 8), px(theme.dpi, 41) };
        draw_label(dc, theme.fonts[FONT_HEADER], title, button.label, name, DT_LEFT | DT_SINGLELINE);
        InflateRect(&focus, px(theme.dpi, 2), px(theme.dpi, 2));
        draw_label(dc, theme.fonts[FONT_SMALL], description, button.description, detail,
                   DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
    } else if (button.kind == SETTINGS_VERSION_LINK) {
        COLORREF fg = p->muted;
        fill_color(dc, &bounds, p->rail);
        int padding = px(theme.dpi, 4);
        RECT label = bounds;
        InflateRect(&label, -2 * padding, 0);
        draw_label(dc, theme.fonts[FONT_LINK], label, button.label, fg,
                   DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        if (theme.show_focus && (item->itemState & ODS_FOCUS)) {
            RECT measured = {0};
            DrawTextW(dc, button.label, -1, &measured, DT_CALCRECT | DT_SINGLELINE | DT_NOPREFIX);
            int top = label.top + (label.bottom - label.top - measured.bottom) / 2;
            focus = (RECT){ label.left - padding, top - padding,
                min(label.left + measured.right, label.right) + padding, top + measured.bottom + padding };
        }
    } else if (button.kind == SETTINGS_SAVE_BUTTON) {
        COLORREF bg = disabled ? p->line : pressed ? p->text : p->accent;
        COLORREF fg = disabled ? p->muted : pressed ? p->canvas : p->on_accent;
        if (theme.high_contrast && disabled) { bg = p->canvas; fg = GetSysColor(COLOR_GRAYTEXT); }
        fill_color(dc, &bounds, p->rail);
        if (!button.active) {
            bg = pressed ? p->selection : p->rail;
            fg = disabled ? p->muted : p->text;
        }
        panel(dc, bounds, bg, button.active ? bg : p->edge, px(theme.dpi,8));
        draw_label(dc, theme.fonts[FONT_BODY], bounds, button.label, fg, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    } else {
        RestoreDC(dc, saved);
        return FALSE;
    }
    if (theme.show_focus && (item->itemState & ODS_FOCUS)) {
        if (theme.high_contrast) DrawFocusRect(dc, &focus);
        else outline(dc, focus, button.kind == SETTINGS_SAVE_BUTTON && button.active ? p->on_accent : p->text, theme.dpi);
    }
    RestoreDC(dc, saved);
    return TRUE;
}

void settings_draw_chrome(SettingsAppearance theme, HDC dc, const SettingsLayout *l, const WCHAR *version) {
    int saved = SaveDC(dc);
    const SettingsPalette *p = theme.colors;
    UINT dpi = theme.dpi;
    RECT rail = scaled(dpi, 0, 0, l->compact ? l->width : l->rail, l->compact ? l->top : l->height);
    RECT foot = scaled(dpi, l->rail, l->footer, l->width-l->rail, l->height-l->footer);
    fill_color(dc, &rail, p->rail);
    fill_color(dc, &foot, p->rail);
    if (l->compact) rail.top = rail.bottom - 1;
    else rail.left = rail.right - 1;
    foot.bottom = foot.top + 1;
    fill_color(dc, &rail, p->line);
    fill_color(dc, &foot, p->line);
    if (version) {
        RECT label = l->compact ? scaled(dpi, 100, 8, 84, 32) : scaled(dpi, 24, l->height-46, 148, 32);
        draw_label(dc, theme.fonts[FONT_SMALL], label, version, p->muted, DT_VCENTER | DT_SINGLELINE);
    }
    RestoreDC(dc, saved);
}

void settings_draw_screen(SettingsAppearance theme, HDC dc, const SettingsLayout *l) {
    int saved = SaveDC(dc);
    const SettingsPalette *p = theme.colors;
    int width = l->right - l->left;
    RECT rule = scaled(theme.dpi, l->left, l->tab_line, width, 1);
    fill_color(dc, &rule, p->line);
    for (int group = 0; group < 2; group++) {
        int y = group ? l->playback : l->desktop;
        int rows = group ? l->playback_rows : l->desktop_rows;
        int step = SETTINGS_ROW + (group && l->stacked ? 32 : 0);
        int height = group && l->stacked ? 2 * step + (rows-2) * SETTINGS_ROW : rows * step;
        RECT card = scaled(theme.dpi, l->left, y, width, height);
        panel(dc, card, p->panel, p->line, px(theme.dpi, 12));
        for (int row = 1; row < rows; row++) {
            RECT line = scaled(theme.dpi, l->left + 16, y + row * step, width - 32, 1);
            fill_color(dc, &line, p->line);
        }
    }
    RestoreDC(dc, saved);
}

void settings_draw_combo(SettingsAppearance theme, HWND combo, HDC dc) {
    int saved = SaveDC(dc);
    const SettingsPalette *p = theme.colors;
    RECT r;
    GetClientRect(combo, &r);
    BOOL focused = theme.show_focus && GetFocus() == combo;
    COLORREF fg = IsWindowEnabled(combo) ? p->text : p->muted;
    fill_color(dc, &r, p->panel);
    outline(dc, r, focused ? p->accent : p->edge, theme.dpi);
    WCHAR text[256];
    GetWindowTextW(combo, text, ARRAYSIZE(text));
    int x = r.right - px(theme.dpi, 14), y = r.bottom / 2;
    int d = px(theme.dpi, 4);
    SelectObject(dc, GetStockObject(DC_PEN));
    SetDCPenColor(dc, fg);
    for (int i = 0; i < px(theme.dpi, 1); i++) {
        MoveToEx(dc, x-d, y-d/2+i, NULL);
        LineTo(dc, x, y+d/2+i);
        LineTo(dc, x+d+1, y-d/2+i-1);
    }
    r.left += px(theme.dpi, 8);
    r.right -= px(theme.dpi, 28);
    draw_label(dc, theme.fonts[FONT_BODY], r, text, fg, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
    RestoreDC(dc, saved);
}

// Leave control ownership, input, accessibility and notifications with comctl32.
BOOL settings_draw_control(SettingsAppearance theme, const NMCUSTOMDRAW *draw, COLORREF background, BOOL link) {
    if (theme.high_contrast || draw->dwDrawStage != CDDS_PREPAINT) return FALSE;
    HWND h = draw->hdr.hwndFrom;
    WCHAR klass[40], text[256];
    GetClassNameW(h, klass, ARRAYSIZE(klass));
    BOOL slider = !wcscmp(klass, TRACKBAR_CLASSW);
    int kind = GetWindowLongW(h, GWL_STYLE) & BS_TYPEMASK;
    // Dialog navigation can promote an ordinary push button to the default.
    if (!slider && (wcscmp(klass, L"Button") ||
        (kind != BS_AUTOCHECKBOX && kind != BS_PUSHBUTTON && kind != BS_DEFPUSHBUTTON))) return FALSE;
    const SettingsPalette *p = theme.colors;
    HDC dc = draw->hdc;
    int saved = SaveDC(dc);
    UINT dpi = theme.dpi;
    RECT r;
    GetClientRect(h, &r);
    BOOL enabled = IsWindowEnabled(h), down = draw->uItemState & CDIS_SELECTED;
    BOOL hot = (draw->uItemState & CDIS_HOT) && enabled;
    COLORREF fg = enabled ? p->text : p->muted;
    fill_color(dc, &r, background);
    int y = (r.top + r.bottom) / 2;
    if (slider) {
        RECT thumb, channel;
        SendMessageW(h, TBM_GETTHUMBRECT, 0, (LPARAM)&thumb);
        SendMessageW(h, TBM_GETCHANNELRECT, 0, (LPARAM)&channel);
        int x = (thumb.left + thumb.right) / 2;
        int d = px(dpi, 7);
        RECT line = { channel.left, y-px(dpi,2), channel.right, y+px(dpi,2) };
        fill_color(dc, &line, p->edge);
        line.right = x;
        COLORREF color = enabled ? p->accent : p->edge;
        fill_color(dc, &line, color);
        SelectObject(dc, GetStockObject(DC_BRUSH));
        SelectObject(dc, GetStockObject(NULL_PEN));
        SetDCBrushColor(dc, color);
        Ellipse(dc, x-d, y-d, x+d+1, y+d+1);
    } else {
        GetWindowTextW(h, text, ARRAYSIZE(text));
        RECT label = r;
        if (kind == BS_AUTOCHECKBOX) {
            BOOL checked = SendMessageW(h, BM_GETCHECK, 0, 0) == BST_CHECKED;
            int d = px(dpi, 8), x = r.left + px(dpi, 4);
            RECT box = { x, y-d, x+2*d, y+d };
            COLORREF accent = enabled ? p->accent : p->edge;
            panel(dc, box, checked ? accent : p->panel, checked || hot ? accent : p->edge, px(dpi,4));
            if (checked) {
                HPEN pen = CreatePen(PS_SOLID, px(dpi,2), p->on_accent);
                HGDIOBJ old = SelectObject(dc, pen);
                MoveToEx(dc, x+px(dpi,3), y, NULL);
                LineTo(dc, x+px(dpi,7), y+px(dpi,4));
                LineTo(dc, x+px(dpi,13), y-px(dpi,4));
                SelectObject(dc, old);
                DeleteObject(pen);
            }
            label.left = box.right + px(dpi, 10);
        } else if (link) {
            if (enabled) fg = p->accent;
            if (hot || down) fill_color(dc, &r, p->selection);
        } else {
            panel(dc, r, down ? p->selection : p->panel, hot ? p->accent : p->edge, px(dpi, 8));
        }
        draw_label(dc, theme.fonts[FONT_BODY], label, text, fg, DT_SINGLELINE | DT_VCENTER |
                   (kind == BS_AUTOCHECKBOX ? DT_LEFT : DT_CENTER) | DT_END_ELLIPSIS);
    }
    if (theme.show_focus && GetFocus() == h) {
        InflateRect(&r, -px(dpi, 2), -px(dpi, 2));
        outline(dc, r, p->accent, dpi);
    }
    RestoreDC(dc, saved);
    return TRUE;
}
