#define WIN32_LEAN_AND_MEAN
#include "settings_preset.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

static const WCHAR s_preset_header[] = L"AsciiWall preset 2";

BOOL settings_preset_read(const WCHAR *path, PresetDraft *draft) {
    char bytes[8192];
    WCHAR contents[ARRAYSIZE(bytes)];
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE) return FALSE;
    LARGE_INTEGER size;
    DWORD length = 0;
    BOOL read = GetFileSizeEx(file, &size) && size.QuadPart > 0 && size.QuadPart < sizeof bytes
        && ReadFile(file, bytes, (DWORD)size.QuadPart, &length, NULL) && length == size.QuadPart;
    CloseHandle(file);
    if (!read || memchr(bytes, 0, length)) return FALSE;
    int wide = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes, length, contents, ARRAYSIZE(contents) - 1);
    if (!wide) return FALSE;
    contents[wide] = 0;
    *draft = (PresetDraft){ .lights = -1, .permanent = -1 };
    for (WCHAR *line = contents; line; ) {
        WCHAR *next = wcschr(line, L'\n');
        if (next) *next++ = 0;
        WCHAR *end = line + wcslen(line);
        if (end > line && end[-1] == L'\r') end[-1] = 0;
        if (!draft->version) {
            if (*line == 0xfeff) line++;
            if (!wcscmp(line, s_preset_header)) draft->version = 2;
            else if (!wcscmp(line, L"AsciiWall preset 1")) draft->version = 1;
            else return FALSE;
        } else if (*line) {
            WCHAR *value = wcschr(line, L'=');
            if (!value) return FALSE;
            *value++ = 0;
            int index = setting_index(line);
            if (index >= 0) {
                const SettingDefinition *c = &settings_definitions[index];
                WCHAR *tail;
                double number = wcstod(value, &tail);
                if (draft->has_value[index] || wcscmp(c->section, L"scene")
                    || (draft->version == 1 && (c->page == PAGE_LOOK || !wcscmp(c->key, L"rain_density")
                                               || !wcscmp(c->key, L"cloud_size")))
                    || value == tail || *tail || !isfinite(number) || number < c->min || number > c->max
                    || (c->decimals == 0 && number != floor(number)))
                    return FALSE;
                draft->has_value[index] = TRUE;
                draft->values[index] = number;
                draft->pages |= 1U << c->page;
            } else if (!wcscmp(line, L"size")) {
                if (draft->size || value[0] < L'1' || value[0] > L'3' || value[1]) return FALSE;
                draft->size = value[0] - L'0';
                draft->pages |= (1U << PAGE_SIZE) | (1U << PAGE_FIRE) | (1U << PAGE_TREES);
            } else {
                int *flag;
                int page;
                if (!wcscmp(line, L"tree_lights")) { flag = &draft->lights; page = PAGE_TREES; }
                else if (!wcscmp(line, L"ground_trace_permanent")) { flag = &draft->permanent; page = PAGE_INTERACTION; }
                else return FALSE;
                if (*flag >= 0 || (value[0] != L'0' && value[0] != L'1') || value[1]) return FALSE;
                *flag = value[0] - L'0';
                draft->pages |= 1U << page;
            }
        }
        line = next;
    }
    return draft->version && draft->pages;
}

BOOL settings_preset_write(const WCHAR *path, const SettingsDraft *draft, SettingsChoices choices) {
    WCHAR directory[MAX_PATH], temporary[MAX_PATH];
    if (!settings_file_directory(path, directory) || !GetTempFileNameW(directory, L"awp", 0, temporary))
        return FALSE;
    FILE *file = _wfopen(temporary, L"wb");
    BOOL written = FALSE;
    if (file) {
        fprintf(file, "%ls\nsize=%d\ntree_lights=%d\nground_trace_permanent=%d\n",
                s_preset_header, choices.size,
                choices.lights && draft->values[SETTING_SEASON].draft == SEASON_WINTER,
                choices.permanent_trails);
        for (int i = 0; i < SETTING_COUNT; i++) {
            const SettingDefinition *c = &settings_definitions[i];
            if (wcscmp(c->section, L"scene")) continue;
            WCHAR value[32];
            setting_format(c, draft->values[i].draft, value, ARRAYSIZE(value));
            fprintf(file, "%ls=%ls\n", c->key, value);
        }
        written = !ferror(file);
        written = fclose(file) == 0 && written;
    }
    if (written && MoveFileExW(temporary, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        return TRUE;
    DeleteFileW(temporary);
    return FALSE;
}
