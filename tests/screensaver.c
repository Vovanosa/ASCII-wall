#ifndef UNICODE
#define UNICODE
#endif
#include <windows.h>
#include <shlobj.h>
#include <stdio.h>
#include <wchar.h>

typedef struct {
    DWORD process_id;
    const WCHAR *class_name;
    HWND window;
} SaverWindow;

static BOOL CALLBACK find_window(HWND window, LPARAM context) {
    SaverWindow *target = (SaverWindow *)context;
    DWORD owner = 0;
    WCHAR class_name[32];
    GetWindowThreadProcessId(window, &owner);
    if (owner == target->process_id && GetClassNameW(window, class_name, ARRAYSIZE(class_name))
        && !wcscmp(class_name, target->class_name)) {
        target->window = window;
        return FALSE;
    }
    return TRUE;
}

static void dispatch_messages(void) {
    MSG message;
    while (PeekMessageW(&message, NULL, 0, 0, PM_REMOVE)) DispatchMessageW(&message);
}

static DWORD wait_for_exit(HANDLE process, DWORD timeout) {
    ULONGLONG deadline = GetTickCount64() + timeout;
    do {
        dispatch_messages();
        DWORD result = WaitForSingleObject(process, 25);
        if (result != WAIT_TIMEOUT) return result;
    } while (GetTickCount64() < deadline);
    return WAIT_TIMEOUT;
}

static void close_process(PROCESS_INFORMATION *process) {
    if (!process->hProcess) return;
    if (WaitForSingleObject(process->hProcess, 0) == WAIT_TIMEOUT) {
        TerminateProcess(process->hProcess, 1);
        WaitForSingleObject(process->hProcess, 1000);
    }
    CloseHandle(process->hProcess);
    CloseHandle(process->hThread);
}

static BOOL check_preview(const WCHAR *saver, WCHAR *desktop_name, WCHAR separator) {
    HWND parent = CreateWindowExW(WS_EX_TOOLWINDOW, L"STATIC", L"Preview host", WS_POPUP | WS_VISIBLE,
        0, 0, 180, 132, NULL, NULL, GetModuleHandleW(NULL), NULL);
    WCHAR command[MAX_PATH + 40];
    swprintf(command, ARRAYSIZE(command), L"\"%ls\" /p%lc%llu", saver, separator,
             (unsigned long long)(UINT_PTR)parent);
    STARTUPINFOW startup = { .cb = sizeof startup, .lpDesktop = desktop_name };
    PROCESS_INFORMATION process = {0};
    BOOL ok = FALSE;
    if (!parent || !CreateProcessW(saver, command, NULL, NULL, FALSE, 0, NULL, NULL, &startup, &process))
        goto done;

    SaverWindow target = {.process_id = process.dwProcessId, .class_name = L"AsciiWall.View"};
    ULONGLONG deadline = GetTickCount64() + 5000;
    RECT rect = {0};
    do {
        dispatch_messages();
        EnumChildWindows(parent, find_window, (LPARAM)&target);
        if (target.window && IsWindowVisible(target.window) && GetClientRect(target.window, &rect)) break;
    } while (WaitForSingleObject(process.hProcess, 25) == WAIT_TIMEOUT && GetTickCount64() < deadline);
    if (rect.right != 180 || rect.bottom != 132) {
        fputs("The packaged screensaver did not open inside the preview host.\n", stderr);
        goto done;
    }
    if (!SetWindowPos(parent, NULL, 0, 0, 256, 144, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE) ||
        !PostMessageW(target.window, WM_KEYDOWN, VK_ESCAPE, 1)) goto done;
    deadline = GetTickCount64() + 5000;
    do {
        dispatch_messages();
        if (GetClientRect(target.window, &rect) && rect.right == 256 && rect.bottom == 144) break;
    } while (WaitForSingleObject(process.hProcess, 25) == WAIT_TIMEOUT && GetTickCount64() < deadline);
    if (rect.right != 256 || rect.bottom != 144 || wait_for_exit(process.hProcess, 200) != WAIT_TIMEOUT) {
        fputs("The preview did not resize or dismissed on input.\n", stderr);
        goto done;
    }
    DestroyWindow(parent);
    parent = NULL;
    DWORD exit_code;
    ok = wait_for_exit(process.hProcess, 5000) == WAIT_OBJECT_0 &&
        GetExitCodeProcess(process.hProcess, &exit_code) && exit_code == 0;
    if (!ok) fputs("The screensaver did not exit cleanly when its preview host closed.\n", stderr);

done:
    if (parent) DestroyWindow(parent);
    close_process(&process);
    return ok;
}

