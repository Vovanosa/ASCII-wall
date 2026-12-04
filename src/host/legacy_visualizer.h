#ifndef ASCIIWALL_LEGACY_VISUALIZER_H
#define ASCIIWALL_LEGACY_VISUALIZER_H

#include "wallpaper_audio.h"

typedef struct LegacyVisualizer LegacyVisualizer;

int legacy_visualizer_worker(int argc, WCHAR **argv);
LegacyVisualizer *legacy_visualizer_create(void);
BOOL legacy_visualizer_resize(LegacyVisualizer *visualizer, int width, int height);
BOOL legacy_visualizer_frame(LegacyVisualizer *visualizer, const LegacyAudio *audio, double time);
void legacy_visualizer_present(const LegacyVisualizer *visualizer, HDC dc, int width, int height);
void legacy_visualizer_destroy(LegacyVisualizer *visualizer);
HBITMAP legacy_visualizer_thumbnail(int width, int height);

#endif
