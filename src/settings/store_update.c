#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include "store_update.h"
#include <appmodel.h>
#include <asyncinfo.h>
#include <roapi.h>
#include <shellapi.h>
#include <shobjidl.h>
#include <winstring.h>

/* The MinGW headers omit Windows.Services.Store. These are the portions of
 * the Windows SDK's WinRT interfaces used by the availability check. */
typedef struct StoreUpdateList StoreUpdateList;
typedef struct StoreOperation StoreOperation;
typedef struct StoreContext StoreContext;
typedef struct StoreContextStatics StoreContextStatics;

struct StoreUpdateList {
    const struct {
        IInspectableVtbl base;
        void (STDMETHODCALLTYPE *get_at)(void);
        HRESULT (STDMETHODCALLTYPE *get_Size)(StoreUpdateList *, UINT32 *);
    } *lpVtbl;
};

struct StoreOperation {
    const struct {
        IInspectableVtbl base;
        void (STDMETHODCALLTYPE *put_completed)(void);
        void (STDMETHODCALLTYPE *get_completed)(void);
        HRESULT (STDMETHODCALLTYPE *GetResults)(StoreOperation *, StoreUpdateList **);
    } *lpVtbl;
};

struct StoreContext {
    const struct {
        IInspectableVtbl base;
        void (STDMETHODCALLTYPE *preceding_methods[17])(void);
        HRESULT (STDMETHODCALLTYPE *GetAppAndOptionalStorePackageUpdatesAsync)(StoreContext *, StoreOperation **);
    } *lpVtbl;
};

struct StoreContextStatics {
    const struct {
        IInspectableVtbl base;
        HRESULT (STDMETHODCALLTYPE *GetDefault)(StoreContextStatics *, StoreContext **);
    } *lpVtbl;
};

static const IID store_context_statics_id =
    {0x9c06ee5f, 0x15c0, 0x4e72, {0x93, 0x30, 0xd6, 0x19, 0x1c, 0xeb, 0xd1, 0x9c}};
/* MinGW declares IID_IAsyncInfo without exporting it from libuuid. */
static const IID async_info_id =
    {0x00000036, 0, 0, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}};
static const WCHAR store_context_class[] = L"Windows.Services.Store.StoreContext";
#define ASCIIWALL_STORE_ID L"9NH80RSL0XN7"

enum { CHECK_TIMEOUT_MS = 15 * 1000, CHECK_TIMER_MS = 250 };
static const ULONGLONG check_interval = 24 * 60 * 60 * 10000000ULL;
static const WCHAR cache_key[] = L"Software\\AsciiWall\\StoreUpdate";
static const WCHAR cache_value[] = L"CheckState";

static StoreContext *s_context;
static StoreOperation *s_operation;
static IAsyncInfo *s_status;
static HWND s_owner;
static ULONGLONG s_started;
static ULONGLONG s_last_attempt;

static BOOL has_package_identity(void) {
    UINT32 length = 0;
    return GetCurrentPackageFullName(&length, NULL) == ERROR_INSUFFICIENT_BUFFER;
}

BOOL store_update_supported(void) {
#ifdef ASCIIWALL_STORE_UPDATE_PREVIEW
    return TRUE;
#else
    return has_package_identity();
#endif
}

static void load_last_attempt(void) {
    if (s_last_attempt) return;
    /* Earlier builds stored the timestamp followed by a cached package name. */
    struct {
        ULONGLONG last_attempt;
        WCHAR package[MAX_PATH];
    } saved;
    DWORD size = sizeof saved;
    if (RegGetValueW(HKEY_CURRENT_USER, cache_key, cache_value, RRF_RT_REG_QWORD | RRF_RT_REG_BINARY,
                     NULL, &saved, &size) == ERROR_SUCCESS &&
        (size == sizeof saved.last_attempt || size == sizeof saved))
        s_last_attempt = saved.last_attempt;
}

static ULONGLONG current_file_time(void) {
    FILETIME now;
    GetSystemTimeAsFileTime(&now);
    return ((ULONGLONG)now.dwHighDateTime << 32) | now.dwLowDateTime;
}

static void finish_check(BOOL cancel) {
    KillTimer(s_owner, STORE_UPDATE_TIMER);
    if (s_status) {
        if (cancel) IAsyncInfo_Cancel(s_status);
        else IAsyncInfo_Close(s_status);
        IAsyncInfo_Release(s_status);
    }
    if (s_operation) IInspectable_Release((IInspectable *)s_operation);
    if (s_context) IInspectable_Release((IInspectable *)s_context);
    s_status = NULL;
    s_operation = NULL;
    s_context = NULL;
    s_owner = NULL;
    RoUninitialize();
}

