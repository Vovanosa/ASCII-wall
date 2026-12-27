#define WIN32_LEAN_AND_MEAN
#include "live_weather.h"
#include "../settings/settings_data.h"
#include <winhttp.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <wchar.h>

enum { RESPONSE_LIMIT = 65536, TOKEN_LIMIT = 768, CACHE_VERSION = 1 };
static const WCHAR section[] = L"live_conditions";

typedef struct {
    const char *start, *end;
    int next;
} JsonToken;

typedef struct {
    const char *cursor, *end;
    int count;
    JsonToken tokens[TOKEN_LIMIT];
} Json;

static void skip_space(Json *json) {
    while (json->cursor < json->end && strchr(" \r\n\t", *json->cursor)) json->cursor++;
}

static BOOL parse_value(Json *json, int depth) {
    skip_space(json);
    if (depth > 16 || json->count == TOKEN_LIMIT || json->cursor == json->end) return FALSE;
    JsonToken *token = &json->tokens[json->count++];
    token->start = json->cursor;
    char first = *json->cursor++;
    if (first == '{' || first == '[') {
        char close = first == '{' ? '}' : ']';
        skip_space(json);
        if (json->cursor == json->end) return FALSE;
        if (*json->cursor != close) {
            for (;;) {
                if (first == '{') {
                    if (*json->cursor != '"' || !parse_value(json, depth + 1)) return FALSE;
                    skip_space(json);
                    if (json->cursor == json->end || *json->cursor++ != ':') return FALSE;
                }
                if (!parse_value(json, depth + 1)) return FALSE;
                skip_space(json);
                if (json->cursor == json->end) return FALSE;
                if (*json->cursor == close) break;
                if (*json->cursor++ != ',') return FALSE;
                skip_space(json);
                if (json->cursor == json->end) return FALSE;
            }
        }
        json->cursor++;
    } else if (first == '"') {
        while (json->cursor < json->end && *json->cursor != '"') {
            if ((unsigned char)*json->cursor < 32) return FALSE;
            if (*json->cursor++ == '\\') {
                if (json->cursor == json->end) return FALSE;
                json->cursor++;
            }
        }
        if (json->cursor == json->end) return FALSE;
        json->cursor++;
    } else {
        while (json->cursor < json->end && !strchr(",]} \t\r\n", *json->cursor)) json->cursor++;
    }
    token->end = json->cursor;
    token->next = json->count;
    return TRUE;
}

static int member(const Json *json, int object, const char *key) {
    if (object < 0 || *json->tokens[object].start != '{') return -1;
    size_t length = strlen(key);
    for (int i = object + 1; i < json->tokens[object].next;) {
        const JsonToken *name = &json->tokens[i];
        if (name->end - name->start == (ptrdiff_t)length + 2 &&
            !memcmp(name->start + 1, key, length)) return i + 1;
        i = json->tokens[i + 1].next;
    }
    return -1;
}

static double number(const Json *json, int index, double fallback) {
    if (index < 0) return fallback;
    const JsonToken *token = &json->tokens[index];
    char *end;
    double value = strtod(token->start, &end);
    return end != token->start && end == token->end && isfinite(value) ? value : fallback;
}

static BOOL string(const Json *json, int index, WCHAR *out, int cap) {
    *out = 0;
    if (index < 0 || *json->tokens[index].start != '"') return FALSE;
    const char *begin = json->tokens[index].start + 1, *end = json->tokens[index].end - 1;
    int used = 0;
    while (begin < end) {
        if (*begin == '\\') {
            begin++;
            if (end - begin < 5 || *begin++ != 'u' || used == cap - 1) return FALSE;
            unsigned code = 0;
            for (int i = 0; i < 4; i++) {
                char ch = *begin++;
                if (ch >= '0' && ch <= '9') code = code * 16 + ch - '0';
                else if (ch >= 'a' && ch <= 'f') code = code * 16 + ch - 'a' + 10;
                else if (ch >= 'A' && ch <= 'F') code = code * 16 + ch - 'A' + 10;
                else return FALSE;
            }
            if (code < 32) return FALSE;
            out[used++] = (WCHAR)code;
        } else {
            const char *stop = memchr(begin, '\\', end - begin);
            if (!stop) stop = end;
            int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, begin, (int)(stop - begin),
                                             out + used, cap - used - 1);
            if (!count) return FALSE;
            used += count;
            begin = stop;
        }
        out[used] = 0;
    }
    return used > 0;
}