static BOOL check_invalid_preview(const WCHAR *saver, WCHAR *desktop_name) {
    WCHAR command[MAX_PATH + 16];
    swprintf(command, ARRAYSIZE(command), L"\"%ls\" /p:0", saver);
    STARTUPINFOW startup = { .cb = sizeof startup, .lpDesktop = desktop_name };
    PROCESS_INFORMATION process = {0};
    if (!CreateProcessW(saver, command, NULL, NULL, FALSE, 0, NULL, NULL, &startup, &process))
        return FALSE;
    DWORD exit_code;
    BOOL ok = wait_for_exit(process.hProcess, 5000) == WAIT_OBJECT_0 &&
        GetExitCodeProcess(process.hProcess, &exit_code) && exit_code != 0;
    close_process(&process);
    if (!ok) fputs("Invalid screensaver preview did not report an error.\n", stderr);
    return ok;
}

static BOOL check_configuration(const WCHAR *saver, WCHAR *desktop_name, HDESK desktop,
                                const WCHAR *arguments) {
    WCHAR command[MAX_PATH + 30];
    swprintf(command, ARRAYSIZE(command), L"\"%ls\" %ls", saver, arguments);
    STARTUPINFOW startup = { .cb = sizeof startup, .lpDesktop = desktop_name };
    PROCESS_INFORMATION process = {0};
    if (!CreateProcessW(saver, command, NULL, NULL, FALSE, 0, NULL, NULL, &startup, &process))
        return FALSE;
    SaverWindow settings = {.process_id = process.dwProcessId, .class_name = L"AsciiWall.Settings"};
    ULONGLONG deadline = GetTickCount64() + 5000;
    while (WaitForSingleObject(process.hProcess, 25) == WAIT_TIMEOUT && GetTickCount64() < deadline) {
        EnumDesktopWindows(desktop, find_window, (LPARAM)&settings);
        if (settings.window && IsWindowVisible(settings.window)) break;
    }
    SaverWindow controller = {.process_id = process.dwProcessId, .class_name = L"AsciiWall.Ctl"};
    EnumDesktopWindows(desktop, find_window, (LPARAM)&controller);
    DWORD exit_code;
    BOOL ok = settings.window && IsWindowVisible(settings.window) && !controller.window &&
        PostMessageW(settings.window, WM_CLOSE, 0, 0) &&
        wait_for_exit(process.hProcess, 5000) == WAIT_OBJECT_0 &&
        GetExitCodeProcess(process.hProcess, &exit_code) && exit_code == 0;
    close_process(&process);
    if (!ok) fputs("Screensaver configuration did not open and close without starting wallpaper.\n", stderr);
    return ok;
}

