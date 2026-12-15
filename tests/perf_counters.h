#pragma once
#include <psapi.h>

/* The bundled MinGW headers can predate PROCESS_MEMORY_COUNTERS_EX2. */
typedef struct {
    PROCESS_MEMORY_COUNTERS_EX base;
    SIZE_T private_working_set;
    ULONG64 shared_commit;
} MemoryCountersEx2;

static unsigned long long time_ticks(FILETIME time) {
    return ((unsigned long long)time.dwHighDateTime << 32) | time.dwLowDateTime;
}

static BOOL process_sample(HANDLE process, MemoryCountersEx2 *memory, unsigned long long *cpu) {
    FILETIME created, exited, kernel, user;
    *memory = (MemoryCountersEx2){ .base.cb = sizeof *memory };
    if (!GetProcessMemoryInfo(process, (PROCESS_MEMORY_COUNTERS *)memory, sizeof *memory) ||
        !memory->private_working_set || !GetProcessTimes(process, &created, &exited, &kernel, &user))
        return FALSE;
    *cpu = time_ticks(kernel) + time_ticks(user);
    return TRUE;
}
