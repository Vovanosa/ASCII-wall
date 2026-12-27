#define WIN32_LEAN_AND_MEAN
#include "legacy_visualizer.h"
#include <ole2.h>
#include <oleauto.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdint.h>
#include <emmintrin.h>

/* The windowless IWMPEffects ABI from the Windows Media Player SDK. */
typedef struct {
    BYTE frequency[2][LEGACY_AUDIO_BINS];
    BYTE waveform[2][LEGACY_AUDIO_BINS];
    int state;
    LONGLONG timestamp;
} TimedLevel;

typedef struct MediaEffect MediaEffect;
typedef struct {
    HRESULT (STDMETHODCALLTYPE *query_interface)(MediaEffect *, REFIID, void **);
    ULONG (STDMETHODCALLTYPE *add_ref)(MediaEffect *);
    ULONG (STDMETHODCALLTYPE *release)(MediaEffect *);
    HRESULT (STDMETHODCALLTYPE *render)(MediaEffect *, TimedLevel *, HDC, RECT *);
    HRESULT (STDMETHODCALLTYPE *media_info)(MediaEffect *, LONG, LONG, BSTR);
} MediaEffectVtable;

struct MediaEffect {
    const MediaEffectVtable *vtable;
};

typedef struct AlchemyEffect AlchemyEffect;
static void alchemy_effect_destroy(AlchemyEffect *effect);

struct AlchemyEffect {
    MediaEffect *effect;
    HDC dc;
    HBITMAP image;
    HGDIOBJ original_bitmap;
    const void *pixels;
    int width, height;
    DWORD sample_rate;
};

enum { MAX_EDGE = 1920, MAX_PIXELS = 1920 * 1200 };

static const CLSID alchemy_id = {0x0aa02e8d, 0xf851, 0x4cb0, {0x9f, 0x64, 0xbb, 0xa9, 0xbe, 0x7a, 0x98, 0x3d}};

BOOL legacy_visualizer_available(void) {
    WCHAR id[39], key[64], path[MAX_PATH];
    if (!StringFromGUID2(&alchemy_id, id, ARRAYSIZE(id))) return FALSE;
    swprintf(key, ARRAYSIZE(key), L"CLSID\\%ls\\InprocServer32", id);
    DWORD size = sizeof path;
    if (RegGetValueW(HKEY_CLASSES_ROOT, key, NULL, RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ,
                     NULL, path, &size) != ERROR_SUCCESS) return FALSE;
    DWORD attributes = GetFileAttributesW(path);
    return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
}

static AlchemyEffect *alchemy_effect_create(void) {
    static const IID effects = {0xd3984c13, 0xc3cb, 0x48e2, {0x8b, 0xe5, 0x51, 0x68, 0x34, 0x0b, 0x4f, 0x35}};
    AlchemyEffect *visualizer = calloc(1, sizeof *visualizer);
    if (!visualizer) return NULL;
    if (FAILED(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED))) {
        free(visualizer);
        return NULL;
    }
    if (FAILED(CoCreateInstance(&alchemy_id, NULL, CLSCTX_INPROC_SERVER, &effects,
                                (void **)&visualizer->effect))) {
        alchemy_effect_destroy(visualizer);
        return NULL;
    }
    return visualizer;
}

static BOOL alchemy_effect_resize(AlchemyEffect *visualizer, int width, int height) {
    if (width == visualizer->width && height == visualizer->height) return TRUE;
    if (!visualizer->dc) visualizer->dc = CreateCompatibleDC(NULL);
    if (!visualizer->dc) return FALSE;
    BITMAPINFO info = { .bmiHeader = { .biSize = sizeof(BITMAPINFOHEADER), .biWidth = width,
        .biHeight = -height, .biPlanes = 1, .biBitCount = 32, .biCompression = BI_RGB } };
    void *pixels = NULL;
    HBITMAP image = CreateDIBSection(visualizer->dc, &info, DIB_RGB_COLORS, &pixels, NULL, 0);
    if (!image) return FALSE;
    HGDIOBJ previous = SelectObject(visualizer->dc, image);
    if (!previous || previous == HGDI_ERROR) {
        DeleteObject(image);
        return FALSE;
    }
    if (visualizer->image) DeleteObject(visualizer->image);
    else visualizer->original_bitmap = previous;
    visualizer->image = image;
    visualizer->pixels = pixels;
    visualizer->width = width;
    visualizer->height = height;
    PatBlt(visualizer->dc, 0, 0, width, height, BLACKNESS);
    return TRUE;
}

