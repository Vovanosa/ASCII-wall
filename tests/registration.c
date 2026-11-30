#define WIN32_LEAN_AND_MEAN
#ifndef UNICODE
#define UNICODE
#endif
#define _UNICODE
#define WINVER 0x0A00
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <stdio.h>

static LRESULT WINAPI no_broadcast(HWND hwnd, UINT message, WPARAM wp, LPARAM lp,
    UINT flags, UINT timeout, PDWORD_PTR result) {
    if (result) *result = 0;
    return TRUE;
}

#define SendMessageTimeoutW no_broadcast
#define wWinMain app_main
#include "../src/main.c"
#undef wWinMain

static const WCHAR old_saver[] = L"%SystemRoot%\\System32\\old.scr";
static const WCHAR new_saver[] = L"C:\\NewSaver.scr";

static BOOL has_value(HKEY key, const WCHAR *expected, DWORD type) {
    RegistryValue value = { 0 };
    BOOL valid = registry_read_value(key, L"SCRNSAVE.EXE", &value);
    if (valid && expected)
        valid = value.present && value.type == type &&
            value.size == (wcslen(expected) + 1) * sizeof(WCHAR) &&
            !memcmp(value.data, expected, value.size);
    else if (valid)
        valid = !value.present;
    registry_value_free(&value);
    return valid;
}

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "Registry check failed at line %d\n", __LINE__); \
        goto done; \
    } \
} while (0)

int wmain(void) {
    int status = 1;
    HKEY root = NULL, desktop = NULL;
    BOOL overridden = FALSE, created = FALSE, enabled = FALSE;
    WCHAR sandbox[96], target[MAX_PATH];
    DWORD disposition = 0;
    swprintf(sandbox, ARRAYSIZE(sandbox), L"Software\\AsciiWall-RegistryFixture-%lu-%llu",
             GetCurrentProcessId(), (unsigned long long)GetTickCount64());
    CHECK(RegCreateKeyExW(HKEY_CURRENT_USER, sandbox, 0, NULL, REG_OPTION_NON_VOLATILE,
                         KEY_ALL_ACCESS, NULL, &root, &disposition) == ERROR_SUCCESS);
    CHECK(disposition == REG_CREATED_NEW_KEY);
    created = TRUE;
    CHECK(RegOverridePredefKey(HKEY_CURRENT_USER, root) == ERROR_SUCCESS);
    overridden = TRUE;
    CHECK(RegCreateKeyExW(HKEY_CURRENT_USER, DESKTOP_KEY, 0, NULL, REG_OPTION_VOLATILE, KEY_ALL_ACCESS,
                         NULL, &desktop, NULL) == ERROR_SUCCESS);
    CHECK(screensaver_path(target, ARRAYSIZE(target)));

    CHECK(autostart_get(&enabled) && !enabled);
    CHECK(autostart_set(TRUE) && autostart_get(&enabled) && enabled);
    CHECK(autostart_set(FALSE) && autostart_get(&enabled) && !enabled);
    CHECK(autostart_set(FALSE));

    CHECK(screensaver_get(&enabled) && !enabled && has_value(desktop, NULL, 0));
    CHECK(screensaver_set(TRUE) && screensaver_get(&enabled) && enabled);
    CHECK(has_value(desktop, target, REG_SZ) && screensaver_set(FALSE) && has_value(desktop, NULL, 0));
    CHECK(RegSetValueExW(desktop, L"SCRNSAVE.EXE", 0, REG_EXPAND_SZ,
                        (const BYTE *)old_saver, sizeof old_saver) == ERROR_SUCCESS);
    CHECK(screensaver_set(TRUE) && screensaver_set(TRUE) && has_value(desktop, target, REG_SZ));
    CHECK(screensaver_set(FALSE) && has_value(desktop, old_saver, REG_EXPAND_SZ));
    CHECK(screensaver_set(TRUE));
    CHECK(RegSetValueExW(desktop, L"SCRNSAVE.EXE", 0, REG_SZ,
                        (const BYTE *)new_saver, sizeof new_saver) == ERROR_SUCCESS);
    CHECK(screensaver_set(FALSE) && has_value(desktop, new_saver, REG_SZ));
    status = 0;
done:
    if (desktop) RegCloseKey(desktop);
    if (overridden && RegOverridePredefKey(HKEY_CURRENT_USER, NULL) != ERROR_SUCCESS) return 1;
    if (root) RegCloseKey(root);
    if (created && RegDeleteTreeW(HKEY_CURRENT_USER, sandbox) != ERROR_SUCCESS) return 1;
    if (!status) puts("Isolated startup and screensaver registration and restoration passed");
    return status;
}
