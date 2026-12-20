#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <asyncinfo.h>
#include <roapi.h>
#include <winstring.h>
#include "store_startup.h"

/* MinGW lacks Windows.ApplicationModel.StartupTask. Only the required
 * IStartupTaskStatics, IStartupTask and IAsyncOperation slots are used. */
typedef struct StartupFactory StartupFactory;
typedef struct StartupTask StartupTask;
typedef struct StartupOperation StartupOperation;
struct StartupFactory {
    const struct {
        IInspectableVtbl base;
        void (STDMETHODCALLTYPE *GetForCurrentPackageAsync)(void);
        HRESULT (STDMETHODCALLTYPE *GetAsync)(StartupFactory *, HSTRING, StartupOperation **);
    } *lpVtbl;
};
struct StartupTask {
    const struct {
        IInspectableVtbl base;
        HRESULT (STDMETHODCALLTYPE *RequestEnableAsync)(StartupTask *, StartupOperation **);
        HRESULT (STDMETHODCALLTYPE *Disable)(StartupTask *);
        HRESULT (STDMETHODCALLTYPE *get_State)(StartupTask *, StartupState *);
    } *lpVtbl;
};
struct StartupOperation {
    const struct {
        IInspectableVtbl base;
        void (STDMETHODCALLTYPE *put_Completed)(void);
        void (STDMETHODCALLTYPE *get_Completed)(void);
        HRESULT (STDMETHODCALLTYPE *GetResults)(StartupOperation *, void *);
    } *lpVtbl;
};

static HRESULT get_result(StartupOperation *op, void *result, ULONGLONG deadline) {
    static const IID async_id = {0x36,0,0,{0xc0,0,0,0,0,0,0,0x46}};
    IAsyncInfo *info = NULL;
    HRESULT hr = IInspectable_QueryInterface((IInspectable *)op, &async_id, (void **)&info);
    if (SUCCEEDED(hr)) {
        AsyncStatus status;
        while (SUCCEEDED(hr = IAsyncInfo_get_Status(info, &status)) && status == Started) {
            if (GetTickCount64() >= deadline) {
                IAsyncInfo_Cancel(info);
                hr = HRESULT_FROM_WIN32(ERROR_TIMEOUT);
                break;
            }
            Sleep(5);
        }
        if (SUCCEEDED(hr)) hr = status == Completed ? op->lpVtbl->GetResults(op, result) : E_FAIL;
        IAsyncInfo_Release(info);
    }
    IInspectable_Release((IInspectable *)op);
    return hr;
}

static StartupState run_task(StartupAction action) {
    static const IID factory_id =
        {0xee5b60bd,0xa148,0x41a7,{0xb2,0x6e,0xe8,0xb8,0x8a,0x1e,0x62,0xf8}};
    static const WCHAR class_name[] = L"Windows.ApplicationModel.StartupTask";
    static const WCHAR task_id[] = L"AsciiWallStartup";
    HSTRING name = NULL, id = NULL;
    StartupFactory *factory = NULL;
    StartupOperation *op = NULL;
    StartupTask *task = NULL;
    StartupState state = TASK_ERROR;
    ULONGLONG deadline = GetTickCount64() + 2000;
    HRESULT hr = WindowsCreateString(class_name, ARRAYSIZE(class_name)-1, &name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(task_id, ARRAYSIZE(task_id)-1, &id);
    if (SUCCEEDED(hr)) hr = RoGetActivationFactory(name, &factory_id, (void **)&factory);
    if (SUCCEEDED(hr)) hr = factory->lpVtbl->GetAsync(factory, id, &op);
    if (SUCCEEDED(hr)) hr = get_result(op, &task, deadline);
    if (SUCCEEDED(hr) && task) {
        hr = task->lpVtbl->get_State(task, &state);
        if (GetTickCount64() >= deadline) hr = HRESULT_FROM_WIN32(ERROR_TIMEOUT);
        if (SUCCEEDED(hr) && action == STARTUP_ENABLE && state == TASK_OFF) {
            hr = task->lpVtbl->RequestEnableAsync(task, &op);
            if (SUCCEEDED(hr)) hr = get_result(op, &state, deadline);
        } else if (SUCCEEDED(hr) && action == STARTUP_DISABLE && state == TASK_ON) {
            hr = task->lpVtbl->Disable(task);
            if (SUCCEEDED(hr)) hr = task->lpVtbl->get_State(task, &state);
        }
    }
    if (task) IInspectable_Release((IInspectable *)task);
    if (factory) IInspectable_Release((IInspectable *)factory);
    WindowsDeleteString(id);
    WindowsDeleteString(name);
    return FAILED(hr) ? TASK_ERROR : state;
}

/* Keep WinRT waits off the caller's single-threaded COM apartment. */
static DWORD WINAPI task_worker(void *arg) {
    if (FAILED(RoInitialize(RO_INIT_MULTITHREADED))) return (DWORD)TASK_ERROR;
    StartupState state = run_task((StartupAction)(UINT_PTR)arg);
    RoUninitialize();
    return (DWORD)state;
}

StartupState store_startup(StartupAction action) {
    HANDLE thread = CreateThread(NULL, 0, task_worker, (void *)(UINT_PTR)action, 0, NULL);
    if (!thread) return TASK_ERROR;
    DWORD result = (DWORD)TASK_ERROR;
    if (WaitForSingleObject(thread, 3000) == WAIT_OBJECT_0) GetExitCodeThread(thread, &result);
    CloseHandle(thread);
    return result <= TASK_POLICY_ENABLED ? (StartupState)result : TASK_ERROR;
}
