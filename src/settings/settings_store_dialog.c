#define WIN32_LEAN_AND_MEAN
#include "settings_store_dialog.h"
#include <dwmapi.h>
#include <wchar.h>
#include "settings_appearance.h"
#include "settings_resources.h"

typedef struct {
    const WCHAR *title, *detail;
    HFONT fonts[FONT_COUNT];
    SettingsPalette palette;
    BOOL contrast;
    ULONGLONG deadline;
    UINT remaining;
} UpdateDialog;

static void update_dialog_theme(HWND dialog, UpdateDialog *view) {
    HIGHCONTRASTW contrast = { .cbSize = sizeof contrast };
    view->contrast = SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof contrast, &contrast, 0)
        && (contrast.dwFlags & HCF_HIGHCONTRASTON);
    BOOL dark = !view->contrast && settings_dark_mode();
    view->palette = settings_palette(dark, view->contrast);
    DwmSetWindowAttribute(dialog, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof dark);
    RedrawWindow(dialog, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

static void update_dialog_fonts(HWND dialog, UpdateDialog *view) {
    HFONT fonts[FONT_COUNT];
    if (!settings_create_fonts(GetDpiForWindow(dialog), fonts)) return;
    SendDlgItemMessageW(dialog, IDC_STORE_UPDATE_TITLE, WM_SETFONT, (WPARAM)fonts[FONT_HEADING], TRUE);
    SendDlgItemMessageW(dialog, IDC_STORE_UPDATE_STATUS, WM_SETFONT, (WPARAM)fonts[FONT_BODY], TRUE);
    for (int i = 0; i < FONT_COUNT; i++) {
        if (view->fonts[i]) DeleteObject(view->fonts[i]);
        view->fonts[i] = fonts[i];
    }
}

static void update_countdown(HWND dialog, UpdateDialog *view, UINT remaining) {
    view->remaining = remaining;
    UINT seconds = (remaining + 999) / 1000;
    WCHAR text[128];
    swprintf(text, ARRAYSIZE(text),
        L"Microsoft Store will start the update in %u second%ls. Settings will reopen after AsciiWall restarts.",
        seconds, seconds == 1 ? L"" : L"s");
    SetDlgItemTextW(dialog, IDC_STORE_UPDATE_STATUS, text);
    InvalidateRect(GetDlgItem(dialog, IDC_STORE_UPDATE_TIME), NULL, FALSE);
}

static INT_PTR CALLBACK store_dialog_proc(HWND dialog, UINT message, WPARAM w, LPARAM l) {
    UpdateDialog *view = (UpdateDialog *)GetWindowLongPtrW(dialog, DWLP_USER);
    if (message == WM_INITDIALOG) {
        view = (UpdateDialog *)l;
        SetWindowLongPtrW(dialog, DWLP_USER, l);
        SetDlgItemTextW(dialog, IDC_STORE_UPDATE_TITLE, view->title);
        if (view->detail) {
            DestroyWindow(GetDlgItem(dialog, IDC_STORE_UPDATE_TIME));
            SetDlgItemTextW(dialog, IDC_STORE_UPDATE_STATUS, view->detail);
        } else {
            DestroyWindow(GetDlgItem(dialog, IDOK));
            SetWindowLongPtrW(dialog, GWL_STYLE, GetWindowLongPtrW(dialog, GWL_STYLE) & ~WS_SYSMENU);
            update_countdown(dialog, view, STORE_UPDATE_NOTICE_MS);
        }
        update_dialog_theme(dialog, view);
        update_dialog_fonts(dialog, view);
        return TRUE;
    }
    if (!view) return FALSE;
    SettingsPalette *p = &view->palette;
    switch (message) {
    case WM_THEMECHANGED:
    case WM_SETTINGCHANGE:
    case WM_SYSCOLORCHANGE:
        update_dialog_theme(dialog, view);
        break;
    case WM_DPICHANGED:
        // Let the dialog manager scale the controls before restoring the Settings fonts.
        PostMessageW(dialog, WM_APP, 0, 0);
        break;
    case WM_APP:
        update_dialog_fonts(dialog, view);
        return TRUE;
    case WM_CTLCOLORDLG:
    case WM_CTLCOLORSTATIC:
        SetTextColor((HDC)w, GetDlgCtrlID((HWND)l) == IDC_STORE_UPDATE_TITLE ? p->text : p->muted);
        SetBkColor((HDC)w, p->rail);
        SetDCBrushColor((HDC)w, p->rail);
        return (INT_PTR)GetStockObject(DC_BRUSH);
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT *item = (DRAWITEMSTRUCT *)l;
        if (w == IDC_STORE_UPDATE_TIME) {
            RECT bar = item->rcItem;
            SetDCBrushColor(item->hDC, p->line);
            FillRect(item->hDC, &bar, GetStockObject(DC_BRUSH));
            bar.right = MulDiv(bar.right, view->remaining, STORE_UPDATE_NOTICE_MS);
            SetDCBrushColor(item->hDC, p->accent);
            FillRect(item->hDC, &bar, GetStockObject(DC_BRUSH));
            return TRUE;
        }
        if (w == IDOK) {
            SettingsAppearance theme = { view->fonts, GetDpiForWindow(dialog), view->contrast, p, TRUE };
            return settings_draw_button(theme, item,
                (SettingsButton){ .kind = SETTINGS_SAVE_BUTTON, .label = L"OK", .active = TRUE });
        }
        break;
    }
    case WM_COMMAND:
        if (LOWORD(w) != IDOK && LOWORD(w) != IDCANCEL) break;
        if (view->detail) EndDialog(dialog, LOWORD(w));
        return TRUE;
    case WM_CLOSE:
        if (view->detail) EndDialog(dialog, IDCANCEL);
        return TRUE;
    case WM_TIMER: {
        if (w != STORE_UPDATE_TIMER || !view->deadline) break;
        ULONGLONG now = GetTickCount64();
        if (now < view->deadline) {
            UINT remaining = (UINT)(view->deadline - now);
            update_countdown(dialog, view, remaining);
            if (remaining < 1000) SetTimer(dialog, STORE_UPDATE_TIMER, remaining, NULL);
            return TRUE;
        }
        KillTimer(dialog, STORE_UPDATE_TIMER);
        view->deadline = 0;
        ShowWindow(GetDlgItem(dialog, IDC_STORE_UPDATE_TIME), SW_HIDE);
        SetDlgItemTextW(dialog, IDC_STORE_UPDATE_TITLE, L"Update in progress");
        SetDlgItemTextW(dialog, IDC_STORE_UPDATE_STATUS,
            L"Microsoft Store is preparing the update. Settings will reopen after AsciiWall restarts.");
        HWND owner = GetWindow(dialog, GW_OWNER);
        StoreUpdateState result = store_update_install(owner);
        if (result != STORE_UPDATE_CHECKING)
            PostMessageW(owner, STORE_UPDATE_RESULT, result == STORE_UPDATE_INSTALLED ? result : STORE_UPDATE_DEFERRED, 0);
        return TRUE;
    }
    case WM_NCDESTROY:
        for (int i = 0; i < FONT_COUNT; i++)
            if (view->fonts[i]) DeleteObject(view->fonts[i]);
        SetWindowLongPtrW(dialog, DWLP_USER, 0);
        break;
    }
    return FALSE;
}

