#ifndef ASCIIWALL_WINDOWS_PATHS_H
#define ASCIIWALL_WINDOWS_PATHS_H

#include <windows.h>
#include <wchar.h>

static inline BOOL join_path(WCHAR *out, size_t capacity, const WCHAR *directory, const WCHAR *name) {
    size_t dir_len = wcslen(directory), name_len = wcslen(name);
    if (dir_len + 1 + name_len + 1 > capacity) return FALSE;
    wcscpy(out, directory);
    wcscat(out, L"\\");
    wcscat(out, name);
    return TRUE;
}

#endif