static BOOL request_json(const WCHAR *host, const WCHAR *path, Json *json, char *response) {
    HINTERNET session = WinHttpOpen(L"AsciiWall", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                    WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) return FALSE;
    WinHttpSetTimeouts(session, 4000, 4000, 4000, 5000);
    HINTERNET connection = WinHttpConnect(session, host, INTERNET_DEFAULT_HTTPS_PORT, 0);
    HINTERNET request = connection ? WinHttpOpenRequest(connection, L"GET", path, NULL,
                                  WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : NULL;
    BOOL ok = FALSE;
    DWORD status = 0, size = sizeof status;
    DWORD disabled = WINHTTP_DISABLE_REDIRECTS;
    if (request && WinHttpSetOption(request, WINHTTP_OPTION_DISABLE_FEATURE, &disabled, sizeof disabled)
        && WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                                     WINHTTP_NO_REQUEST_DATA, 0, 0, 0)
        && WinHttpReceiveResponse(request, NULL)
        && WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX)
        && status == 200) {
        DWORD total = 0, received;
        while (total < RESPONSE_LIMIT &&
               WinHttpReadData(request, response + total, RESPONSE_LIMIT - total, &received)) {
            if (!received) {
                response[total] = 0;
                json->cursor = response;
                json->end = response + total;
                ok = parse_value(json, 0);
                skip_space(json);
                ok = ok && json->cursor == json->end;
                break;
            }
            total += received;
        }
    }
    if (request) WinHttpCloseHandle(request);
    if (connection) WinHttpCloseHandle(connection);
    WinHttpCloseHandle(session);
    return ok;
}

static BOOL city_coordinates(const LiveCity *city) {
    return city->id > 0 && city->latitude >= -90 && city->latitude <= 90
        && city->longitude >= -180 && city->longitude <= 180;
}

int live_city_search(const WCHAR *query, LiveCity results[LIVE_CITY_LIMIT]) {
    char utf8[384];
    if (!WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, query, -1,
                             utf8, sizeof utf8, NULL, NULL)) return -1;
    WCHAR path[1280] = L"/v1/search?count=8&name=";
    WCHAR *p = path + wcslen(path);
    static const WCHAR hex[] = L"0123456789ABCDEF";
    for (const unsigned char *ch = (const unsigned char *)utf8; *ch; ch++) {
        *p++ = L'%';
        *p++ = hex[*ch >> 4];
        *p++ = hex[*ch & 15];
    }
    *p = 0;
    Json json = {0};
    char response[RESPONSE_LIMIT + 1];
    if (!request_json(L"geocoding-api.open-meteo.com", path, &json, response)) return -1;
    int array = member(&json, 0, "results");
    if (array < 0 || *json.tokens[array].start != '[') return 0;
    int count = 0;
    for (int i = array + 1; i < json.tokens[array].next && count < LIVE_CITY_LIMIT; i = json.tokens[i].next) {
        LiveCity city = {0};
        double id = number(&json, member(&json, i, "id"), 0);
        if (id < 1 || id > INT_MAX) continue;
        city.id = (int)id;
        city.latitude = number(&json, member(&json, i, "latitude"), NAN);
        city.longitude = number(&json, member(&json, i, "longitude"), NAN);
        WCHAR name[80], region[48] = L"", country[24] = L"";
        if (!city_coordinates(&city) || !string(&json, member(&json, i, "name"), name, ARRAYSIZE(name))
            || !string(&json, member(&json, i, "timezone"), city.timezone, ARRAYSIZE(city.timezone))) continue;
        string(&json, member(&json, i, "admin1"), region, ARRAYSIZE(region));
        string(&json, member(&json, i, "country_code"), country, ARRAYSIZE(country));
        swprintf(city.name, ARRAYSIZE(city.name), L"%ls%ls%ls%ls%ls",
                 name, region[0] ? L", " : L"", region, country[0] ? L", " : L"", country);
        results[count++] = city;
    }
    return count;
}

