#ifndef ASCIIWALL_SETTINGS_BUILTIN_H
#define ASCIIWALL_SETTINGS_BUILTIN_H

#include "settings_preset.h"

enum { SECTION_SKY, SECTION_STARS, SECTION_SNOW, SECTION_RAIN, SECTION_FIRE, SECTION_TREES };

typedef struct {
    void (*set)(int index, double value);
    void (*reset)(int index);
    BOOL (*available)(int index);
    void (*lights)(BOOL enabled);
    void (*clear_trails)(void);
} BuiltinControls;

typedef struct {
    const WCHAR *name, *description;
    int style;
} BuiltinCard;

enum { SECTION_PRESET_COUNT = 3 };
int builtin_section(int page, int season);
const WCHAR *builtin_section_name(int section, int choice);
BuiltinCard builtin_card(int preset);
void builtin_composition(const BuiltinControls *controls, int size);
void builtin_reset_page(const BuiltinControls *controls, int page, BOOL preserve_composition);
void builtin_apply_section(const BuiltinControls *controls, int section, int preset);
void builtin_apply_scene(const BuiltinControls *controls, int preset);

#endif
