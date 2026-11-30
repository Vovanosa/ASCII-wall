#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <dwmapi.h>
#include <psapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

/* The bundled MinGW headers can predate PROCESS_MEMORY_COUNTERS_EX2. */
typedef struct {
    PROCESS_MEMORY_COUNTERS_EX base;
    SIZE_T private_working_set;
    ULONG64 shared_commit;
} MemoryCountersEx2;

typedef struct {
    RECT monitor, work;
    UINT dpi;
    BYTE ac_power;
    BOOL covered, settings_open;
} BenchmarkState;

/* Match the wallpaper's coverage rule. A partial overlap is allowed. */
static BOOL desktop_covered(const RECT *work) {
    for (HWND window = GetTopWindow(NULL); window; window = GetWindow(window, GW_HWNDNEXT)) {
        if (!IsWindowVisible(window) || IsIconic(window)) continue;
        DWORD cloaked = 0;
        DwmGetWindowAttribute(window, DWMWA_CLOAKED, &cloaked, sizeof cloaked);
        if (cloaked || (GetWindowLongPtrW(window, GWL_EXSTYLE) & WS_EX_TRANSPARENT)) continue;
        WCHAR name[32];
        if (!GetClassNameW(window, name, ARRAYSIZE(name))) continue;
        if (!wcscmp(name, L"Progman") || !wcscmp(name, L"WorkerW")) break;
        if (!wcscmp(name, L"Shell_TrayWnd")) continue;
        RECT r;
        if (GetWindowRect(window, &r) && r.left <= work->left && r.top <= work->top &&
            r.right >= work->right && r.bottom >= work->bottom) return TRUE;
    }
    return FALSE;
}

static BOOL read_state(DWORD pid, BenchmarkState *state) {
    MONITORINFO monitor = { .cbSize = sizeof monitor };
    SYSTEM_POWER_STATUS power;
    if (!GetShellWindow() || !GetSystemPowerStatus(&power) ||
        !GetMonitorInfoW(MonitorFromPoint((POINT){0, 0}, MONITOR_DEFAULTTOPRIMARY), &monitor)) return FALSE;
    HWND settings = FindWindowW(L"AsciiWall.Settings", NULL);
    DWORD settings_pid = 0;
    if (settings) GetWindowThreadProcessId(settings, &settings_pid);
    *state = (BenchmarkState){ .monitor = monitor.rcMonitor, .work = monitor.rcWork,
        .dpi = GetDpiForSystem(), .ac_power = power.ACLineStatus,
        .covered = desktop_covered(&monitor.rcWork),
        .settings_open = settings_pid == pid && IsWindowVisible(settings) && !IsIconic(settings) };
    return TRUE;
}

static unsigned long long time_ticks(FILETIME time) {
    return ((unsigned long long)time.dwHighDateTime << 32) | time.dwLowDateTime;
}

static int sample(HANDLE process, DWORD pid, BOOL want_covered, unsigned long seconds) {
    BenchmarkState start;
    if (!read_state(pid, &start) || start.covered != want_covered) {
        fputws(L"The desktop is unavailable or its coverage does not match the requested mode.\n", stderr);
        return 1;
    }
    SYSTEM_INFO system;
    GetNativeSystemInfo(&system);
    printf("# pid=%lu,display=%ldx%ld,work_area=%ldx%ld,dpi=%u,logical_cpus=%lu,"
           "ac_power=%u,covered=%d,settings_open=%d\n", pid,
           start.monitor.right - start.monitor.left, start.monitor.bottom - start.monitor.top,
           start.work.right - start.work.left, start.work.bottom - start.work.top,
           start.dpi, system.dwNumberOfProcessors, start.ac_power, start.covered, start.settings_open);
    puts("elapsed_seconds,cpu_seconds,private_working_bytes,total_working_bytes,private_commit_bytes");

    LARGE_INTEGER frequency, origin;
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&origin);
    unsigned long long cpu_origin = 0;
    for (unsigned long i = 0; i <= seconds; ++i) {
        BenchmarkState current;
        if (!read_state(pid, &current) || current.covered != want_covered ||
            current.settings_open != start.settings_open || current.ac_power != start.ac_power ||
            current.dpi != start.dpi || !EqualRect(&current.monitor, &start.monitor) ||
            !EqualRect(&current.work, &start.work)) {
            fputws(L"Desktop, Settings, display, or power state changed during the run. Discard these samples.\n", stderr);
            return 1;
        }

        MemoryCountersEx2 memory = { .base.cb = sizeof memory };
        FILETIME created, exited, kernel, user;
        LARGE_INTEGER now;
        if (!GetProcessMemoryInfo(process, (PROCESS_MEMORY_COUNTERS *)&memory, sizeof memory) ||
            !memory.private_working_set || !GetProcessTimes(process, &created, &exited, &kernel, &user) ||
            WaitForSingleObject(process, 0) != WAIT_TIMEOUT) {
            fputws(L"The wallpaper exited or the Windows process counters are unavailable.\n", stderr);
            return 1;
        }
        QueryPerformanceCounter(&now);
        unsigned long long cpu = time_ticks(kernel) + time_ticks(user);
        if (i == 0) cpu_origin = cpu;
        double elapsed = (now.QuadPart - origin.QuadPart) / (double)frequency.QuadPart;
        double cpu_seconds = (cpu - cpu_origin) / 10000000.0;
        printf("%.6f,%.7f,%llu,%llu,%llu\n", elapsed, cpu_seconds,
               (unsigned long long)memory.private_working_set,
               (unsigned long long)memory.base.WorkingSetSize,
               (unsigned long long)memory.base.PrivateUsage);
        if (i < seconds) Sleep(1000);
    }
    return 0;
}

int wmain(int argc, WCHAR *argv[]) {
    if ((argc != 2 && argc != 3) || (wcscmp(argv[1], L"covered") && wcscmp(argv[1], L"uncovered"))) {
        fputws(L"Usage: wallpaper-benchmark.exe <covered|uncovered> [seconds]\n", stderr);
        return 2;
    }
    unsigned long seconds = 60;
    if (argc == 3) {
        WCHAR *end;
        seconds = wcstoul(argv[2], &end, 10);
        if (*end || seconds < 5 || seconds > 600) {
            fputws(L"Choose a sample duration between 5 and 600 seconds.\n", stderr);
            return 2;
        }
    }
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    HWND wallpaper = FindWindowW(L"AsciiWall.Ctl", NULL);
    DWORD pid = 0;
    if (wallpaper) GetWindowThreadProcessId(wallpaper, &pid);
    HANDLE process = pid ? OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, pid) : NULL;
    WCHAR binary[MAX_PATH];
    DWORD length = ARRAYSIZE(binary);
    if (!process || !QueryFullProcessImageNameW(process, 0, binary, &length)) {
        fputws(L"Start AsciiWall in this Windows session before measuring it.\n", stderr);
        if (process) CloseHandle(process);
        return 1;
    }
    fwprintf(stderr, L"Measuring %ls in 5 seconds.\n", binary);
    Sleep(5000);
    int result = sample(process, pid, !wcscmp(argv[1], L"covered"), seconds);
    CloseHandle(process);
    return result;
}