static void solar_times(const Json *json, int daily, const char *key, int64_t times[2]) {
    int array = member(json, daily, key);
    if (array < 0 || *json->tokens[array].start != '[') return;
    int entry = array + 1;
    for (int i = 0; i < 2 && entry < json->tokens[array].next; i++, entry = json->tokens[entry].next) {
        double time = number(json, entry, 0);
        if (time > 0 && time < 4102444800.0) times[i] = (int64_t)time;
    }
}

BOOL live_weather_fetch(const LiveCity *city, LiveWeatherSnapshot *snapshot) {
    if (!city_coordinates(city)) return FALSE;
    WCHAR path[512];
    swprintf(path, ARRAYSIZE(path),
             L"/v1/forecast?latitude=%.5f&longitude=%.5f&timezone=auto&timeformat=unixtime&forecast_days=2"
             L"&daily=sunrise,sunset&current=weather_code,is_day,precipitation,cloud_cover,wind_speed_10m,wind_direction_10m",
             city->latitude, city->longitude);
    Json json = {0};
    char response[RESPONSE_LIMIT + 1];
    if (!request_json(L"api.open-meteo.com", path, &json, response)) return FALSE;
    int current = member(&json, 0, "current"), daily = member(&json, 0, "daily");
    double offset = number(&json, member(&json, 0, "utc_offset_seconds"), NAN);
    if (!isfinite(offset) || fabs(offset) > 86400 || current < 0) return FALSE;
    *snapshot = (LiveWeatherSnapshot){ .city_id = city->id, .utc_offset = (int)offset,
                                     .fetched = time(NULL), .code = -1, .is_day = -1 };
    double code = number(&json, member(&json, current, "weather_code"), -1);
    if (code >= 0 && code <= 99) snapshot->code = (int)code;
    double day = number(&json, member(&json, current, "is_day"), -1);
    if (day == 0 || day == 1) snapshot->is_day = (int)day;
    snapshot->precipitation = number(&json, member(&json, current, "precipitation"), -1);
    snapshot->cloud_cover = number(&json, member(&json, current, "cloud_cover"), -1);
    snapshot->wind_speed = number(&json, member(&json, current, "wind_speed_10m"), -1);
    snapshot->wind_direction = number(&json, member(&json, current, "wind_direction_10m"), -1);
    solar_times(&json, daily, "sunrise", snapshot->sunrise);
    solar_times(&json, daily, "sunset", snapshot->sunset);
    return TRUE;
}

static double ini_number(const WCHAR *ini, const WCHAR *key) {
    WCHAR value[40], *end;
    GetPrivateProfileStringW(section, key, L"", value, ARRAYSIZE(value), ini);
    double number = wcstod(value, &end);
    return end != value && !*end ? number : NAN;
}

static void read_city_name(const WCHAR *ini, LiveCity *city) {
    WCHAR encoded[ARRAYSIZE(city->name) * 4];
    DWORD length = GetPrivateProfileStringW(section, L"city_utf16", L"", encoded, ARRAYSIZE(encoded), ini);
    if (length % 4) return;
    for (DWORD i = 0; i < length; i += 4) {
        WCHAR digits[] = { encoded[i], encoded[i + 1], encoded[i + 2], encoded[i + 3], 0 };
        WCHAR *end;
        unsigned long value = wcstoul(digits, &end, 16);
        if (end != digits + 4 || value < 32 || value > 0xffff) { city->name[0] = 0; return; }
        city->name[i / 4] = (WCHAR)value;
    }
}

