#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include "wallpaper_audio.h"
#include <initguid.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { FFT_SIZE = 2048, FFT_MASK = FFT_SIZE - 1, AUDIO_INTERVAL_MS = 32, DEVICE_CHECK_MS = 2000 };

typedef struct {
    float window[FFT_SIZE], real[FFT_SIZE], imaginary[FFT_SIZE];
    float cosine[FFT_SIZE / 2], sine[FFT_SIZE / 2];
    unsigned reverse[FFT_SIZE], next;
} AudioAnalysis;

struct WallpaperAudio {
    HANDLE stop;
    LONG references;
    SRWLOCK lock;
    float samples[2][FFT_SIZE], quiet_gain[2];
    LegacyAudio snapshot;
    AudioAnalysis analysis;
};

static void prepare_analysis(AudioAnalysis *analysis) {
    const double tau = 6.283185307179586;
    for (unsigned i = 0; i < FFT_SIZE; ++i) {
        analysis->window[i] = (float)(0.5 - 0.5 * cos(tau * i / (FFT_SIZE - 1)));
        analysis->reverse[i] = (analysis->reverse[i >> 1] >> 1) | ((i & 1) * (FFT_SIZE / 2));
    }
    for (unsigned i = 0; i < FFT_SIZE / 2; ++i) {
        analysis->cosine[i] = (float)cos(tau * i / FFT_SIZE);
        analysis->sine[i] = (float)-sin(tau * i / FFT_SIZE);
    }
}

static float prepare_window(AudioAnalysis *analysis, const float samples[FFT_SIZE]) {
    float energy = 0;
    for (unsigned i = 0; i < FFT_SIZE; ++i) {
        float sample = samples[(analysis->next + i) & FFT_MASK];
        unsigned dest = analysis->reverse[i];
        analysis->real[dest] = sample * analysis->window[i];
        analysis->imaginary[dest] = 0;
        energy += sample * sample;
    }
    return sqrtf(energy / FFT_SIZE);
}

static float signal_gain(float rms, float *quiet_gain) {
    /* Loopback can be very quiet at low Windows volume. Raise quiet signal gradually. */
    float target_gain = min(128.0f, max(1.0f, 0.065f / rms));
    return *quiet_gain = min(target_gain, *quiet_gain + 0.18f * (target_gain - *quiet_gain));
}

static void fft(AudioAnalysis *analysis) {
    for (unsigned length = 2; length <= FFT_SIZE; length *= 2) {
        unsigned half = length / 2, stride = FFT_SIZE / length;
        for (unsigned start = 0; start < FFT_SIZE; start += length) {
            for (unsigned i = 0; i < half; ++i) {
                unsigned even = start + i, odd = even + half;
                float c = analysis->cosine[i * stride], s = analysis->sine[i * stride];
                float re = analysis->real[odd] * c - analysis->imaginary[odd] * s;
                float im = analysis->real[odd] * s + analysis->imaginary[odd] * c;
                analysis->real[odd] = analysis->real[even] - re;
                analysis->imaginary[odd] = analysis->imaginary[even] - im;
                analysis->real[even] += re;
                analysis->imaginary[even] += im;
            }
        }
    }
}

static float bin_power(const AudioAnalysis *analysis, unsigned bin) {
    float re = analysis->real[bin], im = analysis->imaginary[bin];
    return re * re + im * im;
}