static BOOL alchemy_effect_frame(AlchemyEffect *visualizer, const LegacyAudio *audio, double time) {
    if (!visualizer->image) return FALSE;
    DWORD rate = audio && audio->sample_rate ? audio->sample_rate :
        visualizer->sample_rate ? visualizer->sample_rate : 44100;
    if (rate != visualizer->sample_rate) {
        BSTR title = SysAllocString(L"");
        visualizer->effect->vtable->media_info(visualizer->effect, 2, (LONG)rate, title);
        SysFreeString(title);
        visualizer->sample_rate = rate;
    }
    TimedLevel packet = {0};
    if (audio && audio->playing) {
        memcpy(packet.frequency, audio->frequency, sizeof packet.frequency);
        memcpy(packet.waveform, audio->waveform, sizeof packet.waveform);
        packet.state = 2;
    } else {
        memset(packet.waveform, 128, sizeof packet.waveform);
    }
    packet.timestamp = (LONGLONG)(time * 10000000);
    RECT bounds = {0, 0, visualizer->width, visualizer->height};
    return SUCCEEDED(visualizer->effect->vtable->render(visualizer->effect, &packet, visualizer->dc, &bounds));
}

static void alchemy_effect_destroy(AlchemyEffect *visualizer) {
    if (!visualizer) return;
    if (visualizer->effect) visualizer->effect->vtable->release(visualizer->effect);
    if (visualizer->original_bitmap) SelectObject(visualizer->dc, visualizer->original_bitmap);
    if (visualizer->image) DeleteObject(visualizer->image);
    if (visualizer->dc) DeleteDC(visualizer->dc);
    CoUninitialize();
    free(visualizer);
}
/* Keep the legacy component and its process-wide caches out of the tray process.
   The worker writes only its requested slot. The tray presents the other slot
   until the completion event transfers ownership. */
typedef struct {
    int width, height, slot;
    BOOL rendered;
    volatile LONG quit;
    double time;
    LegacyAudio audio;
    DWORD pixels[2][MAX_PIXELS];
} AlchemyTransfer;

struct LegacyVisualizer {
    HANDLE mapping, request, ready, process;
    AlchemyTransfer *transfer;
    int width, height, shown, shown_width, shown_height;
    BOOL pending;
};

struct LegacyVisualizerStart {
    volatile LONG references;
    HANDLE worker;
    int width, height;
    LegacyVisualizer *visualizer;
};

static void soften_frame(DWORD *target, const DWORD *source, int width, int height) {
    size_t row_bytes = (size_t)width * sizeof *source;
    memcpy(target, source, row_bytes);
    for (int y = 1; y < height - 1; ++y) {
        target += width;
        source += width;
        target[0] = source[0];
        int x = 1;
        for (; x + 4 < width; x += 4) {
            const DWORD *pixel = source + x;
            __m128i center = _mm_loadu_si128((const __m128i *)pixel);
            __m128i horizontal = _mm_avg_epu8(_mm_loadu_si128((const __m128i *)(pixel - 1)),
                                            _mm_loadu_si128((const __m128i *)(pixel + 1)));
            __m128i vertical = _mm_avg_epu8(_mm_loadu_si128((const __m128i *)(pixel - width)),
                                          _mm_loadu_si128((const __m128i *)(pixel + width)));
            // Blend half of the source pixel with its four neighbors before enlargement.
            __m128i softened = _mm_avg_epu8(center, _mm_avg_epu8(horizontal, vertical));
            _mm_storeu_si128((__m128i *)(target + x), softened);
        }
        memcpy(target + x, source + x, (size_t)(width - x) * sizeof *source);
    }
    if (height > 1) memcpy(target + width, source + width, row_bytes);
}