int wmain(int argc, WCHAR *argv[]) {
    if (argc != 2) {
        fputs("Usage: screensaver-check.exe <path-to-extracted-asciiwall.scr>\n", stderr);
        return 2;
    }
    WCHAR config[MAX_PATH], ini[MAX_PATH], scene[MAX_PATH], saver[MAX_PATH];
    if (FAILED(SHGetFolderPathW(NULL, CSIDL_APPDATA, NULL, SHGFP_TYPE_CURRENT, config)) ||
        swprintf(ini, ARRAYSIZE(ini), L"%ls\\AsciiWall\\settings.ini", config) < 0 ||
        GetFileAttributesW(ini) == INVALID_FILE_ATTRIBUTES) {
        fputs("An existing AsciiWall settings file is required for this read-only test.\n", stderr);
        return 2;
    }
    GetPrivateProfileStringW(L"engine", L"scene", L"scenes\\campfire.lua", scene, ARRAYSIZE(scene), ini);
    if (_wcsicmp(scene, L"scenes\\campfire.lua")) {
        fputs("The screensaver test requires the bundled scene.\n", stderr);
        return 2;
    }
    DWORD length = GetFullPathNameW(argv[1], ARRAYSIZE(saver), saver, NULL);
    DWORD attributes = length && length < ARRAYSIZE(saver) ? GetFileAttributesW(saver) : INVALID_FILE_ATTRIBUTES;
    if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY)) {
        fputs("Could not locate the extracted screensaver.\n", stderr);
        return 2;
    }
    const WCHAR *name = wcsrchr(saver, L'\\');
    if (!name || _wcsicmp(name + 1, L"asciiwall.scr")) {
        fputs("Select the asciiwall.scr file from the portable ZIP.\n", stderr);
        return 2;
    }
    int status = 1;
    HDESK original = GetThreadDesktop(GetCurrentThreadId());
    WCHAR desktop_name[64], command[MAX_PATH + 8];
    swprintf(desktop_name, ARRAYSIZE(desktop_name), L"AsciiWall-SaverTest-%lu-%llu",
             GetCurrentProcessId(), (unsigned long long)GetTickCount64());
    swprintf(command, ARRAYSIZE(command), L"\"%ls\" /s", saver);
    HDESK desktop = CreateDesktopW(desktop_name, NULL, NULL, 0,
        DESKTOP_CREATEWINDOW | DESKTOP_ENUMERATE | DESKTOP_READOBJECTS | DESKTOP_WRITEOBJECTS, NULL);
    if (!desktop) {
        fprintf(stderr, "Could not create an isolated test desktop (%lu).\n", GetLastError());
        return 1;
    }

    STARTUPINFOW startup = { .cb = sizeof startup, .lpDesktop = desktop_name };
    PROCESS_INFORMATION process = {0};
    if (!CreateProcessW(saver, command, NULL, NULL, FALSE, 0, NULL, NULL, &startup, &process)) {
        fprintf(stderr, "Could not start the extracted screensaver (%lu).\n", GetLastError());
        goto done;
    }
    SaverWindow target = {.process_id = process.dwProcessId, .class_name = L"AsciiWall.View"};
    ULONGLONG deadline = GetTickCount64() + 5000;
    while (WaitForSingleObject(process.hProcess, 25) == WAIT_TIMEOUT && GetTickCount64() < deadline) {
        EnumDesktopWindows(desktop, find_window, (LPARAM)&target);
        if (target.window && IsWindowVisible(target.window)) break;
    }
    if (!target.window || !IsWindowVisible(target.window)) {
        fputs("The child did not show a screensaver window on the isolated desktop.\n", stderr);
        goto done;
    }
    if (!PostMessageW(target.window, WM_KEYDOWN, VK_ESCAPE, 1) ||
        WaitForSingleObject(process.hProcess, 5000) != WAIT_OBJECT_0) {
        fputs("The screensaver did not exit after keyboard input.\n", stderr);
        goto done;
    }
    DWORD child_result;
    if (!GetExitCodeProcess(process.hProcess, &child_result) || child_result != 0) {
        fputs("The screensaver did not report a clean exit.\n", stderr);
        goto done;
    }
    puts("Packaged screensaver opened on an isolated desktop and dismissed with keyboard input.");
    if (!SetThreadDesktop(desktop)) {
        fprintf(stderr, "Could not create the preview host on the isolated desktop (%lu).\n", GetLastError());
        goto done;
    }
    if (!check_preview(saver, desktop_name, L' ') || !check_preview(saver, desktop_name, L':') ||
        !check_invalid_preview(saver, desktop_name)) goto done;
    puts("Packaged screensaver embedded in its preview host, resized, and exited with the host.");
    if (!check_configuration(saver, desktop_name, desktop, L"/c") ||
        !check_configuration(saver, desktop_name, desktop, L"/c:0")) goto done;
    puts("Packaged screensaver opened and closed configuration without starting another wallpaper instance.");
    status = 0;

done:
    close_process(&process);
    SetThreadDesktop(original);
    CloseDesktop(desktop);
    return status;
}
