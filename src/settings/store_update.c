#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include "store_update.h"
#include "../host/environment.h"
#include <appmodel.h>
#include <asyncinfo.h>
#include <roapi.h>
#include <shobjidl.h>
#include <winstring.h>

/* The MinGW headers omit Windows.Services.Store. These are the portions of
 * the Windows SDK's WinRT interfaces used by the updater. */
typedef struct StoreUpdateList StoreUpdateList;
typedef struct StoreOperation StoreOperation;
typedef struct StoreInstallOperation StoreInstallOperation;
typedef struct StoreInstallResult StoreInstallResult;
typedef struct StoreContext StoreContext;
typedef struct StoreContext3 StoreContext3;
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

struct StoreInstallResult {
    const struct {
        IInspectableVtbl base;
        HRESULT (STDMETHODCALLTYPE *get_OverallState)(StoreInstallResult *, INT32 *);
    } *lpVtbl;
};

struct StoreInstallOperation {
    const struct {
        IInspectableVtbl base;
        void (STDMETHODCALLTYPE *progress_and_completed_methods[4])(void);
        HRESULT (STDMETHODCALLTYPE *GetResults)(StoreInstallOperation *, StoreInstallResult **);
    } *lpVtbl;
};

struct StoreContext {
    const struct {
        IInspectableVtbl base;
        void (STDMETHODCALLTYPE *preceding_methods[17])(void);
        HRESULT (STDMETHODCALLTYPE *GetAppAndOptionalStorePackageUpdatesAsync)(StoreContext *, StoreOperation **);
    } *lpVtbl;
};