int legacy_visualizer_worker(int argc, WCHAR **argv) {
    if (argc < 2 || wcscmp(argv[1], L"--alchemy-render")) return -1;
    if (argc != 6) return 1;
    HANDLE handles[4];
    for (int i = 0; i < 4; ++i) {
        WCHAR *end;
        unsigned long long value = _wcstoui64(argv[i + 2], &end, 10);
        if (!value || *end) return 1;
        handles[i] = (HANDLE)(uintptr_t)value;
    }
    AlchemyTransfer *transfer = MapViewOfFile(handles[0], FILE_MAP_WRITE, 0, 0, sizeof *transfer);
    if (!transfer) return 1;
    AlchemyEffect *effect = alchemy_effect_create();
    if (!effect) {
        UnmapViewOfFile(transfer);
        return 1;
    }
    SetEvent(handles[2]);
    HANDLE wait[] = {handles[3], handles[1]};
    while (WaitForMultipleObjects(ARRAYSIZE(wait), wait, FALSE, INFINITE) == WAIT_OBJECT_0 + 1 && !transfer->quit) {
        int width = transfer->width, height = transfer->height, slot = transfer->slot;
        BOOL valid = width > 0 && width <= MAX_EDGE && height > 0 && height <= MAX_EDGE &&
            width * height <= MAX_PIXELS && (slot == 0 || slot == 1);
        transfer->rendered = valid && alchemy_effect_resize(effect, width, height) &&
            alchemy_effect_frame(effect, &transfer->audio, transfer->time);
        if (transfer->rendered) {
            GdiFlush();
            soften_frame(transfer->pixels[slot], effect->pixels, width, height);
        }
        SetEvent(handles[2]);
    }
    alchemy_effect_destroy(effect);
    UnmapViewOfFile(transfer);
    return 0;
}

static BOOL start_worker(LegacyVisualizer *visualizer, HANDLE parent) {
    SIZE_T length = 0;
    InitializeProcThreadAttributeList(NULL, 1, 0, &length);
    LPPROC_THREAD_ATTRIBUTE_LIST attributes = malloc(length);
    if (!attributes || !InitializeProcThreadAttributeList(attributes, 1, 0, &length)) {
        free(attributes);
        return FALSE;
    }
    HANDLE handles[] = {visualizer->mapping, visualizer->request, visualizer->ready, parent};
    WCHAR exe[MAX_PATH], command[MAX_PATH + 130];
    PROCESS_INFORMATION process;
    STARTUPINFOEXW startup = { .StartupInfo.cb = sizeof startup, .lpAttributeList = attributes };
    DWORD size = GetModuleFileNameW(NULL, exe, ARRAYSIZE(exe));
    BOOL started = size && size < ARRAYSIZE(exe) &&
        UpdateProcThreadAttribute(attributes, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, handles, sizeof handles, NULL, NULL) &&
        swprintf(command, ARRAYSIZE(command), L"\"%ls\" --alchemy-render %llu %llu %llu %llu", exe,
            (unsigned long long)(uintptr_t)handles[0], (unsigned long long)(uintptr_t)handles[1],
            (unsigned long long)(uintptr_t)handles[2], (unsigned long long)(uintptr_t)handles[3]) > 0 &&
        CreateProcessW(exe, command, NULL, NULL, TRUE, EXTENDED_STARTUPINFO_PRESENT | CREATE_NO_WINDOW,
                       NULL, NULL, &startup.StartupInfo, &process);
    DeleteProcThreadAttributeList(attributes);
    free(attributes);
    if (!started) return FALSE;
    CloseHandle(process.hThread);
    visualizer->process = process.hProcess;
    HANDLE wait[] = {visualizer->process, visualizer->ready};
    return WaitForMultipleObjects(ARRAYSIZE(wait), wait, FALSE, 1500) == WAIT_OBJECT_0 + 1;
}