LiveWeatherConfig live_weather_read(const WCHAR *ini) {
    LiveWeatherConfig config = {0};
    config.follow = GetPrivateProfileIntW(section, L"follow", 0, ini) & LIVE_ALL;
    config.enabled = GetPrivateProfileIntW(section, L"enabled", config.follow != 0, ini) != 0;
    config.city.id = GetPrivateProfileIntW(section, L"city_id", 0, ini);
    if (config.city.id <= 0) { config.city.id = 0; return config; }
    config.city.latitude = ini_number(ini, L"latitude");
    config.city.longitude = ini_number(ini, L"longitude");
    read_city_name(ini, &config.city);
    GetPrivateProfileStringW(section, L"timezone", L"", config.city.timezone, ARRAYSIZE(config.city.timezone), ini);
    if (!city_coordinates(&config.city) || !config.city.name[0]) config.city = (LiveCity){0};
    return config;
}

BOOL live_weather_same(const LiveWeatherConfig *a, const LiveWeatherConfig *b) {
    return a->enabled == b->enabled && a->follow == b->follow && a->city.id == b->city.id
        && a->city.latitude == b->city.latitude && a->city.longitude == b->city.longitude
        && !wcscmp(a->city.name, b->city.name) && !wcscmp(a->city.timezone, b->city.timezone);
}

LiveWeatherConfig live_weather_scene_config(const WCHAR *ini, const WCHAR *profile,
                                           LiveWeatherConfig shared) {
    if (profile && *profile) {
        shared.enabled = GetPrivateProfileIntW(profile, L"live_enabled", shared.enabled, ini) != 0;
        shared.follow = GetPrivateProfileIntW(profile, L"live_follow", shared.follow, ini) & LIVE_ALL;
    }
    return shared;
}

BOOL live_weather_write(const WCHAR *ini, const LiveWeatherConfig *config) {
    WCHAR follow[16], id[16], lat[40], lon[40];
    // settings.ini can be ANSI. Represent the display name losslessly in that file.
    WCHAR city_name[ARRAYSIZE(config->city.name) * 4] = L"";
    for (size_t i = 0; config->city.name[i]; i++)
        swprintf(city_name + i * 4, 5, L"%04x", (unsigned)config->city.name[i]);
    swprintf(follow, ARRAYSIZE(follow), L"%u", config->follow);
    swprintf(id, ARRAYSIZE(id), L"%d", config->city.id);
    swprintf(lat, ARRAYSIZE(lat), L"%.8f", config->city.latitude);
    swprintf(lon, ARRAYSIZE(lon), L"%.8f", config->city.longitude);
    return WritePrivateProfileStringW(section, L"enabled", config->enabled ? L"1" : L"0", ini)
        && WritePrivateProfileStringW(section, L"follow", follow, ini)
        && WritePrivateProfileStringW(section, L"city_id", id, ini)
        && WritePrivateProfileStringW(section, L"latitude", lat, ini)
        && WritePrivateProfileStringW(section, L"longitude", lon, ini)
        && WritePrivateProfileStringW(section, L"city_utf16", city_name, ini)
        && WritePrivateProfileStringW(section, L"timezone", config->city.timezone, ini);
}

typedef struct {
    DWORD version;
    LiveWeatherSnapshot snapshot;
} WeatherCache;

static BOOL cache_path(const WCHAR *ini, WCHAR path[MAX_PATH]) {
    const WCHAR *separator = wcsrchr(ini, L'\\');
    if (!separator || separator - ini + ARRAYSIZE(L"\\weather.cache") > MAX_PATH) return FALSE;
    wmemcpy(path, ini, separator - ini);
    wcscpy(path + (separator - ini), L"\\weather.cache");
    return TRUE;
}

BOOL live_weather_read_cache(const WCHAR *ini, int city_id, LiveWeatherSnapshot *snapshot) {
    WCHAR path[MAX_PATH];
    if (!city_id || !cache_path(ini, path)) return FALSE;
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) return FALSE;
    WeatherCache cache;
    DWORD read;
    BOOL ok = ReadFile(file, &cache, sizeof cache, &read, NULL) && read == sizeof cache
        && cache.version == CACHE_VERSION && cache.snapshot.city_id == city_id;
    CloseHandle(file);
    if (ok) *snapshot = cache.snapshot;
    return ok;
}