static void transform_audio(WallpaperAudio *audio, DWORD rate, LegacyAudio *snapshot) {
    AudioAnalysis *analysis = &audio->analysis;
    snapshot->sample_rate = rate;
    float bin = 20.0f * FFT_SIZE / rate;
    const float step = (22050.0f - 20.0f) * FFT_SIZE / (rate * (LEGACY_AUDIO_BINS - 1.0f));
    for (unsigned channel = 0; channel < 2; ++channel) {
        const float *samples = audio->samples[channel];
        float rms = prepare_window(analysis, samples);
        if (rms < 0.00006f) {
            memset(snapshot->waveform[channel], 128, LEGACY_AUDIO_BINS);
            continue;
        }
        snapshot->playing = TRUE;
        float gain = signal_gain(rms, &audio->quiet_gain[channel]);
        for (unsigned i = 0; i < LEGACY_AUDIO_BINS; ++i) {
            float value = 128.0f + 127.0f * samples[(analysis->next - 1 - i) & FFT_MASK] * gain;
            snapshot->waveform[channel][i] = (BYTE)max(0.0f, min(255.0f, value));
        }
        fft(analysis);
        for (unsigned i = 0; i < LEGACY_AUDIO_BINS; ++i) {
            float position = bin + i * step;
            unsigned index = (unsigned)position;
            if (index >= FFT_SIZE / 2) break;
            float weight = position - index;
            float power = (1 - weight) * bin_power(analysis, index) + weight * bin_power(analysis, index + 1);
            snapshot->frequency[channel][i] = (BYTE)min(255.0f, 28.0f * sqrtf(sqrtf(power) * gain));
        }
    }
}

typedef float (*ReadSample)(const BYTE *);

static float read_float(const BYTE *data) {
    float sample;
    memcpy(&sample, data, sizeof sample);
    return isfinite(sample) ? max(-1.0f, min(1.0f, sample)) : 0;
}

static float read_pcm8(const BYTE *data) {
    return ((int)data[0] - 128) / 128.0f;
}

static float read_pcm16(const BYTE *data) {
    int16_t sample;
    memcpy(&sample, data, sizeof sample);
    return sample / 32768.0f;
}

static float read_pcm24(const BYTE *data) {
    int sample = data[0] | (data[1] << 8) | ((data[2] ^ 128) << 16);
    return (sample - 8388608) / 8388608.0f;
}

static float read_pcm32(const BYTE *data) {
    int32_t sample;
    memcpy(&sample, data, sizeof sample);
    return sample / 2147483648.0f;
}

static ReadSample sample_reader(const WAVEFORMATEX *format) {
    /* WAVEFORMATEXTENSIBLE subtype GUIDs for the PCM and IEEE float format tags. */
    static const GUID pcm = {WAVE_FORMAT_PCM, 0, 0x10, {0x80, 0, 0, 0xaa, 0, 0x38, 0x9b, 0x71}};
    static const GUID ieee_float = {WAVE_FORMAT_IEEE_FLOAT, 0, 0x10, {0x80, 0, 0, 0xaa, 0, 0x38, 0x9b, 0x71}};
    unsigned kind = format->wFormatTag;
    if (kind == WAVE_FORMAT_EXTENSIBLE && format->cbSize >=
        sizeof(WAVEFORMATEXTENSIBLE) - sizeof(WAVEFORMATEX)) {
        const WAVEFORMATEXTENSIBLE *extended = (const WAVEFORMATEXTENSIBLE *)format;
        if (IsEqualGUID(&extended->SubFormat, &pcm)) kind = WAVE_FORMAT_PCM;
        if (IsEqualGUID(&extended->SubFormat, &ieee_float)) kind = WAVE_FORMAT_IEEE_FLOAT;
    }
    if (!format->nChannels || !format->nSamplesPerSec ||
        format->nBlockAlign < format->nChannels * (format->wBitsPerSample / 8u)) return NULL;
    if (kind == WAVE_FORMAT_IEEE_FLOAT && format->wBitsPerSample == 32) return read_float;
    if (kind != WAVE_FORMAT_PCM) return NULL;
    switch (format->wBitsPerSample) {
    case 8: return read_pcm8;
    case 16: return read_pcm16;
    case 24: return read_pcm24;
    case 32: return read_pcm32;
    default: return NULL;
    }
}

static void reset_samples(WallpaperAudio *audio) {
    memset(audio->samples, 0, sizeof audio->samples);
    audio->analysis.next = 0;
}