LegacyVisualizer *legacy_visualizer_create(void) {
    LegacyVisualizer *visualizer = calloc(1, sizeof *visualizer);
    if (!visualizer) return NULL;
    visualizer->shown = -1;
    SECURITY_ATTRIBUTES inherit = { .nLength = sizeof inherit, .bInheritHandle = TRUE };
    visualizer->mapping = CreateFileMappingW(INVALID_HANDLE_VALUE, &inherit, PAGE_READWRITE, 0, sizeof(AlchemyTransfer), NULL);
    if (visualizer->mapping)
        visualizer->transfer = MapViewOfFile(visualizer->mapping, FILE_MAP_WRITE, 0, 0, sizeof(AlchemyTransfer));
    visualizer->request = CreateEventW(&inherit, FALSE, FALSE, NULL);
    visualizer->ready = CreateEventW(&inherit, FALSE, FALSE, NULL);
    HANDLE parent = NULL;
    BOOL started = visualizer->transfer && visualizer->request && visualizer->ready &&
        DuplicateHandle(GetCurrentProcess(), GetCurrentProcess(), GetCurrentProcess(), &parent, SYNCHRONIZE, TRUE, 0) &&
        start_worker(visualizer, parent);
    if (parent) CloseHandle(parent);
    if (started) return visualizer;
    legacy_visualizer_destroy(visualizer);
    return NULL;
}

BOOL legacy_visualizer_resize(LegacyVisualizer *visualizer, int width, int height) {
    if (width <= 0 || height <= 0) return FALSE;
    /* Preserve aspect ratio while bounding the two shared frame buffers. */
    double scale = min(1.0, (double)MAX_EDGE / max(width, height));
    scale = min(scale, sqrt(MAX_PIXELS / ((double)width * height)));
    visualizer->width = max(1, (int)(width * scale));
    visualizer->height = max(1, (int)(height * scale));
    return TRUE;
}

static void accept_frame(LegacyVisualizer *visualizer) {
    AlchemyTransfer *transfer = visualizer->transfer;
    if (transfer->rendered) {
        visualizer->shown = transfer->slot;
        visualizer->shown_width = transfer->width;
        visualizer->shown_height = transfer->height;
    }
    visualizer->pending = FALSE;
}

static BOOL submit_frame(LegacyVisualizer *visualizer, const LegacyAudio *audio, double time) {
    AlchemyTransfer *transfer = visualizer->transfer;
    transfer->width = visualizer->width;
    transfer->height = visualizer->height;
    transfer->slot = visualizer->shown == 0 ? 1 : 0;
    transfer->time = time;
    transfer->audio = audio ? *audio : (LegacyAudio){0};
    visualizer->pending = SetEvent(visualizer->request);
    return visualizer->pending;
}

BOOL legacy_visualizer_frame(LegacyVisualizer *visualizer, const LegacyAudio *audio, double time) {
    if (WaitForSingleObject(visualizer->process, 0) != WAIT_TIMEOUT || !visualizer->width) return FALSE;
    if (visualizer->pending) {
        if (WaitForSingleObject(visualizer->ready, 0) != WAIT_OBJECT_0) return TRUE;
        accept_frame(visualizer);
        if (!visualizer->transfer->rendered) return FALSE;
    }
    return submit_frame(visualizer, audio, time);
}

BOOL legacy_visualizer_ready(const LegacyVisualizer *visualizer) {
    return visualizer && visualizer->shown >= 0 && WaitForSingleObject(visualizer->process, 0) == WAIT_TIMEOUT;
}

static void release_start(LegacyVisualizerStart *start) {
    if (InterlockedDecrement(&start->references) == 0) {
        legacy_visualizer_destroy(start->visualizer);
        free(start);
    }
}

static DWORD WINAPI prepare_first_frame(LPVOID context) {
    LegacyVisualizerStart *start = context;
    LegacyVisualizer *visualizer = legacy_visualizer_create();
    if (visualizer && legacy_visualizer_resize(visualizer, start->width, start->height) &&
        submit_frame(visualizer, NULL, 0)) {
        HANDLE wait[] = {visualizer->process, visualizer->ready};
        if (WaitForMultipleObjects(ARRAYSIZE(wait), wait, FALSE, 1500) == WAIT_OBJECT_0 + 1) {
            accept_frame(visualizer);
            if (visualizer->shown >= 0) {
                start->visualizer = visualizer;
                visualizer = NULL;
            }
        }
    }
    legacy_visualizer_destroy(visualizer);
    release_start(start);
    return 0;
}

