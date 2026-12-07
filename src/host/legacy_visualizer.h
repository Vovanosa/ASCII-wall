#ifndef ASCIIWALL_LEGACY_VISUALIZER_H
#define ASCIIWALL_LEGACY_VISUALIZER_H

#include "wallpaper_audio.h"

typedef struct LegacyVisualizer LegacyVisualizer;
typedef struct LegacyVisualizerStart LegacyVisualizerStart;

LegacyVisualizerStart *legacy_visualizer_start(int width, int height);
BOOL legacy_visualizer_poll_start(LegacyVisualizerStart **start, LegacyVisualizer **visualizer);
void legacy_visualizer_cancel_start(LegacyVisualizerStart **start);

int legacy_visualizer_worker(int argc, WCHAR **argv);
BOOL legacy_visualizer_available(void);
LegacyVisualizer *legacy_visualizer_create(void);
BOOL legacy_visualizer_resize(LegacyVisualizer *visualizer, int width, int height);
BOOL legacy_visualizer_ready(const LegacyVisualizer *visualizer);
BOOL legacy_visualizer_frame(LegacyVisualizer *visualizer, const LegacyAudio *audio, double time);
void legacy_visualizer_present(const LegacyVisualizer *visualizer, HDC dc, int width, int height);
void legacy_visualizer_destroy(LegacyVisualizer *visualizer);

#endif
