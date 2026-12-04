#ifndef ASCIIWALL_WALLPAPER_AUDIO_H
#define ASCIIWALL_WALLPAPER_AUDIO_H

#include <windows.h>

enum { LEGACY_AUDIO_BINS = 1024 };

typedef struct {
    BYTE frequency[2][LEGACY_AUDIO_BINS], waveform[2][LEGACY_AUDIO_BINS];
    DWORD sample_rate;
    BOOL playing;
} LegacyAudio;

typedef struct WallpaperAudio WallpaperAudio;

WallpaperAudio *wallpaper_audio_start(void);
void wallpaper_audio_read(WallpaperAudio *audio, LegacyAudio *snapshot);
void wallpaper_audio_stop(WallpaperAudio *audio);

#endif