LegacyVisualizerStart *legacy_visualizer_start(int width, int height) {
    LegacyVisualizerStart *start = calloc(1, sizeof *start);
    if (!start) return NULL;
    start->references = 2;
    start->width = width;
    start->height = height;
    start->worker = CreateThread(NULL, 0, prepare_first_frame, start, 0, NULL);
    if (start->worker) return start;
    free(start);
    return NULL;
}

void legacy_visualizer_cancel_start(LegacyVisualizerStart **request) {
    LegacyVisualizerStart *start = *request;
    if (!start) return;
    *request = NULL;
    CloseHandle(start->worker);
    release_start(start);
}

BOOL legacy_visualizer_poll_start(LegacyVisualizerStart **request, LegacyVisualizer **visualizer) {
    LegacyVisualizerStart *start = *request;
    if (!start || WaitForSingleObject(start->worker, 0) != WAIT_OBJECT_0) return FALSE;
    *visualizer = start->visualizer;
    start->visualizer = NULL;
    legacy_visualizer_cancel_start(request);
    return TRUE;
}

void legacy_visualizer_present(const LegacyVisualizer *visualizer, HDC dc, int width, int height) {
    if (width <= 0 || height <= 0) return;
    if (visualizer->shown < 0) {
        PatBlt(dc, 0, 0, width, height, BLACKNESS);
        return;
    }
    int source_width = visualizer->shown_width, source_height = visualizer->shown_height;
    int fitted_width = max(1, min(width, MulDiv(height, source_width, source_height)));
    int fitted_height = max(1, min(height, MulDiv(width, source_height, source_width)));
    int left = (width - fitted_width) / 2, top = (height - fitted_height) / 2;
    if (fitted_width < width) {
        PatBlt(dc, 0, 0, left, height, BLACKNESS);
        PatBlt(dc, left + fitted_width, 0, width - left - fitted_width, height, BLACKNESS);
    }
    if (fitted_height < height) {
        PatBlt(dc, 0, 0, width, top, BLACKNESS);
        PatBlt(dc, 0, top + fitted_height, width, height - top - fitted_height, BLACKNESS);
    }
    BITMAPINFO info = { .bmiHeader = { .biSize = sizeof(BITMAPINFOHEADER), .biWidth = source_width,
        .biHeight = -source_height, .biPlanes = 1, .biBitCount = 32, .biCompression = BI_RGB } };
    int previous = SetStretchBltMode(dc, COLORONCOLOR);
    StretchDIBits(dc, left, top, fitted_width, fitted_height, 0, 0, source_width, source_height,
        visualizer->transfer->pixels[visualizer->shown], &info, DIB_RGB_COLORS, SRCCOPY);
    if (previous) SetStretchBltMode(dc, previous);
}

static DWORD WINAPI reap_visualizer(void *process) {
    if (WaitForSingleObject(process, 300) == WAIT_TIMEOUT) TerminateProcess(process, 1);
    CloseHandle(process);
    return 0;
}

void legacy_visualizer_destroy(LegacyVisualizer *visualizer) {
    if (!visualizer) return;
    if (visualizer->process) {
        InterlockedExchange(&visualizer->transfer->quit, TRUE);
        SetEvent(visualizer->request);
        // The child has its own mapping and handles. Only its process handle must survive.
        if (!QueueUserWorkItem(reap_visualizer, visualizer->process, WT_EXECUTEDEFAULT)) {
            TerminateProcess(visualizer->process, 1);
            CloseHandle(visualizer->process);
        }
    }
    if (visualizer->transfer) UnmapViewOfFile(visualizer->transfer);
    if (visualizer->request) CloseHandle(visualizer->request);
    if (visualizer->ready) CloseHandle(visualizer->ready);
    if (visualizer->mapping) CloseHandle(visualizer->mapping);
    free(visualizer);
}
