#define WIN32_LEAN_AND_MEAN
#include "settings_appearance.h"

#define SIDEBAR_WIDTH 166
#define FOOTER_TOP 415

static int px(UINT dpi, int value) { return MulDiv(value, dpi, 96); }

static void fill_color(HDC dc, const RECT *bounds, COLORREF color) {
    SetDCBrushColor(dc, color);
    FillRect(dc, bounds, GetStockObject(DC_BRUSH));
}

COLORREF settings_foreground(BOOL high_contrast) {
    return high_contrast ? GetSysColor(COLOR_WINDOWTEXT) : RGB(27, 41, 57);
}

static void draw_label(HDC dc, HFONT font, RECT bounds, const WCHAR *label,
                       COLORREF color, UINT flags) {
    SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    DrawTextW(dc, label, -1, &bounds, flags | DT_NOPREFIX);
}

BOOL settings_create_fonts(UINT dpi, HFONT fonts[FONT_COUNT]) {
    static const int heights[] = { 14, 17, 23, 14 };
    for (int i = 0; i < FONT_COUNT; i++) {
        int weight = i == FONT_BODY || i == FONT_LINK ? FW_NORMAL : FW_SEMIBOLD;
        fonts[i] = CreateFontW(-px(dpi, heights[i]), 0, 0, 0, weight,
            FALSE, i == FONT_LINK, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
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
    if (button.kind == SETTINGS_NAVIGATION) {
        BOOL active = !disabled && (button.active || pressed);
        COLORREF bg = active ? RGB(46, 63, 83) : RGB(24, 36, 52);
        COLORREF fg = active ? RGB(255, 248, 238) : RGB(226, 234, 246);
        if (disabled) fg = RGB(137, 152, 174);
        if (theme.high_contrast) {
            bg = GetSysColor(active ? COLOR_HIGHLIGHT : COLOR_WINDOW);
            fg = GetSysColor(active ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT);
            if (disabled) fg = GetSysColor(COLOR_GRAYTEXT);
        }
        fill_color(dc, &bounds, bg);
        if (active) {
            RECT marker = { bounds.left, bounds.top + px(theme.dpi, 8), bounds.left + px(theme.dpi, 3), bounds.bottom - px(theme.dpi, 8) };
            fill_color(dc, &marker, theme.high_contrast ? fg : RGB(246, 174, 101));
        }
        RECT label = bounds;
        label.left += px(theme.dpi, 15);
        draw_label(dc, theme.fonts[FONT_BODY], label, button.label, fg,
                   DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    } else if (button.kind == SETTINGS_PRESET_CARD) {
        int choice = button.preset;
        BOOL active = button.active || pressed;
        COLORREF frame = RGB(218, 227, 238), panel = RGB(255, 255, 255);
        COLORREF name = settings_foreground(theme.high_contrast), detail = RGB(72, 91, 111);
        if (active) { frame = RGB(188, 103, 40); panel = RGB(255, 247, 236); }
        if (theme.high_contrast) {
            frame = GetSysColor(COLOR_WINDOWTEXT);
            panel = GetSysColor(active ? COLOR_HIGHLIGHT : COLOR_WINDOW);
            name = detail = GetSysColor(active ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT);
        }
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
        draw_label(dc, theme.fonts[FONT_BODY], description, button.description, detail,
                   DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
    } else if (button.kind == SETTINGS_VERSION_LINK) {
        COLORREF bg = theme.high_contrast ? GetSysColor(COLOR_WINDOW) : RGB(20, 30, 44);
        COLORREF fg = theme.high_contrast ? settings_foreground(theme.high_contrast) : RGB(205, 216, 228);
        fill_color(dc, &bounds, bg);
        int padding = px(theme.dpi, 4);
        RECT label = bounds;
        InflateRect(&label, -2 * padding, 0);
        draw_label(dc, theme.fonts[FONT_LINK], label, button.label, fg,
                   DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        if (item->itemState & ODS_FOCUS) {
            RECT measured = {0};
            DrawTextW(dc, button.label, -1, &measured, DT_CALCRECT | DT_SINGLELINE | DT_NOPREFIX);
            int top = label.top + (label.bottom - label.top - measured.bottom) / 2;
            focus = (RECT){ label.left - padding, top - padding,
                min(label.left + measured.right, label.right) + padding, top + measured.bottom + padding };
        }
    } else if (button.kind == SETTINGS_SAVE_BUTTON) {
        COLORREF bg = disabled ? RGB(227, 232, 239) : pressed ? RGB(112, 52, 24) : RGB(143, 64, 26);
        COLORREF fg = disabled ? RGB(76, 91, 109) : RGB(255, 255, 255);
        if (theme.high_contrast) {
            bg = GetSysColor(disabled ? COLOR_BTNFACE : COLOR_HIGHLIGHT);
            fg = GetSysColor(disabled ? COLOR_GRAYTEXT : COLOR_HIGHLIGHTTEXT);
        }
        fill_color(dc, &bounds, bg);
        draw_label(dc, theme.fonts[FONT_BODY], bounds, L"Save", fg, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    } else {
        RestoreDC(dc, saved);
        return FALSE;
    }
    if (item->itemState & ODS_FOCUS) DrawFocusRect(dc, &focus);
    RestoreDC(dc, saved);
    return TRUE;
}

void settings_draw_chrome(SettingsAppearance theme, HDC dc, RECT client, HICON icon, const WCHAR *version) {
    RECT sidebar = { 0, px(theme.dpi, 62), px(theme.dpi, SIDEBAR_WIDTH), client.bottom };
    RECT header = { 0, 0, client.right, px(theme.dpi, 62) };
    RECT footer = { px(theme.dpi, SIDEBAR_WIDTH), px(theme.dpi, FOOTER_TOP), client.right, px(theme.dpi, FOOTER_TOP + 1) };
    fill_color(dc, &sidebar, theme.high_contrast ? GetSysColor(COLOR_WINDOW) : RGB(24, 36, 52));
    fill_color(dc, &header, theme.high_contrast ? GetSysColor(COLOR_WINDOW) : RGB(20, 30, 44));
    fill_color(dc, &footer, theme.high_contrast ? GetSysColor(COLOR_WINDOWTEXT) : RGB(220, 228, 238));
    if (icon)
        DrawIconEx(dc, px(theme.dpi, 23), px(theme.dpi, 15), icon, px(theme.dpi, 31), px(theme.dpi, 31), 0, NULL, DI_NORMAL);
    int saved = SaveDC(dc);
    RECT title = { px(theme.dpi, 65), px(theme.dpi, 14), px(theme.dpi, 166), px(theme.dpi, 48) };
    draw_label(dc, theme.fonts[FONT_HEADING], title, L"AsciiWall",
               theme.high_contrast ? settings_foreground(theme.high_contrast) : RGB(250, 244, 235), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    if (version) {
        RECT subtitle = { px(theme.dpi, 167), px(theme.dpi, 15), px(theme.dpi, 270), px(theme.dpi, 49) };
        COLORREF color = theme.high_contrast ? settings_foreground(TRUE) : RGB(205, 216, 228);
        draw_label(dc, theme.fonts[FONT_BODY], subtitle, version, color, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    }
    RestoreDC(dc, saved);
}