struct StoreContext3 {
    const struct {
        IInspectableVtbl base;
        HRESULT (STDMETHODCALLTYPE *get_CanSilentlyDownloadStorePackageUpdates)(StoreContext3 *, boolean *);
        HRESULT (STDMETHODCALLTYPE *TrySilentDownloadStorePackageUpdatesAsync)(
            StoreContext3 *, IInspectable *, StoreInstallOperation **);
        HRESULT (STDMETHODCALLTYPE *TrySilentDownloadAndInstallStorePackageUpdatesAsync)(
            StoreContext3 *, IInspectable *, StoreInstallOperation **);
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
static const IID store_context3_id =
    {0xe26226ca, 0x1a01, 0x4730, {0x85, 0xa6, 0xec, 0xc8, 0x96, 0xe4, 0xae, 0x38}};
/* Windows.Foundation.Collections.IIterable<Windows.Services.Store.StorePackageUpdate>. */
static const IID store_update_iterable_id =
    {0x6b076c51, 0x849e, 0x5ec5, {0xae, 0xd5, 0x9b, 0x05, 0x85, 0x59, 0x19, 0x02}};
/* MinGW declares IID_IAsyncInfo without exporting it from libuuid. */
static const IID async_info_id =
    {0x00000036, 0, 0, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}};
static const WCHAR store_context_class[] = L"Windows.Services.Store.StoreContext";
enum { CHECK_TIMEOUT_MS = 15 * 1000, CHECK_TIMER_MS = 250 };
enum { INSTALL_TIMEOUT_MS = 30 * 60 * 1000, INSTALL_TIMER_MS = 1000 };
enum { MIN_RESTART_UPTIME_MS = 60 * 1000 };
enum { STORE_PACKAGE_UPDATE_COMPLETED = 3 };
static const ULONGLONG check_interval = 24 * 60 * 60 * 10000000ULL;
static const WCHAR cache_key[] = L"Software\\AsciiWall\\StoreUpdate";
static const WCHAR cache_value[] = L"CheckState";

static StoreContext *s_context;
static StoreContext3 *s_update_context;
static IInspectable *s_packages;
static StoreOperation *s_operation;
static StoreInstallOperation *s_transfer;
static IAsyncInfo *s_status;
static HWND s_owner;
static UINT_PTR s_transfer_timer;
static BOOL s_deploying;
static ULONGLONG s_process_started;
static ULONGLONG s_started;
static ULONGLONG s_last_attempt;

void store_update_init(void) {
    s_process_started = GetTickCount64();
}

BOOL store_update_supported(void) {
    if (ASCIIWALL_DEV) return FALSE;
    WCHAR family[128];
    UINT32 length = ARRAYSIZE(family);
    if (GetCurrentPackageFamilyName(&length, family) != ERROR_SUCCESS) return FALSE;
    /* Local MSIX builds have package identity without a Store listing. */
    const WCHAR *publisher = wcschr(family, L'_');
    if (!publisher) return FALSE;
    size_t name_length = publisher - family;
    return CompareStringOrdinal(family, (int)name_length, L"AsciiWall.LocalPreview", -1, TRUE) != CSTR_EQUAL &&
           CompareStringOrdinal(family, (int)name_length, L"AsciiWall.LocalTest", -1, TRUE) != CSTR_EQUAL;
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

static void release_status(BOOL cancel) {
    if (s_status) {
        if (cancel) IAsyncInfo_Cancel(s_status);
        else IAsyncInfo_Close(s_status);
        IAsyncInfo_Release(s_status);
    }
    s_status = NULL;
}

static void release_transfer(BOOL cancel) {
    release_status(cancel);
    if (s_transfer) IInspectable_Release((IInspectable *)s_transfer);
    s_transfer = NULL;
}

static void finish_update(BOOL cancel) {
    if (s_transfer_timer) KillTimer(NULL, s_transfer_timer);
    release_transfer(cancel);
    if (s_owner) KillTimer(s_owner, STORE_UPDATE_TIMER);
    if (s_operation) IInspectable_Release((IInspectable *)s_operation);
    if (s_packages) IInspectable_Release(s_packages);
    if (s_update_context) IInspectable_Release((IInspectable *)s_update_context);
    if (s_context) IInspectable_Release((IInspectable *)s_context);
    s_operation = NULL;
    s_packages = NULL;
    s_update_context = NULL;
    s_transfer_timer = 0;
    s_deploying = FALSE;
    s_context = NULL;
    s_owner = NULL;
    RoUninitialize();
}

StoreUpdateState store_update_begin(HWND owner, BOOL manual) {
    if (ASCIIWALL_DEV) return STORE_UPDATE_IDLE;
    if (s_transfer_timer) {
        s_owner = owner;
        return STORE_UPDATE_CHECKING;
    }
    if (s_owner) return STORE_UPDATE_CHECKING;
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
        finish_update(TRUE);
        return STORE_UPDATE_FAILED;
    }
    return STORE_UPDATE_CHECKING;
}

static BOOL silent_download_allowed(void) {
    boolean allowed = FALSE;
    return SUCCEEDED(s_update_context->lpVtbl->get_CanSilentlyDownloadStorePackageUpdates(
        s_update_context, &allowed)) && allowed;
}

static BOOL start_transfer(BOOL deploy) {
    if (!silent_download_allowed()) return FALSE;
    if (deploy && FAILED(RegisterApplicationRestart(L"--settings", RESTART_NO_CRASH | RESTART_NO_HANG)))
        return FALSE;
    s_deploying = deploy;

    HRESULT hr = deploy
        ? s_update_context->lpVtbl->TrySilentDownloadAndInstallStorePackageUpdatesAsync(
            s_update_context, s_packages, &s_transfer)
        : s_update_context->lpVtbl->TrySilentDownloadStorePackageUpdatesAsync(
            s_update_context, s_packages, &s_transfer);
    if (SUCCEEDED(hr) && s_transfer)
        hr = IInspectable_QueryInterface((IInspectable *)s_transfer, &async_info_id, (void **)&s_status);
    s_started = GetTickCount64();
    return SUCCEEDED(hr) && s_status;
}

static void report_transfer(StoreUpdateState state, BOOL cancel) {
    HWND owner = s_owner;
    if (s_deploying && state != STORE_UPDATE_INSTALLED) UnregisterApplicationRestart();
    finish_update(cancel);
    if (owner) SendMessageW(owner, STORE_UPDATE_RESULT, state, 0);
}

static BOOL transfer_completed(void) {
    StoreInstallResult *result = NULL;
    INT32 overall = 0;
    BOOL completed = SUCCEEDED(s_transfer->lpVtbl->GetResults(s_transfer, &result)) && result &&
        SUCCEEDED(result->lpVtbl->get_OverallState(result, &overall)) &&
        overall == STORE_PACKAGE_UPDATE_COMPLETED;
    if (result) IInspectable_Release((IInspectable *)result);
    return completed;
}

static void CALLBACK poll_transfer(HWND window, UINT message, UINT_PTR timer, DWORD time) {
    if (timer != s_transfer_timer) return;
    if (s_transfer) {
        AsyncStatus status;
        if (FAILED(IAsyncInfo_get_Status(s_status, &status))) {
            report_transfer(STORE_UPDATE_DEFERRED, TRUE);
            return;
        }
        if (status == Started && GetTickCount64() - s_started < INSTALL_TIMEOUT_MS) return;
        if (status != Completed || !transfer_completed()) {
            report_transfer(STORE_UPDATE_DEFERRED, status == Started);
            return;
        }
        if (s_deploying) {
            report_transfer(STORE_UPDATE_INSTALLED, FALSE);
            return;
        }
        release_transfer(FALSE);
    }

    /* Windows only restarts processes that have run for at least 60 seconds.
     * The download can start earlier without shutting the current version down. */
    if (GetTickCount64() - s_process_started < MIN_RESTART_UPTIME_MS) return;
    if (!start_transfer(TRUE)) report_transfer(STORE_UPDATE_DEFERRED, TRUE);
}

StoreUpdateState store_update_install(HWND owner) {
    if (ASCIIWALL_DEV) return STORE_UPDATE_IDLE;
    if (owner != s_owner || !s_packages || s_transfer_timer) return STORE_UPDATE_IDLE;
    /* Poll the Store operation on the UI thread, independently of the Settings window. */
    s_transfer_timer = SetTimer(NULL, 0, INSTALL_TIMER_MS, poll_transfer);
    if (!s_transfer_timer || !start_transfer(FALSE)) {
        finish_update(TRUE);
        return STORE_UPDATE_DEFERRED;
    }
    return STORE_UPDATE_CHECKING;
}

static BOOL prepare_install(StoreUpdateList *updates) {
    return SUCCEEDED(IInspectable_QueryInterface((IInspectable *)s_context, &store_context3_id,
                                                 (void **)&s_update_context)) &&
        silent_download_allowed() &&
        SUCCEEDED(IInspectable_QueryInterface((IInspectable *)updates, &store_update_iterable_id,
                                               (void **)&s_packages));
}

StoreUpdateState store_update_poll(HWND owner, BOOL can_install) {
    if (owner != s_owner || !s_operation) return STORE_UPDATE_IDLE;
    AsyncStatus status;
    if (FAILED(IAsyncInfo_get_Status(s_status, &status))) {
        finish_update(TRUE);
        return STORE_UPDATE_FAILED;
    }
    if (status == Started) {
        if (GetTickCount64() - s_started < CHECK_TIMEOUT_MS) return STORE_UPDATE_CHECKING;
        finish_update(TRUE);
        return STORE_UPDATE_FAILED;
    }

    StoreUpdateState result = STORE_UPDATE_FAILED;
    StoreUpdateList *updates = NULL;
    if (status == Completed && SUCCEEDED(s_operation->lpVtbl->GetResults(s_operation, &updates)) && updates) {
        UINT32 count = 0;
        if (SUCCEEDED(updates->lpVtbl->get_Size(updates, &count))) {
            if (!count) result = STORE_UPDATE_CURRENT;
            else if (!can_install) result = STORE_UPDATE_DRAFT_PENDING;
            else result = prepare_install(updates) ? STORE_UPDATE_READY : STORE_UPDATE_DEFERRED;
        }
    }
    if (updates) IInspectable_Release((IInspectable *)updates);
    if (result == STORE_UPDATE_READY) {
        KillTimer(owner, STORE_UPDATE_TIMER);
        release_status(FALSE);
        IInspectable_Release((IInspectable *)s_operation);
        s_operation = NULL;
    } else {
        finish_update(FALSE);
    }
    return result;
}

void store_update_cancel(HWND owner) {
    if (s_owner != owner || !owner) return;
    if (s_transfer_timer) s_owner = NULL;
    else finish_update(TRUE);
}
