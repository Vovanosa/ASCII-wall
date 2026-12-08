#define WIN32_LEAN_AND_MEAN
#include "weather_data.h"
#include "puff.h"
#include "../host/windows_paths.h"
#include <locale.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <winhttp.h>

enum { GRID_POINTS = WEATHER_LONGITUDES * WEATHER_LATITUDES, RESPONSE_LIMIT = 256 * 1024 };
static const uint64_t hour_ticks = 36000000000ULL;
static const uint64_t minute_ticks = 600000000ULL;
static const char grid_magic[] = "AsciiWall GFS temperature 1";
static const char observations_magic[] = "AsciiWall METAR 2";
static const char directions_magic[] = "AsciiWall GFS directions 1";
static const WCHAR *const grid_names[WEATHER_GRID_COUNT] = {
    L"world-temperature.cache", L"world-wind.cache"
};
static const char *grid_header(WeatherLayer layer) {
    return layer == WEATHER_TEMPERATURE ? grid_magic : "AsciiWall GFS wind 1";
}

typedef struct {
    const char *key;
    unsigned category, parameter, level, height;
    double offset, scale, minimum, maximum;
} WeatherField;

static const WeatherField temperature_field = { ":TMP:2 m above ground:", 0, 0, 103, 2, -273.15, 100, 100, 400 };
static const WeatherField east_field = { ":UGRD:10 m above ground:", 2, 2, 103, 10, 0, 100, -150, 150 };
static const WeatherField north_field = { ":VGRD:10 m above ground:", 2, 3, 103, 10, 0, 100, -150, 150 };

