#ifndef UNICODE
#define UNICODE
#endif
#define COBJMACROS
#include <windows.h>
#include <shobjidl.h>
#include <stdio.h>
#include <wchar.h>

int wmain(int argc, WCHAR *argv[]) {
    if (argc != 2) {
        fputs("Usage: shortcut-check.exe <path-to-extracted-AsciiWall-Settings.lnk>\n", stderr);
        return 2;
    }
    WCHAR shortcut[MAX_PATH], sibling[MAX_PATH], target[MAX_PATH], arguments[MAX_PATH];
    WCHAR *name = NULL;
    DWORD length = GetFullPathNameW(argv[1], ARRAYSIZE(shortcut), shortcut, &name);
    if (!length || length >= ARRAYSIZE(shortcut) || !name ||
        _wcsicmp(name, L"AsciiWall Settings.lnk")) {
        fputs("Choose the Settings shortcut from the extracted ZIP.\n", stderr);
        return 2;
    }
    size_t directory_length = (size_t)(name - shortcut);
    if (swprintf(sibling, ARRAYSIZE(sibling), L"%.*lsasciiwall.exe", (int)directory_length, shortcut) < 0) {
        fputs("The extracted executable path is too long.\n", stderr);
        return 2;
    }

    HRESULT result = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if (FAILED(result)) {
        fprintf(stderr, "Could not initialize the Shell link test (0x%08lx).\n", (unsigned long)result);
        return 1;
    }
    IShellLinkW *link = NULL;
    IPersistFile *file = NULL;
    result = CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (void **)&link);
    if (SUCCEEDED(result)) result = IShellLinkW_QueryInterface(link, &IID_IPersistFile, (void **)&file);
    if (SUCCEEDED(result)) result = IPersistFile_Load(file, shortcut, STGM_READ);
    if (SUCCEEDED(result)) result = IShellLinkW_Resolve(link, NULL, SLR_NO_UI | SLR_NOSEARCH | SLR_NOTRACK);
    if (SUCCEEDED(result)) result = IShellLinkW_GetPath(link, target, ARRAYSIZE(target), NULL, 0);
    if (SUCCEEDED(result)) result = IShellLinkW_GetArguments(link, arguments, ARRAYSIZE(arguments));
    if (file) IPersistFile_Release(file);
    if (link) IShellLinkW_Release(link);
    CoUninitialize();
    if (FAILED(result)) {
        fprintf(stderr, "Windows could not resolve the extracted Settings shortcut (0x%08lx).\n", (unsigned long)result);
        return 1;
    }
    if (_wcsicmp(target, sibling) || wcscmp(arguments, L"--settings")) {
        fwprintf(stderr, L"Settings shortcut resolved to \"%ls\" with arguments \"%ls\".\n", target, arguments);
        return 1;
    }
    puts("The Settings shortcut resolves to the executable beside it with --settings.");
    return 0;
}