StoreUpdateState store_update_begin(HWND owner, BOOL manual) {
    if (s_owner) return STORE_UPDATE_CHECKING;
#ifdef ASCIIWALL_STORE_UPDATE_PREVIEW
    /* Exercise the real Settings dialog without contacting the Store or recording a daily check. */
    if (!has_package_identity()) return manual ? STORE_UPDATE_AVAILABLE : STORE_UPDATE_IDLE;
#endif
    if (!store_update_supported()) return STORE_UPDATE_IDLE;
    load_last_attempt();
    ULONGLONG now = current_file_time();
    if (!manual && s_last_attempt && now >= s_last_attempt && now - s_last_attempt < check_interval)
        return STORE_UPDATE_IDLE;

    /* Record failed and canceled attempts too, so reopening Settings cannot
     * repeatedly contact the Store when it is slow or unavailable. */
    s_last_attempt = now;
    RegSetKeyValueW(HKEY_CURRENT_USER, cache_key, cache_value, REG_QWORD, &s_last_attempt, sizeof s_last_attempt);
    if (FAILED(RoInitialize(RO_INIT_SINGLETHREADED))) return STORE_UPDATE_FAILED;
    s_owner = owner;

    HSTRING name;
    HSTRING_HEADER name_buffer;
    StoreContextStatics *factory = NULL;
    IInitializeWithWindow *window = NULL;
    HRESULT hr = WindowsCreateStringReference(store_context_class, ARRAYSIZE(store_context_class) - 1,
                                               &name_buffer, &name);
    if (SUCCEEDED(hr)) hr = RoGetActivationFactory(name, &store_context_statics_id, (void **)&factory);
    if (SUCCEEDED(hr)) hr = factory->lpVtbl->GetDefault(factory, &s_context);
    if (factory) IInspectable_Release((IInspectable *)factory);
    if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface((IInspectable *)s_context,
                                                        &IID_IInitializeWithWindow, (void **)&window);
    if (SUCCEEDED(hr)) hr = IInitializeWithWindow_Initialize(window, owner);
    if (window) IInitializeWithWindow_Release(window);
    if (SUCCEEDED(hr)) hr = s_context->lpVtbl->GetAppAndOptionalStorePackageUpdatesAsync(s_context, &s_operation);
    if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface((IInspectable *)s_operation, &async_info_id,
                                                        (void **)&s_status);
    s_started = GetTickCount64();
    if (FAILED(hr) || !SetTimer(owner, STORE_UPDATE_TIMER, CHECK_TIMER_MS, NULL)) {
        finish_check(TRUE);
        return STORE_UPDATE_FAILED;
    }
    return STORE_UPDATE_CHECKING;
}

StoreUpdateState store_update_poll(HWND owner) {
    if (owner != s_owner || !s_status) return STORE_UPDATE_IDLE;
    AsyncStatus status;
    if (FAILED(IAsyncInfo_get_Status(s_status, &status))) {
        finish_check(TRUE);
        return STORE_UPDATE_FAILED;
    }
    if (status == Started) {
        if (GetTickCount64() - s_started < CHECK_TIMEOUT_MS) return STORE_UPDATE_CHECKING;
        finish_check(TRUE);
        return STORE_UPDATE_FAILED;
    }

    StoreUpdateState result = STORE_UPDATE_FAILED;
    StoreUpdateList *updates = NULL;
    if (status == Completed && SUCCEEDED(s_operation->lpVtbl->GetResults(s_operation, &updates))) {
        UINT32 count = 0;
        if (SUCCEEDED(updates->lpVtbl->get_Size(updates, &count)))
            result = count ? STORE_UPDATE_AVAILABLE : STORE_UPDATE_CURRENT;
    }
    if (updates) IInspectable_Release((IInspectable *)updates);
    finish_check(FALSE);
    return result;
}

void store_update_cancel(HWND owner) {
    if (s_owner && s_owner == owner) finish_check(TRUE);
}

BOOL store_update_open_listing(HWND owner) {
    static const WCHAR uri[] = L"ms-windows-store://pdp/?ProductId=" ASCIIWALL_STORE_ID;
    static const WCHAR url[] = L"https://apps.microsoft.com/detail/" ASCIIWALL_STORE_ID;
    if ((INT_PTR)ShellExecuteW(owner, L"open", uri, NULL, NULL, SW_SHOWNORMAL) > 32) return TRUE;
    return (INT_PTR)ShellExecuteW(owner, L"open", url, NULL, NULL, SW_SHOWNORMAL) > 32;
}
