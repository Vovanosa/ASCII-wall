#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <appmodel.h>
#include <assert.h>
#include <stdio.h>

static ULONGLONG ticks;
static const WCHAR *package_family;
static ULONGLONG WINAPI test_tick_count(void) { return ticks; }
static LONG WINAPI test_package_family(UINT32 *length, PWSTR name) {
    if (!package_family) return APPMODEL_ERROR_NO_PACKAGE;
    UINT32 required = (UINT32)wcslen(package_family) + 1;
    if (*length < required) {
        *length = required;
        return ERROR_INSUFFICIENT_BUFFER;
    }
    wcscpy(name, package_family);
    *length = required;
    return ERROR_SUCCESS;
}

#define GetTickCount64 test_tick_count
#define GetCurrentPackageFamilyName test_package_family
#include "../src/settings/store_update.c"
#undef GetCurrentPackageFamilyName
#undef GetTickCount64

static StoreContext3 context;
static StoreInstallOperation transfer;
static IAsyncInfo async_info;
static IInspectable packages;
static AsyncStatus transfer_status;
static INT32 transfer_result;
static BOOL allow_transfer;
static unsigned downloads, installs, cancellations;
static StoreUpdateState reported;

static ULONG STDMETHODCALLTYPE release_object(IInspectable *self) { return 1; }
static ULONG STDMETHODCALLTYPE release_async(IAsyncInfo *self) { return 1; }
static HRESULT STDMETHODCALLTYPE close_async(IAsyncInfo *self) { return S_OK; }
static HRESULT STDMETHODCALLTYPE cancel_async(IAsyncInfo *self) { cancellations++; return S_OK; }
static HRESULT STDMETHODCALLTYPE async_status(IAsyncInfo *self, AsyncStatus *status) {
    *status = transfer_status;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE query_transfer(IInspectable *self, REFIID id, void **object) {
    assert(IsEqualIID(id, &async_info_id));
    *object = &async_info;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE download_allowed(StoreContext3 *self, boolean *allowed) {
    *allowed = allow_transfer;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE download(StoreContext3 *self, IInspectable *items, StoreInstallOperation **operation) {
    assert(items == &packages && allow_transfer);
    downloads++;
    transfer_status = Started;
    *operation = &transfer;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE install(StoreContext3 *self, IInspectable *items, StoreInstallOperation **operation) {
    WCHAR command[64];
    DWORD length = ARRAYSIZE(command), flags;
    assert(items == &packages && allow_transfer);
    assert(GetApplicationRestartSettings(GetCurrentProcess(), command, &length, &flags) == S_OK);
    assert(!wcscmp(command, L"--settings") && flags == (RESTART_NO_CRASH | RESTART_NO_HANG));
    installs++;
    transfer_status = Started;
    *operation = &transfer;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE overall_state(StoreInstallResult *self, INT32 *state) {
    *state = transfer_result;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE transfer_results(StoreInstallOperation *self, StoreInstallResult **result) {
    static const __typeof__(*(*result)->lpVtbl) vtable = {
        .base.Release = release_object, .get_OverallState = overall_state
    };
    static StoreInstallResult value = { &vtable };
    *result = &value;
    return S_OK;
}

static LRESULT CALLBACK owner_proc(HWND window, UINT message, WPARAM w, LPARAM l) {
    if (message == STORE_UPDATE_RESULT) { reported = (StoreUpdateState)w; return 0; }
    return DefWindowProcW(window, message, w, l);
}

static void prepare_notice(HWND owner) {
    assert(SUCCEEDED(RoInitialize(RO_INIT_SINGLETHREADED)));
    s_owner = owner;
    s_update_context = &context;
    s_packages = &packages;
    allow_transfer = TRUE;
    reported = STORE_UPDATE_IDLE;
}

int wmain(void) {
    static const __typeof__(*context.lpVtbl) context_vtable = {
        .base.Release = release_object, .get_CanSilentlyDownloadStorePackageUpdates = download_allowed,
        .TrySilentDownloadStorePackageUpdatesAsync = download,
        .TrySilentDownloadAndInstallStorePackageUpdatesAsync = install
    };
    static const __typeof__(*transfer.lpVtbl) transfer_vtable = {
        .base.QueryInterface = query_transfer, .base.Release = release_object, .GetResults = transfer_results
    };
    static IAsyncInfoVtbl async_vtable = {
        .Release = release_async, .get_Status = async_status, .Close = close_async, .Cancel = cancel_async
    };
    static IInspectableVtbl packages_vtable = { .Release = release_object };
    context.lpVtbl = &context_vtable;
    transfer.lpVtbl = &transfer_vtable;
    async_info.lpVtbl = &async_vtable;
    packages.lpVtbl = &packages_vtable;

    WNDCLASSW cls = { .lpfnWndProc = owner_proc, .hInstance = GetModuleHandleW(NULL),
                      .lpszClassName = L"AsciiWall.UpdateTest" };
    assert(RegisterClassW(&cls));
    HWND owner = CreateWindowW(cls.lpszClassName, NULL, 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, cls.hInstance, NULL);
    assert(owner);

    const WCHAR *local_families[] = { NULL, L"AsciiWall.LocalPreview_abc123", L"AsciiWall.LocalTest_abc123" };
    for (size_t i = 0; i < ARRAYSIZE(local_families); i++) {
        package_family = local_families[i];
        assert(!store_update_supported());
        assert(store_update_begin(owner, FALSE) == STORE_UPDATE_IDLE);
        assert(store_update_begin(owner, TRUE) == STORE_UPDATE_IDLE);
        assert(!s_owner && !s_last_attempt);
    }
    package_family = L"Publisher.AsciiWall_abc123";
    if (ASCIIWALL_DEV) {
        assert(!store_update_supported());
        assert(store_update_begin(owner, FALSE) == STORE_UPDATE_IDLE);
        assert(store_update_begin(owner, TRUE) == STORE_UPDATE_IDLE);
        assert(!s_owner && !s_last_attempt);
        prepare_notice(owner);
        assert(store_update_install(owner) == STORE_UPDATE_IDLE && !downloads && !installs);
        store_update_cancel(owner);
        DestroyWindow(owner);
        puts("DEV Store checks and downloads blocked even with package identity");
        return 0;
    }
    assert(store_update_supported());

    ticks = 100;
    store_update_init();
    prepare_notice(owner);
    ticks += STORE_UPDATE_NOTICE_MS;
    assert(store_update_install(owner) == STORE_UPDATE_CHECKING && downloads == 1 && !installs);
    assert(store_update_install(owner) == STORE_UPDATE_IDLE && downloads == 1);
    store_update_cancel(owner);
    assert(!s_owner && s_transfer_timer && !cancellations);
    assert(store_update_begin(owner, TRUE) == STORE_UPDATE_CHECKING);
    transfer_status = Completed;
    transfer_result = STORE_PACKAGE_UPDATE_COMPLETED;
    ticks = s_process_started + MIN_RESTART_UPTIME_MS - 1;
    poll_transfer(NULL, WM_TIMER, s_transfer_timer, 0);
    assert(!s_transfer && !installs && reported == STORE_UPDATE_IDLE);
    ticks++;
    poll_transfer(NULL, WM_TIMER, s_transfer_timer, 0);
    assert(installs == 1 && reported == STORE_UPDATE_IDLE);
    transfer_status = Completed;
    poll_transfer(NULL, WM_TIMER, s_transfer_timer, 0);
    assert(reported == STORE_UPDATE_INSTALLED && !s_transfer_timer && !cancellations);
    assert(SUCCEEDED(UnregisterApplicationRestart()));

    prepare_notice(owner);
    assert(store_update_install(owner) == STORE_UPDATE_CHECKING);
    transfer_status = Completed;
    allow_transfer = FALSE;
    poll_transfer(NULL, WM_TIMER, s_transfer_timer, 0);
    assert(reported == STORE_UPDATE_DEFERRED && installs == 1 && !s_transfer_timer);

    prepare_notice(owner);
    assert(store_update_install(owner) == STORE_UPDATE_CHECKING);
    transfer_status = Completed;
    transfer_result = 5; /* StorePackageUpdateState.OtherError */
    poll_transfer(NULL, WM_TIMER, s_transfer_timer, 0);
    assert(reported == STORE_UPDATE_DEFERRED && installs == 1 && !s_transfer_timer);

    prepare_notice(owner);
    assert(store_update_install(owner) == STORE_UPDATE_CHECKING);
    ticks += INSTALL_TIMEOUT_MS;
    poll_transfer(NULL, WM_TIMER, s_transfer_timer, 0);
    assert(reported == STORE_UPDATE_DEFERRED && installs == 1 && cancellations == 1 && !s_transfer_timer);

    DestroyWindow(owner);
    puts("Store update download, restart registration, deployment timing, and failure handling passed");
    return 0;
}
