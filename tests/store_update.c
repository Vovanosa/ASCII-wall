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

#define COBJMACROS
#include <roapi.h>
#include <winstring.h>

static ULONGLONG wall = 133000000000000000ULL;
static struct { ULONGLONG attempt; WCHAR legacy_name[MAX_PATH]; } cache;
static DWORD cache_size, cache_type;
static unsigned writes, factories, queries, timers, status_releases, closes;
static HWND timer_owner, initialized_owner;
static TIMERPROC transfer_callback;
static BOOL fail_restart, restart_registered, fail_query;

static void fake_time(FILETIME *time) {
    time->dwLowDateTime = (DWORD)wall;
    time->dwHighDateTime = wall >> 32;
}

static void check_key(HKEY root, LPCWSTR key, LPCWSTR value) {
    assert(root == HKEY_CURRENT_USER && !wcscmp(key, L"Software\\AsciiWall\\StoreUpdate"));
    assert(!wcscmp(value, L"CheckState"));
}

static LONG read_cache(HKEY root, LPCWSTR key, LPCWSTR value, DWORD flags, DWORD *type, void *data, DWORD *size) {
    check_key(root, key, value);
    if (!cache_size) return ERROR_FILE_NOT_FOUND;
    assert(flags & (cache_type == REG_BINARY ? RRF_RT_REG_BINARY : RRF_RT_REG_QWORD));
    assert(*size >= cache_size);
    memcpy(data, &cache, cache_size);
    *size = cache_size;
    return ERROR_SUCCESS;
}

static LONG write_cache(HKEY root, LPCWSTR key, LPCWSTR value, DWORD type, const void *data, DWORD size) {
    check_key(root, key, value);
    assert(type == REG_QWORD && size == sizeof cache.attempt);
    memcpy(&cache, data, size);
    cache_type = type;
    cache_size = size;
    writes++;
    return ERROR_SUCCESS;
}

static UINT_PTR record_timer(HWND owner, UINT_PTR id, UINT delay, TIMERPROC callback) {
    timers++;
    if (owner) {
        assert(!timer_owner && id == 1 && delay == 250 && !callback);
        timer_owner = owner;
        return id;
    }
    assert(!transfer_callback && !id && delay == 1000 && callback);
    transfer_callback = callback;
    return 42;
}

static BOOL stop_timer(HWND owner, UINT_PTR id) {
    if (owner) {
        assert(id == 1 && (!timer_owner || timer_owner == owner));
        timer_owner = NULL;
    } else {
        assert(id == 42 && transfer_callback);
        transfer_callback = NULL;
    }
    return TRUE;
}

static HRESULT register_restart(PCWSTR command, DWORD flags) {
    assert(!wcscmp(command, L"--settings") && flags == (RESTART_NO_CRASH | RESTART_NO_HANG));
    assert(!restart_registered);
    if (fail_restart) return E_FAIL;
    HRESULT result = RegisterApplicationRestart(command, flags);
    restart_registered = SUCCEEDED(result);
    return result;
}

static HRESULT unregister_restart(void) {
    assert(restart_registered);
    HRESULT result = UnregisterApplicationRestart();
    assert(SUCCEEDED(result));
    restart_registered = FALSE;
    return result;
}

static HRESULT fake_factory(HSTRING name, REFIID id, void **object);
#define RoGetActivationFactory fake_factory
#define RegGetValueW read_cache
#define RegSetKeyValueW write_cache
#define GetSystemTimeAsFileTime fake_time
#define SetTimer record_timer
#define KillTimer stop_timer
#define RegisterApplicationRestart register_restart
#define UnregisterApplicationRestart unregister_restart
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

static StoreOperation operation;
static unsigned operation_releases, package_releases;
static ULONG STDMETHODCALLTYPE release_object(IInspectable *self) {
    if (self == (IInspectable *)&operation) operation_releases++;
    if (self == &packages) package_releases++;
    return 1;
}
static ULONG STDMETHODCALLTYPE release_async(IAsyncInfo *self) { status_releases++; return 1; }
static HRESULT STDMETHODCALLTYPE close_async(IAsyncInfo *self) { closes++; return S_OK; }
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
    assert(items == &packages && allow_transfer && restart_registered);
    WCHAR command[64];
    DWORD length = ARRAYSIZE(command), flags;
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