BOOL settings_store_notice(HINSTANCE instance, HWND window, HWND *active_notice) {
    static UpdateDialog notice_view;
    notice_view = (UpdateDialog){ .title = L"Update available" };
    HWND notice = CreateDialogParamW(instance, MAKEINTRESOURCEW(IDD_STORE_UPDATE), window,
                                     store_dialog_proc, (LPARAM)&notice_view);
    if (!notice) return FALSE;
    notice_view.deadline = GetTickCount64() + STORE_UPDATE_NOTICE_MS;
    if (!SetTimer(notice, STORE_UPDATE_TIMER, 1000, NULL)) {
        DestroyWindow(notice);
        return FALSE;
    }
    *active_notice = notice;
    EnableWindow(window, FALSE);
    ShowWindow(notice, SW_SHOW);
    return TRUE;
}

void settings_store_feedback(HINSTANCE instance, HWND window, StoreUpdateState result) {
    UpdateDialog view = {0};
    switch (result) {
    case STORE_UPDATE_DEFERRED:
        view.title = L"Update postponed";
        view.detail = L"Microsoft Store couldn't install the update automatically. Try again later in the Store.";
        break;
    case STORE_UPDATE_DRAFT_PENDING:
        view.title = L"Update available";
        view.detail = L"Save or discard your Settings changes, then check for updates again.";
        break;
    case STORE_UPDATE_CURRENT:
        view.title = L"AsciiWall is up to date";
        view.detail = L"Microsoft Store has no newer version available for this device.";
        break;
    case STORE_UPDATE_FAILED:
        view.title = L"Couldn't check for updates";
        view.detail = L"Check your connection and try again later.";
        break;
    default:
        return;
    }
    DialogBoxParamW(instance, MAKEINTRESOURCEW(IDD_STORE_UPDATE), GetLastActivePopup(window),
                    store_dialog_proc, (LPARAM)&view);
}