BOOL live_weather_write_cache(const WCHAR *ini, const LiveWeatherSnapshot *snapshot) {
    return live_weather_publish_cache(ini, snapshot, NULL, 0);
}

BOOL live_weather_publish_cache(const WCHAR *ini, const LiveWeatherSnapshot *snapshot,
                                volatile LONG *revision, LONG expected) {
    WCHAR path[MAX_PATH], dir[MAX_PATH], temp[MAX_PATH];
    if (!cache_path(ini, path) || !settings_file_directory(ini, dir)
        || !GetTempFileNameW(dir, L"aww", 0, temp)) return FALSE;
    HANDLE file = CreateFileW(temp, GENERIC_WRITE, 0, NULL, TRUNCATE_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) { DeleteFileW(temp); return FALSE; }
    WeatherCache cache = { .version = CACHE_VERSION, .snapshot = *snapshot };
    DWORD written;
    BOOL ok = WriteFile(file, &cache, sizeof cache, &written, NULL) && written == sizeof cache;
    CloseHandle(file);
    if (ok && revision) ok = InterlockedCompareExchange(revision, 0, 0) == expected;
    if (ok) ok = MoveFileExW(temp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    if (!ok) DeleteFileW(temp);
    return ok;
}

LiveSceneValues live_weather_resolve(const LiveWeatherConfig *config,
                                     const LiveWeatherSnapshot *snapshot, int64_t now) {
    LiveSceneValues values = {0};
    if (!live_weather_active(config) || snapshot->city_id != config->city.id
        || snapshot->fetched <= 0 || now < snapshot->fetched || now - snapshot->fetched >= 21600
        || snapshot->utc_offset < -86400 || snapshot->utc_offset > 86400)
        return values;
    if ((config->follow & LIVE_WEATHER) && snapshot->code >= 0) {
        values.follow |= LIVE_WEATHER;
        values.weather = snapshot->code >= 51 || snapshot->precipitation > 0 ? WEATHER_RAIN : WEATHER_CLEAR;
        values.density = min(5, max(0.35, 0.6 + 1.8 * snapshot->precipitation));
    }
    if ((config->follow & LIVE_CLOUDS) && snapshot->cloud_cover >= 0 && snapshot->cloud_cover <= 100) {
        values.follow |= LIVE_CLOUDS;
        values.cloud_coverage = round(snapshot->cloud_cover / 10) / 10;
    }
    if ((config->follow & LIVE_WIND) && snapshot->wind_speed >= 0 &&
        snapshot->wind_direction >= 0 && snapshot->wind_direction <= 360) {
        values.follow |= LIVE_WIND;
        double horizontal = -sin(snapshot->wind_direction * 0.017453292519943295);
        values.wind = round(horizontal * min(20, snapshot->wind_speed * 0.45));
    }
    if (config->follow & LIVE_SEASON) {
        time_t local = (time_t)(now + snapshot->utc_offset);
        struct tm *date = gmtime(&local);
        if (date) {
            values.follow |= LIVE_SEASON;
            values.season = ((date->tm_mon + 1) / 3 + (config->city.latitude < 0 ? 2 : 0)) % 4;
        }
    }
    if (config->follow & LIVE_TIME) {
        int day = snapshot->is_day;
        int64_t local_day = (now + snapshot->utc_offset) / 86400;
        for (int i = 0; i < 2; i++) {
            int64_t sunrise = snapshot->sunrise[i], sunset = snapshot->sunset[i];
            if (sunrise <= 0 || sunset <= sunrise) continue;
            if (now >= sunset - 1800 && now < sunset + 1800) { day = TIME_SUNSET; break; }
            if ((sunrise + snapshot->utc_offset) / 86400 != local_day) continue;
            day = now >= sunrise && now < sunset ? TIME_DAY : TIME_NIGHT;
            break;
        }
        if (day >= 0) {
            values.follow |= LIVE_TIME;
            values.time_of_day = day;
        }
    }
    return values;
}