static StoreContext query_context;
static StoreUpdateList updates;
static UINT32 package_count;

static HRESULT STDMETHODCALLTYPE initialize_owner(IInitializeWithWindow *self, HWND owner) {
    initialized_owner = owner;
    return S_OK;
}

static ULONG STDMETHODCALLTYPE release_window(IInitializeWithWindow *self) { return 1; }

static HRESULT STDMETHODCALLTYPE query_interface(IInspectable *self, REFIID id, void **object) {
    static IInitializeWithWindowVtbl methods = { .Initialize = initialize_owner, .Release = release_window };
    static IInitializeWithWindow window = { &methods };
    if (self == (IInspectable *)&updates) {
        assert(IsEqualIID(id, &store_update_iterable_id));
        *object = &packages;
    } else if (IsEqualIID(id, &IID_IInitializeWithWindow)) {
        *object = &window;
    } else {
        assert(IsEqualIID(id, &store_context3_id));
        *object = &context;
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE get_size(StoreUpdateList *self, UINT32 *count) {
    *count = package_count;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE results(StoreOperation *self, StoreUpdateList **list) {
    assert(transfer_status == Completed);
    *list = &updates;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE request(StoreContext *self, StoreOperation **result) {
    queries++;
    if (fail_query) return E_FAIL;
    transfer_status = Started;
    *result = &operation;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE get_context(StoreContextStatics *self, StoreContext **result) {
    *result = &query_context;
    return S_OK;
}

static HRESULT fake_factory(HSTRING name, REFIID id, void **object) {
    static StoreContextStatics factory;
    static const __typeof__(*factory.lpVtbl) methods = {
        .base.Release = release_object, .GetDefault = get_context
    };
    assert(!wcscmp(WindowsGetStringRawBuffer(name, NULL), store_context_class));
    assert(IsEqualIID(id, &store_context_statics_id));
    factory.lpVtbl = &methods;
    factories++;
    *object = &factory;
    return S_OK;
}

static void check_idle(void) {
    assert(!s_owner && !timer_owner && !transfer_callback && !s_transfer_timer);
    assert(!s_context && !s_operation && !s_status && !s_packages && !s_update_context && !s_transfer);
}

static void begin_query(HWND owner, BOOL manual) {
    unsigned before = queries, registered = timers;
    initialized_owner = NULL;
    assert(store_update_begin(owner, manual) == STORE_UPDATE_CHECKING);
    assert(queries == before + 1 && factories == queries && writes == queries);
    assert(cache.attempt == wall && cache_type == REG_QWORD && cache_size == 8);
    assert(timer_owner == owner && initialized_owner == owner && s_owner == owner && timers == registered + 1);
}

static void suppressed(HWND owner) {
    unsigned before = queries, registered = timers;
    s_last_attempt = 0; /* A new process must consult persisted storage. */
    assert(store_update_begin(owner, FALSE) == STORE_UPDATE_IDLE);
    assert(queries == before && factories == before && writes == before && timers == registered);
    check_idle();
}

static void check_queries(HWND owner, HWND other) {
    const ULONGLONG day = 864000000000ULL;
    begin_query(owner, FALSE);
    assert(store_update_begin(owner, FALSE) == STORE_UPDATE_CHECKING);
    assert(store_update_begin(other, TRUE) == STORE_UPDATE_CHECKING);
    assert(queries == 1 && writes == 1 && timers == 1 && s_owner == owner);
    ticks += 14999;
    assert(store_update_poll(owner, TRUE) == STORE_UPDATE_CHECKING && timer_owner == owner);
    ticks++;
    assert(store_update_poll(owner, TRUE) == STORE_UPDATE_FAILED);
    assert(cancellations == 1 && operation_releases == 1 && status_releases == 1);
    check_idle();
    wall += day - 1;
    suppressed(owner);
    wall++;
    s_last_attempt = 0;
    begin_query(owner, FALSE);
    store_update_cancel(owner);
    assert(cancellations == 2 && operation_releases == 2 && status_releases == 2);
    check_idle();
    wall++;
    suppressed(owner);
    begin_query(other, TRUE);
    transfer_status = Completed;
    store_update_cancel(owner);
    assert(store_update_poll(owner, TRUE) == STORE_UPDATE_IDLE && timer_owner == other);
    assert(store_update_poll(other, TRUE) == STORE_UPDATE_CURRENT);
    assert(closes == 1 && operation_releases == 3 && status_releases == 3);
    check_idle();

    wall += day + 1;
    s_last_attempt = 0;
    begin_query(owner, FALSE);
    store_update_cancel(owner);
    cache_type = REG_BINARY;
    cache_size = sizeof cache;
    suppressed(owner);
    wall += day + 1;
    s_last_attempt = 0;
    begin_query(owner, FALSE);
    store_update_cancel(owner);
    cache_type = REG_BINARY;
    cache_size = 7;
    s_last_attempt = 0;
    begin_query(owner, FALSE);
    store_update_cancel(owner);
    wall--;
    s_last_attempt = 0;
    fail_query = TRUE;
    unsigned before = queries;
    assert(store_update_begin(owner, FALSE) == STORE_UPDATE_FAILED);
    assert(queries == before + 1 && cache.attempt == wall);
    fail_query = FALSE;
    suppressed(owner);

    package_count = 1;
    static const struct {
        AsyncStatus status;
        BOOL clean, allowed;
        StoreUpdateState expected;
    } cases[] = {
        { Canceled, TRUE, TRUE, STORE_UPDATE_FAILED },
        { Error, TRUE, TRUE, STORE_UPDATE_FAILED },
        { Completed, FALSE, TRUE, STORE_UPDATE_DRAFT_PENDING },
        { Completed, TRUE, FALSE, STORE_UPDATE_DEFERRED }
    };
    for (size_t i = 0; i < ARRAYSIZE(cases); i++) {
        unsigned released = operation_releases, closed = closes;
        begin_query(owner, TRUE);
        transfer_status = cases[i].status;
        allow_transfer = cases[i].allowed;
        assert(store_update_poll(owner, cases[i].clean) == cases[i].expected);
        assert(operation_releases == released + 1 && status_releases == operation_releases && closes == closed + 1);
        assert(store_update_install(owner) == STORE_UPDATE_IDLE);
        check_idle();
    }
    assert(!downloads && !installs && !package_releases && !restart_registered);
}

static void ready(HWND owner) {
    unsigned before = downloads, released = operation_releases;
    allow_transfer = TRUE;
    reported = STORE_UPDATE_IDLE;
    begin_query(owner, TRUE);
    transfer_status = Completed;
    assert(store_update_poll(owner, TRUE) == STORE_UPDATE_READY);
    assert(operation_releases == released + 1 && !timer_owner && !s_status && !s_operation);
    assert(s_packages == &packages && s_owner == owner && !transfer_callback && downloads == before);
}

static void fire_timer(void) {
    assert(transfer_callback && s_transfer_timer == 42);
    transfer_callback(NULL, WM_TIMER, 42, 0);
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
    static const __typeof__(*query_context.lpVtbl) query_methods = {
        .base.QueryInterface = query_interface, .base.Release = release_object,
        .GetAppAndOptionalStorePackageUpdatesAsync = request
    };
    static const __typeof__(*operation.lpVtbl) operation_methods = {
        .base.QueryInterface = query_transfer, .base.Release = release_object, .GetResults = results
    };
    static const __typeof__(*updates.lpVtbl) list_methods = {
        .base.QueryInterface = query_interface, .base.Release = release_object, .get_Size = get_size
    };
    query_context.lpVtbl = &query_methods;
    operation.lpVtbl = &operation_methods;
    updates.lpVtbl = &list_methods;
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
        assert(!s_owner && !s_last_attempt && !writes && !factories && !queries && !timers && !downloads && !installs);
    }
    package_family = L"Publisher.AsciiWall_abc123";
    if (ASCIIWALL_DEV) {
        assert(!store_update_supported());
        assert(store_update_begin(owner, FALSE) == STORE_UPDATE_IDLE);
        assert(store_update_begin(owner, TRUE) == STORE_UPDATE_IDLE);
        assert(!s_owner && !s_last_attempt && !writes && !factories && !queries && !timers && !downloads && !installs);
        prepare_notice(owner);
        assert(store_update_install(owner) == STORE_UPDATE_IDLE && !downloads && !installs);
        store_update_cancel(owner);
        DestroyWindow(owner);
        puts("DEV Store checks and downloads blocked even with package identity");
        return 0;
    }
    assert(store_update_supported());

    HWND other = CreateWindowW(cls.lpszClassName, NULL, 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, cls.hInstance, NULL);
    assert(other);
    check_queries(owner, other);
    ready(owner);
    assert(store_update_install(other) == STORE_UPDATE_IDLE && !downloads);
    allow_transfer = FALSE;
    assert(store_update_install(owner) == STORE_UPDATE_DEFERRED && !downloads && !installs);
    assert(package_releases == 1);
    check_idle();
    unsigned canceled = cancellations;
    ticks = 100;
    store_update_init();
    ready(owner);
    ticks += STORE_UPDATE_NOTICE_MS;
    assert(store_update_install(owner) == STORE_UPDATE_CHECKING && downloads == 1 && !installs);
    assert(store_update_install(owner) == STORE_UPDATE_IDLE && downloads == 1);
    store_update_cancel(owner);
    assert(!s_owner && s_transfer_timer && cancellations == canceled);
    unsigned before = queries;
    assert(store_update_begin(owner, TRUE) == STORE_UPDATE_CHECKING);
    assert(queries == before && factories == before && writes == before && s_owner == owner);
    transfer_status = Completed;
    transfer_result = STORE_PACKAGE_UPDATE_COMPLETED;
    ticks = s_process_started + MIN_RESTART_UPTIME_MS - 1;
    fire_timer();
    assert(!s_transfer && !installs && reported == STORE_UPDATE_IDLE);
    ticks++;
    fire_timer();
    assert(installs == 1 && reported == STORE_UPDATE_IDLE);
    transfer_status = Completed;
    fire_timer();
    assert(reported == STORE_UPDATE_INSTALLED && !s_transfer_timer && cancellations == canceled);
    assert(SUCCEEDED(UnregisterApplicationRestart()));

    ready(owner);
    assert(store_update_install(owner) == STORE_UPDATE_CHECKING);
    transfer_status = Completed;
    allow_transfer = FALSE;
    fire_timer();
    assert(reported == STORE_UPDATE_DEFERRED && installs == 1 && !s_transfer_timer);

    ready(owner);
    assert(store_update_install(owner) == STORE_UPDATE_CHECKING);
    transfer_status = Completed;
    transfer_result = 5; /* StorePackageUpdateState.OtherError */
    fire_timer();
    assert(reported == STORE_UPDATE_DEFERRED && installs == 1 && !s_transfer_timer);

    ready(owner);
    assert(store_update_install(owner) == STORE_UPDATE_CHECKING);
    ticks += INSTALL_TIMEOUT_MS;
    fire_timer();
    assert(reported == STORE_UPDATE_DEFERRED && installs == 1 && cancellations == canceled + 1 && !s_transfer_timer);

    transfer_result = STORE_PACKAGE_UPDATE_COMPLETED;
    ready(owner);
    fail_restart = TRUE;
    assert(store_update_install(owner) == STORE_UPDATE_CHECKING);
    transfer_status = Completed;
    fire_timer();
    assert(reported == STORE_UPDATE_DEFERRED && installs == 1 && !restart_registered);
    check_idle();
    fail_restart = FALSE;
    ready(owner);
    assert(store_update_install(owner) == STORE_UPDATE_CHECKING);
    transfer_status = Completed;
    fire_timer();
    assert(installs == 2 && restart_registered);
    transfer_status = Error;
    fire_timer();
    assert(reported == STORE_UPDATE_DEFERRED && !restart_registered && downloads == 6 && package_releases == 7);
    check_idle();
    DestroyWindow(other);
    DestroyWindow(owner);
    puts("Store query, cooldown, polling, transfer and restart checks passed");
    return 0;
}