static uint32_t big32(const unsigned char *p) {
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static int32_t signed_magnitude(uint32_t value, unsigned bits) {
    uint32_t sign = 1u << (bits - 1);
    return value & sign ? -(int32_t)(value ^ sign) : (int32_t)value;
}

typedef struct {
    const unsigned char *data;
    size_t cursor, end;
    BOOL failed;
} BitReader;

static uint32_t read_bits(BitReader *reader, unsigned bits) {
    if (bits > 32 || bits > reader->end - reader->cursor) {
        reader->failed = TRUE;
        return 0;
    }
    uint32_t value = 0;
    for (unsigned i = 0; i < bits; i++, reader->cursor++)
        value = (value << 1) | ((reader->data[reader->cursor / 8] >> (7 - reader->cursor % 8)) & 1);
    return value;
}

static unsigned padded_bits(unsigned groups, unsigned width) {
    return (groups * width + 7) & ~7u;
}

/* NOAA GFS uses GRIB2 template 5.3 (complex packing with spatial differencing).
   The arrays of references, widths and lengths start on separate byte boundaries. */
static BOOL unpack_field(WeatherGrid *grid, const unsigned char *packing, const WeatherField *kind,
                         const unsigned char *data, size_t length) {
    unsigned order = packing[47], extra_bytes = packing[48];
    unsigned groups = big32(packing + 31), reference_bits = packing[19];
    unsigned width_bits = packing[36], length_bits = packing[46];
    if (packing[21] != 1 || packing[22] != 0 || !groups || groups > GRID_POINTS ||
        order < 1 || order > 2 || !extra_bytes || extra_bytes > 4 ||
        reference_bits > 31 || width_bits > 31 || length_bits > 31) return FALSE;

    size_t end = length * 8, start = (order + 1) * extra_bytes * 8;
    size_t widths = start + padded_bits(groups, reference_bits);
    size_t lengths = widths + padded_bits(groups, width_bits);
    size_t values = lengths + padded_bits(groups, length_bits);
    if (values > end) return FALSE;
    BitReader descriptors = { data, 0, start, FALSE };
    uint32_t initial[2];
    for (unsigned i = 0; i < order; i++) initial[i] = read_bits(&descriptors, extra_bytes * 8);
    int32_t minimum = signed_magnitude(read_bits(&descriptors, extra_bytes * 8), extra_bytes * 8);
    BitReader references = { data, start, widths, FALSE };
    BitReader group_widths = { data, widths, lengths, FALSE };
    BitReader group_lengths = { data, lengths, values, FALSE };
    BitReader packed = { data, values, end, FALSE };

    uint32_t reference_word = big32(packing + 11);
    float reference;
    memcpy(&reference, &reference_word, sizeof reference);
    int binary_scale = signed_magnitude((packing[15] << 8) | packing[16], 16);
    int decimal_scale = signed_magnitude((packing[17] << 8) | packing[18], 16);
    if (!isfinite(reference) || abs(binary_scale) > 31 || abs(decimal_scale) > 9) return FALSE;
    double multiplier = ldexp(1.0, binary_scale), divisor = pow(10.0, decimal_scale);
    unsigned count = 0;
    int64_t previous = 0, before_previous = 0;
    for (unsigned group = 0; group < groups; group++) {
        uint32_t group_reference = read_bits(&references, reference_bits);
        unsigned width = packing[35] + read_bits(&group_widths, width_bits);
        uint64_t group_length = big32(packing + 37) +
            (uint64_t)packing[41] * read_bits(&group_lengths, length_bits);
        if (group + 1 == groups) group_length = big32(packing + 42);
        if (width > 31 || group_length > GRID_POINTS - count ||
            width * group_length > packed.end - packed.cursor) return FALSE;
        for (unsigned i = 0; i < group_length; i++, count++) {
            int64_t value = (int64_t)group_reference + read_bits(&packed, width);
            if (count < order) value = initial[count];
            else value += minimum + (order == 2 ? 2 * previous - before_previous : previous);
            if (value < 0 || value > INT32_MAX) return FALSE;
            before_previous = previous;
            previous = value;
            double raw = (reference + value * multiplier) / divisor;
            if (raw < kind->minimum || raw > kind->maximum) return FALSE;
            grid->values[count / WEATHER_LONGITUDES][count % WEATHER_LONGITUDES] =
                (int16_t)min(INT16_MAX, lround((raw + kind->offset) * kind->scale));
        }
    }
    return count == GRID_POINTS;
}

static BOOL decode_field(WeatherGrid *grid, const unsigned char *file, size_t length,
                         uint64_t cycle, unsigned forecast_hour, const WeatherField *kind) {
    if (length < 20 || memcmp(file, "GRIB", 4) || file[6] || file[7] != 2 ||
        big32(file + 8) || big32(file + 12) != length || memcmp(file + length - 4, "7777", 4))
        return FALSE;

    const unsigned char *sections[8] = {0};
    size_t sizes[8] = {0};
    for (size_t cursor = 16; cursor < length - 4;) {
        size_t remaining = length - 4 - cursor;
        if (remaining < 5) return FALSE;
        const unsigned char *section = file + cursor;
        size_t size = big32(section);
        unsigned number = section[4];
        if (size < 5 || size > remaining || !number || number > 7 || sections[number]) return FALSE;
        sections[number] = section;
        sizes[number] = size;
        cursor += size;
    }
    if (sizes[1] != 21 || sizes[3] != 72 || sizes[4] != 34 || sizes[5] != 49 ||
        sizes[6] != 6 || sizes[7] < 5 || sections[6][5] != 255) return FALSE;

    const unsigned char *id = sections[1], *layout = sections[3], *field = sections[4], *packing = sections[5];
    FILETIME stamp = { (DWORD)cycle, (DWORD)(cycle >> 32) };
    SYSTEMTIME utc;
    if (!FileTimeToSystemTime(&stamp, &utc) || ((id[12] << 8) | id[13]) != utc.wYear ||
        id[14] != utc.wMonth || id[15] != utc.wDay || id[16] != utc.wHour || id[17] || id[18])
        return FALSE;
    if (layout[12] || layout[13] || big32(layout + 6) != GRID_POINTS ||
        big32(layout + 30) != WEATHER_LONGITUDES || big32(layout + 34) != WEATHER_LATITUDES ||
        big32(layout + 38) || big32(layout + 46) != 90000000 || big32(layout + 50) ||
        big32(layout + 55) != 0x855d4a80 || big32(layout + 59) != 359000000 ||
        big32(layout + 63) != 1000000 || big32(layout + 67) != 1000000 || layout[71])
        return FALSE;
    if (field[7] || field[8] || field[9] != kind->category || field[10] != kind->parameter || field[17] != 1 ||
        big32(field + 18) != forecast_hour ||
        field[22] != kind->level || (kind->level == 103 && (field[23] || big32(field + 24) != kind->height)) ||
        packing[9] || packing[10] != 3 || big32(packing + 5) != GRID_POINTS)
        return FALSE;
    if (!unpack_field(grid, packing, kind, sections[7] + 5, sizes[7] - 5)) return FALSE;
    grid->valid_time = cycle + forecast_hour * hour_ticks;
    return TRUE;
}

static DWORD download(HINTERNET connection, const WCHAR *path, const WCHAR *range,
                      unsigned char *data, size_t limit, size_t *length) {
    HINTERNET request = WinHttpOpenRequest(connection, L"GET", path, NULL,
                                         WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (!request) return 0;
    DWORD status = 0, size = sizeof status;
    DWORD disabled = WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_REDIRECTS;
    if (WinHttpSetOption(request, WINHTTP_OPTION_DISABLE_FEATURE, &disabled, sizeof disabled) &&
        WinHttpSendRequest(request, range, range ? (DWORD)-1 : 0, NULL, 0, 0, 0) &&
        WinHttpReceiveResponse(request, NULL) &&
        WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                            NULL, &status, &size, NULL) && status == (range ? 206 : 200)) {
        *length = 0;
        while (*length < limit) {
            DWORD got;
            if (!WinHttpReadData(request, data + *length, (DWORD)(limit - *length), &got)) {
                status = 0;
                break;
            }
            if (!got) break;
            *length += got;
        }
        if (*length == limit) status = 0;
    }
    WinHttpCloseHandle(request);
    return status;
}

static BOOL field_range(const char *index, const WeatherField *kind, WCHAR range[96]) {
    const char *field = strstr(index, kind->key);
    if (!field) return FALSE;
    const char *line = field;
    while (line > index && line[-1] != '\n') line--;
    const char *end = strchr(field, '\n');
    if (!end) return FALSE;
    const char *offset = strchr(line, ':');
    const char *next_offset = strchr(end + 1, ':');
    const char *next_end = strchr(end + 1, '\n');
    if (!offset || offset >= field || !next_offset || (next_end && next_end < next_offset)) return FALSE;
    char *after;
    uint64_t first = strtoull(offset + 1, &after, 10);
    if (after == offset + 1 || *after != ':') return FALSE;
    uint64_t next = strtoull(next_offset + 1, &after, 10);
    if (after == next_offset + 1 || *after != ':' || next <= first || next - first >= RESPONSE_LIMIT) return FALSE;
    return swprintf(range, 96, L"Range: bytes=%llu-%llu", first, next - 1) > 0;
}

uint64_t weather_now(void) {
    FILETIME now;
    GetSystemTimeAsFileTime(&now);
    return (uint64_t)now.dwHighDateTime << 32 | now.dwLowDateTime;
}

uint64_t weather_grid_target_time(uint64_t now) {
    uint64_t period = 3 * hour_ticks;
    return (now + period / 2) / period * period;
}

static HINTERNET weather_session(void) {
    HINTERNET session = WinHttpOpen(L"AsciiWall", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, NULL, NULL, 0);
    if (session) WinHttpSetTimeouts(session, 3500, 3500, 3500, 5000);
    return session;
}

static BOOL download_field(HINTERNET connection, const WCHAR *path, const char *index, unsigned char *data,
                           const WeatherField *kind, uint64_t cycle, unsigned hour, WeatherGrid *grid) {
    WCHAR range[96];
    size_t length;
    return field_range(index, kind, range) &&
        download(connection, path, range, data, RESPONSE_LIMIT, &length) == 206 &&
        decode_field(grid, data, length, cycle, hour, kind);
}

static void combine_wind(WeatherGrid *east, const WeatherGrid *north, WeatherDirections *directions) {
    const double radians_to_bearing = 255.0 / (2 * 3.14159265358979323846);
    for (unsigned y = 0; y < WEATHER_LATITUDES; y++) {
        for (unsigned x = 0; x < WEATHER_LONGITUDES; x++) {
            double u = east->values[y][x], v = north->values[y][x], speed = hypot(u, v);
            east->values[y][x] = (int16_t)min(INT16_MAX, lround(speed * 3.6));
            int bearing = (int)lround(atan2(u, v) * radians_to_bearing);
            directions->bearing[y][x] = speed < 25 ? 255 : (uint8_t)((bearing + 255) % 255);
        }
    }
    directions->valid_time = east->valid_time;
}

void weather_layers_refresh(WeatherGrid *layers[WEATHER_GRID_COUNT], WeatherDirections *directions) {
    uint64_t now = weather_now(), target = weather_grid_target_time(now);
    if (now < 24 * hour_ticks) return;
    /* Allow the latest run to publish. Older runs can supply the same valid time. */
    uint64_t cycle = (now - 3 * hour_ticks) / (6 * hour_ticks) * (6 * hour_ticks);

    HINTERNET session = weather_session();
    if (!session) return;
    HINTERNET connection = WinHttpConnect(session, L"noaa-gfs-bdp-pds.s3.amazonaws.com",
                                         INTERNET_DEFAULT_HTTPS_PORT, 0);
    unsigned char *data = connection ? malloc(RESPONSE_LIMIT) : NULL;
    unsigned char *index = data ? malloc(RESPONSE_LIMIT) : NULL;
    WeatherGrid *north = layers[WEATHER_WIND_SPEED] && directions ? malloc(sizeof *north) : NULL;
    const WeatherField *kinds[] = { &temperature_field, &east_field };
    for (int attempt = 0; index && attempt < 3 && cycle; attempt++, cycle -= 6 * hour_ticks) {
        unsigned forecast_hour = (unsigned)((target - cycle) / hour_ticks);
        FILETIME stamp = { (DWORD)cycle, (DWORD)(cycle >> 32) };
        SYSTEMTIME utc;
        if (!FileTimeToSystemTime(&stamp, &utc)) break;
        WCHAR path[128], index_path[132];
        swprintf(path, ARRAYSIZE(path), L"/gfs.%04u%02u%02u/%02u/atmos/gfs.t%02uz.pgrb2.1p00.f%03u",
                 utc.wYear, utc.wMonth, utc.wDay, utc.wHour, utc.wHour, forecast_hour);
        swprintf(index_path, ARRAYSIZE(index_path), L"%ls.idx", path);
        size_t length;
        DWORD status = download(connection, index_path, NULL, index, RESPONSE_LIMIT - 1, &length);
        if (status == 403 || status == 404) continue;
        if (status != 200) break;
        index[length] = 0;
        BOOL missing = FALSE;
        for (WeatherLayer layer = WEATHER_TEMPERATURE; layer <= WEATHER_WIND_SPEED; layer++) {
            WeatherGrid *grid = layers[layer];
            if (!grid || grid->valid_time) continue;
            if (layer == WEATHER_WIND_SPEED && !north) continue;
            BOOL downloaded = download_field(connection, path, (const char *)index, data,
                                             kinds[layer], cycle, forecast_hour, grid);
            if (downloaded && layer == WEATHER_WIND_SPEED) {
                downloaded = download_field(connection, path, (const char *)index, data,
                                            &north_field, cycle, forecast_hour, north);
                if (downloaded) combine_wind(grid, north, directions);
                else grid->valid_time = 0;
            }
            missing |= !downloaded;
        }
        if (!missing) break;
    }
    free(north);
    free(index);
    free(data);
    if (connection) WinHttpCloseHandle(connection);
    WinHttpCloseHandle(session);
}

static BOOL read_cache(void *data, size_t size, const WCHAR *directory, const WCHAR *name, const char *magic) {
    WCHAR path[MAX_PATH];
    if (!join_path(path, ARRAYSIZE(path), directory, name)) return FALSE;
    FILE *file = _wfopen(path, L"rb");
    if (!file) return FALSE;
    size_t magic_size = strlen(magic) + 1;
    char header[sizeof grid_magic];
    BOOL ok = magic_size <= sizeof header && fread(header, magic_size, 1, file) == 1 &&
        !memcmp(header, magic, magic_size) && fread(data, size, 1, file) == 1 && fgetc(file) == EOF;
    fclose(file);
    return ok;
}

static void save_cache(const void *data, size_t size, const WCHAR *directory, const WCHAR *name, const char *magic) {
    WCHAR path[MAX_PATH], temporary[MAX_PATH];
    if (!*directory || !join_path(path, ARRAYSIZE(path), directory, name) ||
        !GetTempFileNameW(directory, L"awt", 0, temporary)) return;
    FILE *file = _wfopen(temporary, L"wb");
    if (file) {
        BOOL ok = fwrite(magic, strlen(magic) + 1, 1, file) == 1 && fwrite(data, size, 1, file) == 1;
        if (fclose(file) == 0 && ok && MoveFileExW(temporary, path, MOVEFILE_REPLACE_EXISTING)) return;
    }
    DeleteFileW(temporary);
}

static BOOL valid_model_time(uint64_t time) {
    return time && time <= weather_grid_target_time(weather_now()) && time % (3 * hour_ticks) == 0;
}

BOOL weather_grid_read(WeatherGrid *grid, const WCHAR *directory, WeatherLayer layer) {
    return (unsigned)layer < WEATHER_GRID_COUNT &&
        read_cache(grid, sizeof *grid, directory, grid_names[layer], grid_header(layer)) &&
        valid_model_time(grid->valid_time);
}

void weather_grid_save(const WeatherGrid *grid, const WCHAR *directory, WeatherLayer layer) {
    if ((unsigned)layer < WEATHER_GRID_COUNT)
        save_cache(grid, sizeof *grid, directory, grid_names[layer], grid_header(layer));
}

BOOL weather_directions_read(WeatherDirections *directions, const WCHAR *directory) {
    return read_cache(directions, sizeof *directions, directory, L"world-wind-direction.cache", directions_magic) &&
        valid_model_time(directions->valid_time);
}

void weather_directions_save(const WeatherDirections *directions, const WCHAR *directory) {
    save_cache(directions, sizeof *directions, directory, L"world-wind-direction.cache", directions_magic);
}

static int station_order(const void *a, const void *b) {
    const WeatherStation *left = a, *right = b;
    return left->latitude - right->latitude;
}

BOOL weather_observations_read(WeatherObservations *observations, const WCHAR *directory) {
    if (!read_cache(observations, sizeof *observations, directory, L"world-stations.cache", observations_magic) ||
        !observations->count || observations->count > WEATHER_STATION_LIMIT ||
        observations->checked_time > weather_now()) return FALSE;
    qsort(observations->stations, observations->count, sizeof(WeatherStation), station_order);
    return TRUE;
}

void weather_observations_save(const WeatherObservations *observations, const WCHAR *directory) {
    save_cache(observations, sizeof *observations, directory, L"world-stations.cache", observations_magic);
}

static uint32_t little32(const unsigned char *p) {
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

/* AWC publishes a single gzip member. Bound the inflated size before allocating. */
static char *station_csv(const unsigned char *gzip, size_t length) {
    if (length < 18 || gzip[0] != 0x1f || gzip[1] != 0x8b || gzip[2] != 8 || gzip[3] & 0xe0)
        return NULL;
    const unsigned char *footer = gzip + length - 8, *payload = gzip + 10;
    unsigned flags = gzip[3];
    if (flags & 4) {
        if (footer - payload < 2) return NULL;
        unsigned extra = payload[0] | payload[1] << 8;
        if (extra > footer - payload - 2) return NULL;
        payload += 2 + extra;
    }
    for (unsigned flag = 8; flag <= 16; flag *= 2) {
        if (!(flags & flag)) continue;
        payload = memchr(payload, 0, (size_t)(footer - payload));
        if (!payload) return NULL;
        payload++;
    }
    if (flags & 2) {
        if (footer - payload < 2) return NULL;
        payload += 2;
    }
    unsigned long size = little32(footer + 4), output = size, input = (unsigned long)(footer - payload);
    if (!size || size > 4 * 1024 * 1024) return NULL;
    unsigned char *csv = malloc(size + 1);
    if (!csv) return NULL;
    if (puff(csv, &output, payload, &input) != 0 || output != size || input != (unsigned long)(footer - payload)) {
        free(csv);
        return NULL;
    }
    uint32_t crc = UINT32_MAX;
    uint32_t table[256];
    for (unsigned i = 0; i < ARRAYSIZE(table); i++) {
        uint32_t entry = i;
        for (unsigned bit = 0; bit < 8; bit++)
            entry = (entry >> 1) ^ ((entry & 1) ? 0xedb88320u : 0);
        table[i] = entry;
    }
    for (unsigned long i = 0; i < size; i++) crc = (crc >> 8) ^ table[(crc ^ csv[i]) & 255];
    if (~crc != little32(footer)) {
        free(csv);
        return NULL;
    }
    csv[size] = 0;
    return (char *)csv;
}

static uint32_t station_minute(const char *text) {
    SYSTEMTIME utc = {0};
    unsigned year, month, day, hour, minute;
    if (sscanf(text, "%4u-%2u-%2uT%2u:%2u:", &year, &month, &day, &hour, &minute) != 5) return 0;
    utc.wYear = year;
    utc.wMonth = month;
    utc.wDay = day;
    utc.wHour = hour;
    utc.wMinute = minute;
    FILETIME stamp;
    if (!SystemTimeToFileTime(&utc, &stamp)) return 0;
    return (uint32_t)(((uint64_t)stamp.dwHighDateTime << 32 | stamp.dwLowDateTime) / minute_ticks);
}

static BOOL station_number(const char *text, double *value, _locale_t locale) {
    char *end;
    *value = _strtod_l(text, &end, locale);
    return end != text && !*end && isfinite(*value);
}

static BOOL parse_stations(WeatherObservations *observations, char *csv, uint64_t now) {
    static const char header[] = "raw_text,station_id,observation_time,latitude,longitude,temp_c,"
        "dewpoint_c,wind_dir_degrees,wind_speed_kt,";
    if (strncmp(csv, header, sizeof header - 1)) return FALSE;
    _locale_t locale = _create_locale(LC_NUMERIC, "C");
    if (!locale) return FALSE;
    uint32_t minute = (uint32_t)(now / minute_ticks);
    observations->count = 0;
    char *line = strchr(csv, '\n');
    while (line && observations->count < WEATHER_STATION_LIMIT) {
        char *row = line + 1;
        line = strchr(row, '\n');
        char *end = line ? line : row + strlen(row);
        char *fields[9];
        unsigned column = 0;
        BOOL quoted = FALSE;
        fields[0] = row;
        for (char *p = row; p < end; p++) {
            if (*p == '"') quoted = !quoted;
            if (*p != ',' || quoted) continue;
            *p = 0;
            if (++column == ARRAYSIZE(fields)) break;
            fields[column] = p + 1;
        }
        if (column != ARRAYSIZE(fields)) continue;
        double latitude, longitude, temperature, direction, speed;
        uint32_t time = station_minute(fields[2]);
        if (!time || time > minute || minute - time > 90 ||
            !station_number(fields[3], &latitude, locale) || fabs(latitude) > 90 ||
            !station_number(fields[4], &longitude, locale) || fabs(longitude) > 180)
            continue;
        BOOL has_temp = station_number(fields[5], &temperature, locale) && temperature >= -100 && temperature <= 65;
        BOOL has_direction = station_number(fields[7], &direction, locale) && direction >= 0 && direction <= 360;
        BOOL has_speed = station_number(fields[8], &speed, locale) && speed >= 0 && speed <= 176;
        if (!has_temp && !has_speed) continue;
        observations->stations[observations->count++] = (WeatherStation){
            time, (int16_t)lround(latitude * 100), (int16_t)lround(longitude * 100),
            has_temp ? (int16_t)lround(temperature * 100) : INT16_MIN,
            has_speed ? (int16_t)lround(speed * 185.2) : INT16_MIN,
            INT16_MIN,
            has_direction ? (int16_t)lround(direction) : -1
        };
    }
    _free_locale(locale);
    if (!observations->count) return FALSE;
    observations->checked_time = now;
    qsort(observations->stations, observations->count, sizeof(WeatherStation), station_order);
    return TRUE;
}

BOOL weather_observations_refresh(WeatherObservations *observations) {
    enum { STATION_RESPONSE_LIMIT = 1024 * 1024 };
    HINTERNET session = weather_session();
    if (!session) return FALSE;
    HINTERNET connection = WinHttpConnect(session, L"aviationweather.gov", INTERNET_DEFAULT_HTTPS_PORT, 0);
    unsigned char *gzip = connection ? malloc(STATION_RESPONSE_LIMIT) : NULL;
    size_t length;
    char *csv = gzip && download(connection, L"/data/cache/metars.cache.csv.gz", NULL,
                                  gzip, STATION_RESPONSE_LIMIT, &length) == 200 ? station_csv(gzip, length) : NULL;
    free(gzip);
    if (connection) WinHttpCloseHandle(connection);
    WinHttpCloseHandle(session);
    BOOL success = csv && parse_stations(observations, csv, weather_now());
    free(csv);
    return success;
}

static int16_t station_value(const WeatherStation *station, WeatherLayer layer) {
    if (layer == WEATHER_WIND_SPEED) return station->wind_speed;
    return station->temperature;
}

BOOL weather_station_value(const WeatherObservations *observations, uint64_t now, WeatherLayer layer,
                           double longitude, double latitude, double *value, int *bearing) {
    if (!observations) return FALSE;
    /* A station more than roughly 20 km away is too distant for a city reading. */
    const double radius = 0.18;
    unsigned low = 0, high = observations->count;
    while (low < high) {
        unsigned middle = low + (high - low) / 2;
        if (observations->stations[middle].latitude / 100.0 < latitude - radius) low = middle + 1;
        else high = middle;
    }
    double longitude_scale = cos(latitude * (3.14159265358979323846 / 180));
    double nearest = radius * radius;
    uint32_t minute = (uint32_t)(now / minute_ticks);
    const WeatherStation *best = NULL;
    for (unsigned i = low; i < observations->count; i++) {
        const WeatherStation *station = &observations->stations[i];
        double dy = station->latitude / 100.0 - latitude;
        if (dy > radius) break;
        if (station->observed_minute > minute || minute - station->observed_minute > 90 ||
            station_value(station, layer) == INT16_MIN) continue;
        double dx = fabs(station->longitude / 100.0 - longitude);
        dx = min(dx, 360 - dx) * longitude_scale;
        double distance = dx * dx + dy * dy;
        if (distance < nearest || (distance == nearest && best && station->observed_minute > best->observed_minute)) {
            nearest = distance;
            best = station;
        }
    }
    if (!best) return FALSE;
    *value = station_value(best, layer) / 100.0;
    if (bearing) *bearing = best->wind_from >= 0 ? (best->wind_from + 180) % 360 : -1;
    return TRUE;
}

BOOL weather_station_temperature(const WeatherObservations *observations, uint64_t now,
                                 double longitude, double latitude, double *temperature) {
    return weather_station_value(observations, now, WEATHER_TEMPERATURE, longitude, latitude, temperature, NULL);
}
