#define WIN32_LEAN_AND_MEAN
#include "settings_custom.h"
#include <commdlg.h>
#include <stdio.h>
#include <wchar.h>

static const WCHAR s_preset_extension[] = L".awpreset";

static BOOL preset_directory(const WCHAR *ini, WCHAR *path) {
    static const WCHAR folder[] = L"\\Presets";
    if (!settings_file_directory(ini, path) || wcslen(path) + ARRAYSIZE(folder) > MAX_PATH)
        return FALSE;
    wcscat(path, folder);
    return TRUE;
}

void settings_custom_reload(SettingsCustomPresets ui) {
    SendMessageW(ui.list, CB_RESETCONTENT, 0, 0);
    WCHAR path[MAX_PATH], pattern[MAX_PATH];
    if (preset_directory(ui.ini, path) &&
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
                    SendMessageW(ui.list, CB_ADDSTRING, 0, (LPARAM)item.cFileName);
                }
            } while (FindNextFileW(files, &item));
            FindClose(files);
        }
    }
    BOOL any = SendMessageW(ui.list, CB_GETCOUNT, 0, 0) > 0;
    if (!any) SendMessageW(ui.list, CB_ADDSTRING, 0, (LPARAM)L"No saved presets");
    SendMessageW(ui.list, CB_SETCURSEL, 0, 0);
    EnableWindow(ui.list, any);
    EnableWindow(ui.load, any);
}

static BOOL confirm_preset(SettingsCustomPresets ui, const WCHAR *path, PresetDraft *result) {
    PresetDraft draft;
    if (!settings_preset_read(path, &draft)) {
        MessageBoxW(ui.owner, L"This file is not a valid AsciiWall preset.", L"Open preset", MB_OK | MB_ICONWARNING);
        return FALSE;
    }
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
    if (MessageBoxW(ui.owner, message, L"Preview preset", MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) != IDYES)
        return FALSE;
    *result = draft;
    return TRUE;
}

static BOOL choose_file(SettingsCustomPresets ui, BOOL saving, WCHAR *path) {
    WCHAR directory[MAX_PATH] = L"";
    BOOL has_directory = preset_directory(ui.ini, directory);
    if (has_directory && saving) CreateDirectoryW(directory, NULL);
    DWORD attrs = has_directory ? GetFileAttributesW(directory) : INVALID_FILE_ATTRIBUTES;
    OPENFILENAMEW dialog = {
        .lStructSize = sizeof dialog,
        .hwndOwner = ui.owner,
        .lpstrFilter = L"AsciiWall presets (*.awpreset)\0*.awpreset\0",
        .lpstrFile = path,
        .nMaxFile = MAX_PATH,
        .lpstrInitialDir = attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY) ? directory : NULL,
        .lpstrTitle = saving ? L"Save a copy of this preset" : L"Open an AsciiWall preset",
        .Flags = OFN_EXPLORER | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST |
                 (saving ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST),
        .lpstrDefExt = s_preset_extension + 1,
    };
    return saving ? GetSaveFileNameW(&dialog) : GetOpenFileNameW(&dialog);
}

BOOL settings_custom_save(SettingsCustomPresets ui, SettingsChoices choices) {
    WCHAR path[MAX_PATH] = L"";
    if (!choose_file(ui, TRUE, path)) return FALSE;
    if (!settings_preset_write(path, ui.draft, choices)) {
        MessageBoxW(ui.owner, L"Could not save the preset.", L"Save preset", MB_OK | MB_ICONERROR);
        return FALSE;
    }
    settings_custom_reload(ui);
    return TRUE;
}

BOOL settings_custom_open(SettingsCustomPresets ui, BOOL browse, PresetDraft *result) {
    WCHAR path[MAX_PATH] = L"";
    if (browse) {
        if (!choose_file(ui, FALSE, path)) return FALSE;
    } else {
        int selection = (int)SendMessageW(ui.list, CB_GETCURSEL, 0, 0);
        if (selection < 0 || !IsWindowEnabled(ui.list)) return FALSE;
        WCHAR name[MAX_PATH], directory[MAX_PATH];
        if (SendMessageW(ui.list, CB_GETLBTEXTLEN, selection, 0) >= ARRAYSIZE(name) ||
            SendMessageW(ui.list, CB_GETLBTEXT, selection, (LPARAM)name) < 0 ||
            !preset_directory(ui.ini, directory)) return FALSE;
        int length = swprintf(path, ARRAYSIZE(path), L"%ls\\%ls%ls", directory, name, s_preset_extension);
        if (length < 0 || (size_t)length >= ARRAYSIZE(path)) return FALSE;
    }
    return confirm_preset(ui, path, result);
}
