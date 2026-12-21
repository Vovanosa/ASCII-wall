#ifndef UI_RESOURCES_H
#define UI_RESOURCES_H

#include <psapi.h>

typedef struct {
    DWORD gdi, user;
    SIZE_T bytes;
} UiResources;

static UiResources ui_resources(void) {
    HANDLE process = GetCurrentProcess();
    PROCESS_MEMORY_COUNTERS_EX memory = { .cb = sizeof memory };
    GdiFlush();
    assert(GetProcessMemoryInfo(process, (PROCESS_MEMORY_COUNTERS *)&memory, sizeof memory));
    return (UiResources){ GetGuiResources(process, GR_GDIOBJECTS),
                          GetGuiResources(process, GR_USEROBJECTS), memory.PrivateUsage };
}

static void check_ui_resources(const char *label, UiResources before) {
    UiResources after = ui_resources();
    // Sample the same state after warmup. Allow heap arenas to remain committed.
    printf("%s: GDI %lu -> %lu, USER %lu -> %lu, private %zu -> %zu KiB\n", label,
           before.gdi, after.gdi, before.user, after.user, before.bytes/1024, after.bytes/1024);
    fflush(stdout);
    assert(before.gdi && before.user && after.gdi && after.user);
    assert(after.gdi <= before.gdi && after.user <= before.user);
    assert(after.bytes <= before.bytes + 8 * 1024 * 1024);
}

#endif