static BOOL collect(WallpaperAudio *audio, IAudioCaptureClient *capture, const WAVEFORMATEX *format,
                    ReadSample read_sample, BOOL *received) {
    AudioAnalysis *analysis = &audio->analysis;
    UINT32 available;
    HRESULT hr;
    while (SUCCEEDED(hr = IAudioCaptureClient_GetNextPacketSize(capture, &available)) && available) {
        BYTE *data;
        UINT32 frames;
        DWORD flags;
        if (FAILED(IAudioCaptureClient_GetBuffer(capture, &data, &frames, &flags, NULL, NULL))) return FALSE;
        if (flags & AUDCLNT_BUFFERFLAGS_DATA_DISCONTINUITY) reset_samples(audio);
        /* Only the newest FFT window is needed, even after a scheduling delay. */
        unsigned first = frames > FFT_SIZE ? frames - FFT_SIZE : 0;
        unsigned bytes = format->wBitsPerSample / 8u;
        for (unsigned i = first; i < frames; ++i) {
            float left = 0, right = 0;
            if (!(flags & AUDCLNT_BUFFERFLAGS_SILENT)) {
                const BYTE *frame = data + (size_t)i * format->nBlockAlign;
                left = read_sample(frame);
                right = format->nChannels > 1 ? read_sample(frame + bytes) : left;
            }
            audio->samples[0][analysis->next] = left;
            audio->samples[1][analysis->next] = right;
            analysis->next = (analysis->next + 1) & FFT_MASK;
        }
        *received |= frames != 0;
        if (FAILED(IAudioCaptureClient_ReleaseBuffer(capture, frames))) return FALSE;
    }
    return SUCCEEDED(hr);
}

static void publish(WallpaperAudio *audio, const LegacyAudio *snapshot) {
    static const LegacyAudio silence;
    AcquireSRWLockExclusive(&audio->lock);
    audio->snapshot = snapshot ? *snapshot : silence;
    ReleaseSRWLockExclusive(&audio->lock);
}

static BOOL same_endpoint(IMMDeviceEnumerator *enumerator, const WCHAR *id) {
    IMMDevice *device = NULL;
    WCHAR *current = NULL;
    BOOL same = SUCCEEDED(IMMDeviceEnumerator_GetDefaultAudioEndpoint(enumerator, eRender, eMultimedia, &device)) &&
        SUCCEEDED(IMMDevice_GetId(device, &current)) && !wcscmp(id, current);
    CoTaskMemFree(current);
    if (device) IMMDevice_Release(device);
    return same;
}

static void capture_endpoint(WallpaperAudio *audio, IMMDeviceEnumerator *enumerator, HANDLE ready) {
    IMMDevice *device = NULL;
    WCHAR *id = NULL;
    IAudioClient *client = NULL;
    IAudioCaptureClient *capture = NULL;
    WAVEFORMATEX *format = NULL;
    ReadSample read_sample;
    if (FAILED(IMMDeviceEnumerator_GetDefaultAudioEndpoint(enumerator, eRender, eMultimedia, &device)) ||
        FAILED(IMMDevice_GetId(device, &id)) ||
        FAILED(IMMDevice_Activate(device, &IID_IAudioClient, CLSCTX_INPROC_SERVER, NULL, (void **)&client)) ||
        FAILED(IAudioClient_GetMixFormat(client, &format)) || !(read_sample = sample_reader(format)) ||
        FAILED(IAudioClient_Initialize(client, AUDCLNT_SHAREMODE_SHARED,
            AUDCLNT_STREAMFLAGS_LOOPBACK | AUDCLNT_STREAMFLAGS_EVENTCALLBACK, 0, 0, format, NULL)) ||
        FAILED(IAudioClient_SetEventHandle(client, ready)) ||
        FAILED(IAudioClient_GetService(client, &IID_IAudioCaptureClient, (void **)&capture)) ||
        FAILED(IAudioClient_Start(client))) goto done;

    reset_samples(audio);
    audio->quiet_gain[0] = audio->quiet_gain[1] = 1;
    HANDLE events[] = {audio->stop, ready};
    ULONGLONG device_due = GetTickCount64() + DEVICE_CHECK_MS, last_analysis = 0;
    BOOL pending = FALSE, has_signal = FALSE;
    for (;;) {
        DWORD wait = pending ? AUDIO_INTERVAL_MS : has_signal ? 150 : DEVICE_CHECK_MS;
        DWORD wake = WaitForMultipleObjects(ARRAYSIZE(events), events, FALSE, wait);
        if (wake != WAIT_OBJECT_0 + 1 && wake != WAIT_TIMEOUT) break;
        BOOL received = FALSE;
        if (!collect(audio, capture, format, read_sample, &received)) break;
        pending |= received;
        ULONGLONG now = GetTickCount64();
        if (pending && now - last_analysis >= AUDIO_INTERVAL_MS) {
            LegacyAudio snapshot = {0};
            transform_audio(audio, format->nSamplesPerSec, &snapshot);
            publish(audio, &snapshot);
            last_analysis = now;
            pending = FALSE;
            has_signal = TRUE;
        } else if (has_signal && now - last_analysis >= 150) {
            publish(audio, NULL);
            reset_samples(audio);
            has_signal = FALSE;
        }
        if (now >= device_due) {
            if (!same_endpoint(enumerator, id)) break;
            device_due = now + DEVICE_CHECK_MS;
        }
    }
    IAudioClient_Stop(client);

done:
    publish(audio, NULL);
    if (capture) IAudioCaptureClient_Release(capture);
    if (client) IAudioClient_Release(client);
    if (device) IMMDevice_Release(device);
    CoTaskMemFree(format);
    CoTaskMemFree(id);
}

