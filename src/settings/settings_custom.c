#define WIN32_LEAN_AND_MEAN
#include "settings_custom.h"
#include <commdlg.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

static const WCHAR s_preset_extension[] = L".awpreset";

static BOOL preset_directory(const WCHAR *ini, WCHAR *path) {
    static const WCHAR folder[] = L"\\Presets";
    if (!settings_file_directory(ini, path) || wcslen(path) + ARRAYSIZE(folder) > MAX_PATH)
        return FALSE;
    wcscat(path, folder);
    return TRUE;
}

static void list_presets(PresetJob *job) {
    size_t capacity = 0;
    WCHAR path[MAX_PATH], pattern[MAX_PATH];
    if (preset_directory(job->path, path) &&
        swprintf(pattern, ARRAYSIZE(pattern), L"%ls\\*%ls", path, s_preset_extension) > 0) {
        WIN32_FIND_DATAW item;
        HANDLE files = FindFirstFileW(pattern, &item);
        if (files != INVALID_HANDLE_VALUE) {
            do {
                size_t length = wcslen(item.cFileName);
                size_t extension = ARRAYSIZE(s_preset_extension) - 1;
                if (!(item.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && length > extension
                    && !_wcsicmp(item.cFileName + length - extension, s_preset_extension)) {
                    item.cFileName[length - extension] = 0;
                    if (job->count == capacity) {
                        capacity = capacity ? capacity * 2 : 16;
                        void *names = realloc(job->names, capacity * sizeof *job->names);
                        if (!names) break;
                        job->names = names;
                    }
                    wcscpy(job->names[job->count++], item.cFileName);
                }
            } while (FindNextFileW(files, &item));
            FindClose(files);
        }
    }
}

void settings_custom_list(SettingsCustomPresets ui, const PresetJob *job) {
    SendMessageW(ui.list, CB_RESETCONTENT, 0, 0);
    for (size_t i = 0; i < job->count; i++)
        SendMessageW(ui.list, CB_ADDSTRING, 0, (LPARAM)job->names[i]);
    BOOL any = SendMessageW(ui.list, CB_GETCOUNT, 0, 0) > 0;
    if (!any) SendMessageW(ui.list, CB_ADDSTRING, 0, (LPARAM)L"No saved presets");
    SendMessageW(ui.list, CB_SETCURSEL, 0, 0);
    EnableWindow(ui.list, any);
    EnableWindow(ui.load, any);
}

BOOL settings_custom_confirm(SettingsCustomPresets ui, PresetDraft draft) {
    int season = draft.has_value[SETTING_SEASON]
        ? (int)draft.values[SETTING_SEASON] : (int)ui.draft->values[SETTING_SEASON].draft;
    int weather = draft.has_value[SETTING_WEATHER]
        ? (int)draft.values[SETTING_WEATHER] : (int)ui.draft->values[SETTING_WEATHER].draft;
    int adjusted = settings_season_weather(season, weather);
    int time_index = setting_index(L"time_of_day");
    double time = draft.has_value[time_index] ? draft.values[time_index] : ui.draft->values[time_index].draft;
    WCHAR message[512] = L"This preset updates your draft.";
    size_t used = wcslen(message);
    for (int page = 0; page < PAGE_COUNT; page++) {
        if (!(draft.pages & (1U << page))) continue;
        if (page == PAGE_STARS && time != TIME_NIGHT) continue;
        const WCHAR *label = page == PAGE_TREES && season != SEASON_WINTER ? L"Trees" : ui.pages[page];
        if (page == PAGE_WEATHER) {
            BOOL snow = draft.has_value[setting_index(L"snow_density")] ||
                draft.has_value[setting_index(L"snow_speed")] || draft.has_value[setting_index(L"snow_drift")];
            BOOL rain = draft.has_value[setting_index(L"rain_density")];
            if (season == SEASON_WINTER && snow) label = L"Snow";
            else if (season != SEASON_WINTER && rain) label = L"Rain";
            else continue;
        }
        int count = swprintf(message + used, ARRAYSIZE(message) - used, L"\r\n\u2022 %ls", label);
        if (count < 0 || (size_t)count >= ARRAYSIZE(message) - used) return FALSE;
        used += count;
    }
    const WCHAR *note = L"";
    if (draft.version == 1)
        note = L"\r\n\r\nYour season, weather, and time of day will stay as selected.";
    else if (adjusted != weather)
        note = adjusted == WEATHER_SNOW ? L"\r\n\r\nWinter uses Snow for precipitation."
                                       : L"\r\n\r\nThis season uses Rain for precipitation.";
    int count = swprintf(message + used, ARRAYSIZE(message) - used,
                         L"%ls\r\n\r\nSaved tuning takes effect when its scene effects are active."
                         L"\r\n\r\nUse these values in your draft?", note);
    if (count < 0 || (size_t)count >= ARRAYSIZE(message) - used) return FALSE;
    return MessageBoxW(ui.owner, message, L"Preview preset", MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) == IDYES;
}

static BOOL choose_file(SettingsCustomPresets ui, BOOL saving, WCHAR *path) {
    WCHAR directory[MAX_PATH] = L"";
    BOOL has_directory = preset_directory(ui.ini, directory);
    if (has_directory && saving && !CreateDirectoryW(directory, NULL) &&
        GetLastError() != ERROR_ALREADY_EXISTS) has_directory = FALSE;
    OPENFILENAMEW dialog = {
        .lStructSize = sizeof dialog,
        .hwndOwner = ui.owner,
        .lpstrFilter = L"AsciiWall presets (*.awpreset)\0*.awpreset\0",
        .lpstrFile = path,
        .nMaxFile = MAX_PATH,
        .lpstrInitialDir = has_directory ? directory : NULL,
        .lpstrTitle = saving ? L"Save a copy of this preset" : L"Open an AsciiWall preset",
        .Flags = OFN_EXPLORER | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST |
                 (saving ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST),
        .lpstrDefExt = s_preset_extension + 1,
    };
    return saving ? GetSaveFileNameW(&dialog) : GetOpenFileNameW(&dialog);
}

BOOL settings_custom_choose(SettingsCustomPresets ui, BOOL save, BOOL browse, WCHAR *path) {
    if (save) return choose_file(ui, TRUE, path);
    if (browse) {
        if (!choose_file(ui, FALSE, path)) return FALSE;
    } else {
        int selection = (int)SendMessageW(ui.list, CB_GETCURSEL, 0, 0);
        if (selection < 0 || !IsWindowEnabled(ui.list)) return FALSE;
        WCHAR name[MAX_PATH], directory[MAX_PATH];
        if (SendMessageW(ui.list, CB_GETLBTEXTLEN, selection, 0) >= ARRAYSIZE(name) ||
            SendMessageW(ui.list, CB_GETLBTEXT, selection, (LPARAM)name) < 0 ||
            !preset_directory(ui.ini, directory)) return FALSE;
        int length = swprintf(path, MAX_PATH, L"%ls\\%ls%ls", directory, name, s_preset_extension);
        if (length < 0 || (size_t)length >= MAX_PATH) return FALSE;
    }
    return TRUE;
}

void settings_custom_release(PresetJob *job) {
    if (!job || InterlockedDecrement(&job->references)) return;
    free(job->names);
    free(job);
}

DWORD WINAPI settings_custom_worker(void *context) {
    PresetJob *job = context;
    if (job->operation == PRESET_LIST) list_presets(job);
    else if (job->operation == PRESET_READ)
        job->success = settings_preset_read(job->path, &job->result);
    else job->success = settings_preset_write(job->path, &job->draft, job->choices);
    InterlockedExchange(&job->done, TRUE);
    PostMessageW(job->notify, WM_PRESET_READY, 0, 0);
    settings_custom_release(job);
    return 0;
}