// The host may restart Alchemy before the previous endpoint has closed.
// Only capture workers take this lock. The message thread never waits for it.
static SRWLOCK capture_lock = SRWLOCK_INIT;

static void release_audio(WallpaperAudio *audio) {
    if (InterlockedDecrement(&audio->references)) return;
    if (audio->stop) CloseHandle(audio->stop);
    free(audio);
}

static void run_capture(WallpaperAudio *audio) {
    if (FAILED(CoInitializeEx(NULL, COINIT_MULTITHREADED))) return;
    HANDLE ready = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (ready) {
        prepare_analysis(&audio->analysis);
        do {
            IMMDeviceEnumerator *enumerator = NULL;
            if (SUCCEEDED(CoCreateInstance(&CLSID_MMDeviceEnumerator, NULL, CLSCTX_INPROC_SERVER,
                    &IID_IMMDeviceEnumerator, (void **)&enumerator))) {
                capture_endpoint(audio, enumerator, ready);
                IMMDeviceEnumerator_Release(enumerator);
            }
        } while (WaitForSingleObject(audio->stop, DEVICE_CHECK_MS) == WAIT_TIMEOUT);
        CloseHandle(ready);
    }
    CoUninitialize();
}

static DWORD WINAPI capture_audio(void *context) {
    WallpaperAudio *audio = context;
    AcquireSRWLockExclusive(&capture_lock);
    if (WaitForSingleObject(audio->stop, 0) == WAIT_TIMEOUT) run_capture(audio);
    ReleaseSRWLockExclusive(&capture_lock);
    release_audio(audio);
    return 0;
}

WallpaperAudio *wallpaper_audio_start(void) {
    WallpaperAudio *audio = calloc(1, sizeof *audio);
    if (!audio) return NULL;
    InitializeSRWLock(&audio->lock);
    audio->stop = CreateEventW(NULL, TRUE, FALSE, NULL);
    audio->references = 2;
    HANDLE thread = audio->stop ? CreateThread(NULL, 0, capture_audio, audio, 0, NULL) : NULL;
    if (thread) {
        CloseHandle(thread);
        return audio;
    }
    audio->references = 1;
    release_audio(audio);
    return NULL;
}

void wallpaper_audio_read(WallpaperAudio *audio, LegacyAudio *snapshot) {
    AcquireSRWLockShared(&audio->lock);
    *snapshot = audio->snapshot;
    ReleaseSRWLockShared(&audio->lock);
}

void wallpaper_audio_stop(WallpaperAudio *audio) {
    if (!audio) return;
    SetEvent(audio->stop);
    release_audio(audio);
}
