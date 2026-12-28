#include "settings_layout.h"
#include "../discover/resources.h"

static int px(UINT dpi, int value) {
    return MulDiv(value, dpi, 96);
}

static SettingsLayout settings_layout(int width, int height, int scroll_width, BOOL screen, BOOL single, BOOL store) {
    SettingsLayout l = { .width = width, .height = height };
    l.compact = width < 848 || height < 400;
    l.rail = l.compact ? 0 : 200;
    l.top = l.compact ? 48 : 0;
    l.footer = height - (l.compact ? 52 : 60);
    l.pad = l.compact ? 16 : 24;
    l.tab_line = l.pad + 90;
    l.desktop = l.tab_line + 48;
    l.desktop_rows = 3 + store;
    l.playback = l.desktop + l.desktop_rows * SETTINGS_ROW + 56;
    l.playback_rows = 2 + single;
    l.stacked = width < 480;
    l.content_height = screen ? l.playback + l.playback_rows * SETTINGS_ROW + (l.stacked ? 80 : 0) + 44 : 376;
    int space = width - l.rail;
    if (l.content_height > l.footer - l.top) space -= scroll_width;
    int content = min(960, space - 2 * l.pad);
    l.left = (space - content) / 2;
    l.right = l.left + content;
    return l;
}

static void place(const SettingsLayoutInput *ui, HWND child, int x, int y, int width, int height) {
    if (!child) return;
    int left = px(ui->dpi, x), top = px(ui->dpi, y);
    SetWindowPos(child, NULL, left, top, max(1, px(ui->dpi, x+width)-left), max(1, px(ui->dpi, y+height)-top),
                 SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS);
}

static int measured_width(const SettingsLayoutInput *ui, HWND control, int minimum) {
    WCHAR label[160];
    int length = GetWindowTextW(control, label, ARRAYSIZE(label));
    HDC dc = GetDC(control);
    SIZE size = {0};
    HFONT previous = SelectObject(dc, ui->font);
    GetTextExtentPoint32W(dc, label, length, &size);
    SelectObject(dc, previous);
    ReleaseDC(control, dc);
    return max(minimum, MulDiv(size.cx, 96, ui->dpi) + 16);
}

static void arrange_screen(const SettingsLayoutInput *ui, const SettingsLayout *l) {
    int left = l->left, right = l->right, width = right-left;
    int restore = measured_width(ui, ui->fps_defaults, 144);
    place(ui, ui->desktop_title, left, l->desktop-40, width, 32);
    place(ui, ui->playback_title, left, l->playback-44, width-restore, 32);
    place(ui, ui->fps_defaults, right-restore, l->playback-44, restore, 32);
    HWND checks[] = { ui->wallpaper_enabled, ui->mouse_interactions, ui->run_at_startup, ui->auto_update };
    for (int i = 0; i < l->desktop_rows; i++)
        place(ui, checks[i], left+12, l->desktop+i*SETTINGS_ROW+6, width-24, 36);

    int y = l->playback;
    for (int i = 0; i < SETTING_COUNT; i++) {
        if (settings_definitions[i].page != PAGE_SCREEN) continue;
        const SettingControl *c = &ui->controls[i];
        int start = l->stacked ? left+16 : left+max(164, width*42/100);
        int row = y + (l->stacked ? 32 : 0);
        place(ui, c->label_hwnd, left+16, y+(l->stacked ? 4 : 8), max(140, start-left-24), 32);
        place(ui, c->track, start, row+8, right-start-80, 32);
        place(ui, c->value_hwnd, right-64, row+12, 48, 24);
        y = row + SETTINGS_ROW;
    }
    if (ui->monitors->active_count == 1) {
        int combo = min(216, width-144);
        place(ui, ui->monitors->single_size_label, left+16, y+8, width-combo-40, 32);
        place(ui, ui->monitors->single_size, right-combo-16, y+9, combo, 240);
        y += SETTINGS_ROW;
    }
    place(ui, ui->hint, left, y+12, width, 36);
}

static int arrange_campfire(const SettingsLayoutInput *ui, int page, int x, int y, int width) {
    if (page == PAGE_PRESETS) {
        int columns = width >= 480 ? 2 : 1;
        int cell = (width+8)/columns;
        for (int i = 0; i < PRESET_COUNT; i++)
            place(ui, ui->preset_buttons[i], x+(i%columns)*cell,y+(i/columns)*56,cell-8,48);
        y += ((PRESET_COUNT+columns-1)/columns)*56+8;
        place(ui, ui->custom_presets, x,y+4,width-88,172);
        place(ui, ui->custom_load, x+width-80,y,80,34);
        place(ui, ui->custom_open, x,y+44,(width-8)/2,34);
        place(ui, ui->custom_save, x+(width+8)/2,y+44,(width-8)/2,34);
        return y+78;
    }
    if (page == PAGE_LIVE) {
        place(ui, ui->live_page->master, x,y,width,32);
        place(ui, ui->live_page->query_label, x,y+40,width,22);
        place(ui, ui->live_page->query, x,y+68,width-100,30);
        place(ui, ui->live_page->search, x+width-92,y+66,92,34);
        place(ui, ui->live_page->results, x,y+108,width,96);
        y += 216;
        for (int i = 0; i < ARRAYSIZE(ui->live_page->follow); i++, y+=36)
            place(ui, ui->live_page->follow[i], x,y,width,32);
        place(ui, ui->live_page->status, x,y,width,52);
        place(ui, ui->live_page->effects, x,y+56,width,84);
        place(ui, ui->live_page->credit, x,y+144,width,44);
        return y+188;
    }
    if (page == PAGE_SIZE) {
        place(ui, ui->size_label, x,y,112,32);
        place(ui, ui->size_combo, x+120,y+4,width-120,136);
        place(ui, ui->legacy_defaults, x,y+48,width,34);
        y += 96;
    }
    if (ui->has_section_preset) {
        place(ui, ui->section_preset, x,y+4,width-148,180);
        place(ui, ui->section_apply, x+width-140,y,140,34);
        y += 48;
    }
    if (page == PAGE_TREES && ui->winter) {
        place(ui, ui->tree_lights, x,y,width,32);
        y += 40;
    }
    if (page == PAGE_INTERACTION) {
        place(ui, ui->mouse_interactions, x,y,width,32);
        place(ui, ui->ground_trace_permanent, x,y+36,width,32);
        y += 80;
    }
    for (int i = 0; i < SETTING_COUNT; i++) {
        if (settings_definitions[i].page != page || !ui->setting_available(i)) continue;
        const SettingControl *c = &ui->controls[i];
        if (c->track) {
            place(ui, c->label_hwnd, x,y,width,24);
            place(ui, c->track, x,y+28,width-84,30);
            place(ui, c->value_hwnd, x+width-72,y+29,72,28);
            y += 72;
        } else {
            place(ui, c->label_hwnd, x,y,width/2,36);
            place(ui, c->value_hwnd, x+width/2,y+5,width/2,160);
            y += 44;
        }
    }
    return y;
}

static int arrange_bouquet(const SettingsLayoutInput *ui, int x, int y, int width) {
    place(ui, ui->discover->arrangement, x,y,width,32);
    y += 44;
    int base = DISCOVER_BOUQUET_BASE;
    place(ui, ui->discover->labels[base], x,y,108,32);
    place(ui, ui->discover->choices[base], x+116,y+4,width-116,142);
    y += 48;
    for (int i = 0; i < DISCOVER_BOUQUET_FIRST_SPECIES; i++, y+=56) {
        place(ui, ui->discover->labels[i], x,y,104,34);
        place(ui, ui->discover->sliders[i], x+108,y+2,width-164,32);
        place(ui, ui->discover->values[i], x+width-48,y,48,34);
    }
    place(ui, ui->discover->flowers, x,y,width,32);
    y += 40;
    for (int i = DISCOVER_BOUQUET_FIRST_SPECIES; i < base; i++) {
        int j = i-DISCOVER_BOUQUET_FIRST_SPECIES;
        place(ui, ui->discover->checkboxes[i], x+(j%2)*(width/2),y+(j/2)*40,width/2,32);
    }
    return y+160;
}

// A pinned column belongs to the stationary viewport. Never move its children
// against the scrolling page on wheel events. Short layouts scroll as a unit.
static void set_preview_parent(const SettingsLayoutInput *ui, HWND parent) {
    HWND controls[] = { ui->discover->image, ui->discover->caption, ui->discover->new_bouquet,
                        ui->hint, ui->save_tuning };
    for (size_t i = 0; i < ARRAYSIZE(controls); i++) {
        if (GetParent(controls[i]) == parent) continue;
        SetParent(controls[i], parent);
        SetWindowPos(controls[i], HWND_BOTTOM, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }
}

static int wrapped_height(const SettingsLayoutInput *ui, HWND control, int width) {
    WCHAR text[512];
    int length = GetWindowTextW(control, text, ARRAYSIZE(text));
    if (!length) return 0;
    RECT bounds = {0, 0, px(ui->dpi, width)-1, 0};
    HDC dc = GetDC(control);
    HFONT previous = SelectObject(dc, ui->font);
    int height = DrawTextW(dc, text, length, &bounds, DT_CALCRECT | DT_WORDBREAK);
    SelectObject(dc, previous);
    ReleaseDC(control, dc);
    return (height*96 + ui->dpi-1) / ui->dpi;
}

static int position_preview(SettingsViewport *state, const SettingsLayoutInput *ui, int left, int y, int width, BOOL side) {
    BOOL stacked = !side && ui->catalog_detail;
    int w = side ? (width-24)/2 : stacked ? width : min(width, 408);
    int h = w*9/16;
    int x = left + (side ? 0 : (width-w)/2);
    BOOL bouquet = ui->bouquet_detail_open;
    BOOL caption_row = bouquet || (GetWindowLongW(ui->discover->caption, GWL_STYLE) & WS_VISIBLE);
    int caption = y+h+8, hint = caption+(caption_row ? 48 : 0);
    int hint_height = stacked ? wrapped_height(ui, ui->hint, w) : 64;
    // Keep a stable action row so the first edit never moves a slider under the pointer.
    int save_y = hint + (hint_height ? hint_height+4 : 0);
    int bottom = save_y + (stacked ? 34 : 44);
    set_preview_parent(ui, side && bottom <= state->layout.footer-state->layout.top ? ui->viewport : ui->content);
    place(ui, ui->discover->image, x,y,w,h);
    place(ui, ui->discover->caption, x,caption,bouquet ? w-138 : w,34);
    if (bouquet) place(ui, ui->discover->new_bouquet, x+w-132,caption,132,34);
    place(ui, ui->save_tuning, x,save_y,196,34);
    place(ui, ui->hint, x,hint_height ? hint : hint-1,w,hint_height);
    return bottom;
}

int settings_library_columns(int width) {
    return min(3,max(1,(width+16)/240));
}

static int arrange_catalog(const SettingsLayoutInput *ui, int x, int y, int width, BOOL side) {
    if (ui->bouquet_detail_open) return arrange_bouquet(ui, x,y,width);
    unsigned id = discover_wallpaper_id(ui->discover->entry);
    if (id == ID_DISCOVER_LEGACY_ALCHEMY) {
        place(ui, ui->discover->title,x,y,width,32);
        y += 40;
    }
    int height = side ? 84 : wrapped_height(ui, ui->discover->description, width);
    place(ui, ui->discover->description,x,y,width,height);
    y += height+12;
    if (id == IDR_DISCOVER_WORLD) {
        place(ui, ui->discover->new_world,x,y,156,34);
        place(ui, ui->discover->world_status,x,y+44,width,34);
        y += 88;
    }
    size_t count;
    const DiscoverOption *options = discover_options(ui->discover->entry, &count);
    for (size_t i = 0; i < count; i++) {
        if (!options[i].label) continue;
        place(ui, ui->discover->labels[i],x,y,width,28);
        if (options[i].slider) {
            place(ui, ui->discover->sliders[i],x,y+30,width-72,32);
            place(ui, ui->discover->values[i],x+width-60,y+30,60,32);
        } else place(ui, ui->discover->choices[i],x,y+32,width,284);
        y += 76;
    }
    return y;
}

static int arrange_weather(const SettingsLayoutInput *ui, int x, int y, int width) {
    place(ui, ui->discover->weather_layer,x,y,min(width,248),156);
    int search_x = width >= 504 ? 260 : 0;
    if (!search_x) y += 40;
    place(ui, ui->discover->weather_city,x+search_x,y,width-search_x-96,26);
    place(ui, ui->discover->weather_find,x+width-88,y,88,26);
    y += 40;
    int height = max(192,width*7/16);
    place(ui, ui->discover->weather_map,x,y,width,height);
    y += height+12;
    int cols = width < 424 ? 2 : 4;
    int cell = min(136,(width+8)/cols);
    for (int i = 0; i < 4; i++)
        place(ui, ui->discover->weather_buttons[i],x+i%cols*cell,y+i/cols*42,cell-8,34);
    y += 4/cols*42;
    place(ui, ui->discover->weather_reading,x,y,width,40);
    place(ui, ui->discover->weather_status,x,y+40,width,44);
    place(ui, ui->hint,x,y+88,width,52);
    return y+140;
}

static void arrange_directory(const SettingsLayoutInput *ui, SettingsLayout *l, int bar, BOOL search) {
    int w = min(960,l->width-l->rail-2*l->pad-bar);
    int x = (l->width-l->rail-bar-w)/2, y = l->pad;
    place(ui, ui->heading,x,y,w,36);
    place(ui, ui->hint,x,y+44,w,44);
    y += 96;
    if (search) {
        for (int i = 0; i < SEARCH_PAGE_SIZE; i++)
            place(ui, ui->search->buttons[i],x,y+48*i,w,40);
        y += SEARCH_PAGE_SIZE*48;
        place(ui, ui->search->previous,x,y,96,34);
        place(ui, ui->search->page_label,x+100,y,w-200,34);
        place(ui, ui->search->next,x+w-96,y,96,34);
    } else {
        BOOL small = w < 544;
        place(ui, ui->monitors->share_button,x,y,w,32);
        place(ui, ui->monitors->wallpaper_label,x,y+42,140,32);
        place(ui, ui->monitors->wallpaper,x+(small?0:148),y+(small?76:45),small?w:w-148,300);
        y += small ? 124 : 96;
        for (int i = 0; i < MONITOR_ROWS; i++) {
            if (ui->monitors->page*MONITOR_ROWS+i >= ui->monitors->count) break;
            place(ui, ui->monitors->label[i],x,y,w,32);
            place(ui, ui->monitors->enable[i],x,y+36,148,32);
            place(ui, ui->monitors->current[i],x+154,y+36,140,32);
            int right = small ? x : x+w-236, row = y+(small ? 74 : 36);
            place(ui, ui->monitors->symbol_label[i],right,row,100,32);
            place(ui, ui->monitors->symbol_size[i],right+104,row+4,132,260);
            y += small ? 124 : 88;
        }
        place(ui, ui->monitors->identify,x,y,100,34);
        place(ui, ui->monitors->reassign,x+108,y,184,34);
        y += 44;
        place(ui, ui->monitors->previous,x,y,96,34);
        place(ui, ui->monitors->page_label,x+100,y,w-200,34);
        place(ui, ui->monitors->next,x+w-96,y,96,34);
    }
    l->content_height = y+36+l->pad;
}

// Keep layout coordinates relative to the whole page. Only the body clips
// and translates its contents, so fixed controls never move during scrolling.
static void page_parent(const SettingsLayoutInput *ui, HWND control, HWND parent) {
    if (GetParent(control) == parent) return;
    SetParent(control, parent);
    // Windows reads the preceding static label as the combo's accessible name.
    HWND label = control == ui->discover->displays ? ui->discover->display_label :
                 control == ui->subtab ? ui->subtab_label : NULL;
    if (label) {
        SetParent(label, parent);
        SetWindowPos(control, label, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }
}

static void arrange_library(SettingsViewport *state, const SettingsLayoutInput *ui, SettingsLayout *l, int scrollbar) {
    int width = min(1120, l->width-l->rail-2*l->pad-scrollbar);
    int x = (l->width-l->rail-scrollbar-width)/2, y = l->pad;
    l->left = x;
    l->right = x+width;
    BOOL gallery = ui->library_open;
    BOOL target = GetWindowLongW(ui->discover->displays,GWL_STYLE) & WS_VISIBLE;
    BOOL narrow = width < 548 && target;
    int header = width - (target && !narrow ? 228 : 0);
    if (!gallery) place(ui, ui->discover->back, x,y,68,34);
    place(ui, ui->heading, x+(gallery ? 0 : 80),y,header-(gallery ? 0 : 80),36);
    if (target) place(ui, ui->discover->displays, narrow ? x : x+width-216,y+(narrow ? 46 : 4),narrow ? width : 216,224);
    y += narrow ? 92 : 56;
    int available = l->footer-l->top;
    state->body_top = y-8;
    BOOL side = !l->compact && width >= 700 && !(ui->campfire_detail && ui->monitors->custom_scene);
    if (side && ui->campfire_detail && y+(width-24)/2*9/16+168 > available)
        side = FALSE;
    int shift = side ? (width-24)/2+24 : 0;
    int controls = y;
    if (ui->campfire_detail) {
        int tab_x = x+shift;
        BOOL pin = available >= y+56+64;
        HWND parent = pin ? ui->viewport : ui->content;
        page_parent(ui, ui->discover->customize, parent);
        page_parent(ui, ui->discover->presets, parent);
        place(ui, ui->discover->customize, tab_x,y,116,40);
        place(ui, ui->discover->presets, tab_x+124,y,94,40);
        controls += 56;
        if (pin) state->body_top = controls-8;
        if (ui->current_page != PAGE_PRESETS) {
            BOOL pin_section = pin && available >= controls+44+88;
            page_parent(ui, ui->subtab, pin_section ? ui->viewport : ui->content);
            place(ui, ui->subtab, tab_x,controls,width-shift,340);
            controls += 44;
            if (pin_section) state->body_top = controls-8;
        }
        if (!side) y = controls;
    }
    if (gallery) {
        int cols = settings_library_columns(width);
        int cell = (width+16)/cols;
        int height = (cell-16)*9/16+38;
        BOOL pin = available >= y+48+height+8;
        page_parent(ui, ui->discover->current, pin ? ui->viewport : ui->content);
        page_parent(ui, ui->hint, pin ? ui->viewport : ui->content);
        int link = measured_width(ui, ui->discover->current, 126);
        place(ui, ui->discover->current, x,y-8,min(link,width),34);
        place(ui, ui->hint, x+308,y-8,max(1,width-308),34);
        y += 48;
        if (pin) state->body_top = y-8;
        for (int i = 0; i < LIBRARY_SIZE; i++)
            place(ui, ui->discover->cards[i], x+(i%cols)*cell,y+(i/cols)*(height+16),cell-16,height);
        y += ((LIBRARY_SIZE+cols-1)/cols)*(height+16);
    } else if (ui->map_detail) {
        y = arrange_weather(ui, x,y,width);
    } else if (ui->campfire_detail && ui->monitors->custom_scene) {
        place(ui, ui->discover->description, x,y,width,42);
        place(ui, ui->hint, x,y+48,width,60);
        y = arrange_campfire(ui, ui->current_page,x,y+116,width);
    } else {
        int preview_bottom = position_preview(state, ui, x,y,width,side);
        if (side && GetParent(ui->discover->image) == ui->viewport)
            state->body_left = x+shift-12;
        y = side ? controls : preview_bottom+16;
        y = ui->campfire_detail ? arrange_campfire(ui, ui->current_page,x+shift,y,width-shift)
                              : arrange_catalog(ui, x+shift,y,width-shift,side);
        if (!state->body_left) y = max(y,preview_bottom);
    }
    l->content_height = y+l->pad;
}

static void arrange_content(SettingsViewport *state, const SettingsLayoutInput *ui, int page) {
    const SettingsLayout *l = &state->layout;
    if (ui->library_layout) return;
    if (ui->current_category != CATEGORY_GENERAL) return;
    int width = l->right-l->left;
    place(ui, ui->heading, l->left, l->pad, width, 34);
    int x = l->left;
    for (int i = 0; i < ARRAYSIZE(ui->tabs); i++) {
        int tab = measured_width(ui, ui->tabs[i], 56);
        place(ui, ui->tabs[i], x, l->tab_line-40, tab, 40);
        x += tab + SETTINGS_GAP;
        InvalidateRect(ui->tabs[i], NULL, TRUE);
    }
    if (page == PAGE_SCREEN) {
        arrange_screen(ui, l);
        return;
    }
    int y = l->tab_line+24;
    place(ui, ui->hint, l->left, y, width, 36);
    if (page == PAGE_SCREENSAVER) {
        place(ui, ui->screensaver_enabled, l->left, y+48, width, 32);
        place(ui, ui->start_screensaver, l->left, y+96, 196, SETTINGS_BUTTON);
        place(ui, ui->screensaver_hint, l->left, y+152, width, 40);
    } else {
        place(ui, ui->about_name, l->left, y+36, width, 32);
        place(ui, ui->about_intro, l->left, y+76, width, l->stacked ? 112 : 64);
        if (l->stacked) y += 48;
        place(ui, ui->about_support, l->left, y+148, width, 36);
        place(ui, ui->about_review, l->left, y+188, 220, SETTINGS_BUTTON);
        if (l->stacked) y += 44;
        place(ui, ui->about_github, l->left+(l->stacked ? 0 : 232), y+188, 156, SETTINGS_BUTTON);
        place(ui, ui->about_feedback, l->left, y+244, width, 36);
        place(ui, ui->about_contact, l->left, y+284, 156, SETTINGS_BUTTON);
    }
}

// The native popup is a separate window and doesn't follow its combo box.
void settings_close_dropdown(SettingsViewport *state) {
    HWND dropdown = state->dropdown;
    state->dropdown = NULL;
    if (dropdown) SendMessageW(dropdown, CB_SHOWDROPDOWN, FALSE, 0);
}

void settings_scroll_to(SettingsViewport *state, int y) {
    int position = max(0, min(y, state->scroll_max));
    if (position == state->scroll) return;
    settings_close_dropdown(state);
    state->scroll = position;
    SetScrollPos(state->scrollbar, SB_CTL, state->scroll, state->high_contrast);
    InvalidateRect(state->scrollbar, NULL, FALSE);
    SetWindowPos(state->content, NULL, -px(state->dpi, state->body_left), -px(state->dpi, state->body_top)-state->scroll, 0, 0,
                 SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOSIZE);
}

void settings_reveal_control(SettingsViewport *state, HWND child) {
    if (!state->scroll_max || !child || GetParent(child) != state->content || !IsWindowVisible(child)) return;
    RECT r;
    GetWindowRect(child, &r);
    MapWindowPoints(NULL, state->content, (POINT *)&r, 2);
    int top = px(state->dpi, state->body_top);
    int margin = min(px(state->dpi, 8), max(0, (state->page_size-(r.bottom-r.top))/2));
    if (r.top < top+state->scroll) settings_scroll_to(state, r.top-top-margin);
    else if (r.bottom > top+state->scroll+state->page_size) settings_scroll_to(state, r.bottom-top-state->page_size+margin);
}

void settings_arrange(SettingsViewport *state, const SettingsLayoutInput *ui, int page) {
    RECT client;
    GetClientRect(ui->window, &client);
    if (!client.right || !client.bottom) return;
    state->content = ui->content;
    state->scrollbar = ui->scrollbar;
    int w = MulDiv(client.right, 96, ui->dpi), h = MulDiv(client.bottom, 96, ui->dpi);
    int bar = GetSystemMetricsForDpi(SM_CXVSCROLL, ui->dpi);
    BOOL changed = state->layout_page != page;
    state->layout_page = page;
    state->layout = settings_layout(w, h, MulDiv(bar, 96, ui->dpi), page == PAGE_SCREEN,
                                 ui->monitors->active_count == 1, ui->auto_update != NULL);
    SettingsLayout *l = &state->layout;
    if (page == PAGE_ABOUT) l->content_height = l->tab_line + (l->stacked ? 456 : 364);
    if (page == PAGE_SCREENSAVER) l->content_height = l->tab_line + 240;
    BOOL secondary = page == PAGE_PRESETS || (GetWindowLongW(ui->reset,GWL_STYLE) & WS_VISIBLE);
    // Reserve the left action slot even before applying a wallpaper. The
    // return action can appear after Apply without moving the editor.
    const int return_width = 176, editor_actions = 88+148+80+2*SETTINGS_GAP;
    int footer_space = w-l->rail-2*l->pad;
    BOOL stack_return = ui->catalog_detail && footer_space < return_width+12+editor_actions;
    BOOL two_lines = (secondary && (l->stacked || (ui->campfire_detail && w-l->rail < 680))) ||
                     (ui->catalog_detail && !stack_return && footer_space < return_width+editor_actions+180);
    if (two_lines) l->footer -= 22;
    if (stack_return) l->footer -= SETTINGS_BUTTON+SETTINGS_GAP;
    HWND focused = GetFocus();
    ShowWindow(ui->menu, l->compact ? SW_SHOWNA : SW_HIDE);
    if (l->compact) {
        place(ui, ui->menu, 12, 8, 80, 32);
        int search_left = 100 + SETTINGS_COMPACT_VERSION_WIDTH + SETTINGS_GAP;
        place(ui, ui->store_version, 100, 8, SETTINGS_COMPACT_VERSION_WIDTH, 32);
        place(ui, ui->search->edit, search_left, 10, w-search_left-12, 28);
    } else {
        place(ui, ui->search->edit, 12, 18, l->rail-24, 30);
        place(ui, ui->store_version, 16, h-46, 148, 32);
    }
    for (int i = 0; i < NAV_COUNT; i++) {
        if (!l->compact) place(ui, ui->nav[i], 12, 72+i*SETTINGS_NAV_STEP, l->rail-24, 40);
        ShowWindow(ui->nav[i], l->compact ? SW_HIDE : SW_SHOWNA);
        if (focused == ui->nav[i] && l->compact) SetFocus(ui->menu);
    }
    if (!l->compact && focused == ui->menu) {
        HWND fallback = ui->campfire_detail ? ui->nav[0] : ui->search->edit;
        SetFocus(ui->current_category < NAV_COUNT ? ui->nav[ui->current_category] : fallback);
    }

    int y = h - (l->compact ? 52 : 60)/2 - SETTINGS_BUTTON/2;
    int left = l->rail + l->pad, right = w - l->pad;
    int save_width = w < 480 ? 84 : 124;
    BOOL editor = ui->campfire_detail || ui->catalog_detail;
    int save_x = right - 80 - SETTINGS_GAP - save_width;
    if (editor) {
        int primary_x = right-88-148;
        place(ui, ui->campfire_detail ? ui->set_scene : ui->map_detail ? ui->discover->weather_set : ui->discover->wallpaper, primary_x,y,148,SETTINGS_BUTTON);
        save_width = 88;
        save_x = primary_x-SETTINGS_GAP-save_width;
    }
    place(ui, ui->cancel, right-80, y, 80, SETTINGS_BUTTON);
    place(ui, ui->save, save_x, y, save_width, SETTINGS_BUTTON);
    place(ui, ui->randomize, left, y, 124, SETTINGS_BUTTON);
    place(ui, ui->reset, left, y, 124, SETTINGS_BUTTON);
    int status_x = left + (secondary ? 140 : 0);
    if (ui->catalog_detail) {
        HWND restore = ui->map_detail ? ui->discover->weather_restore : ui->discover->restore;
        int row = stack_return ? y-SETTINGS_BUTTON-SETTINGS_GAP : y;
        place(ui, restore, left, row, return_width, SETTINGS_BUTTON);
        status_x = left+return_width+16;
    }
    if (stack_return) place(ui, ui->status, status_x, y-SETTINGS_BUTTON-SETTINGS_GAP, right-status_x, SETTINGS_BUTTON);
    else if (two_lines) place(ui, ui->status, left, l->footer+4, right-left, 22);
    else place(ui, ui->status, status_x, y, save_x-status_x-12, SETTINGS_BUTTON);

    place(ui, ui->viewport, l->rail, l->top, w-l->rail, l->footer-l->top);
    state->body_left = 0;
    state->body_top = l->pad+40;
    page_parent(ui, ui->heading, ui->viewport);
    page_parent(ui, ui->discover->back, ui->viewport);
    page_parent(ui, ui->discover->displays, ui->viewport);
    if (!ui->library_layout || ui->library_open || ui->map_detail || (ui->campfire_detail && ui->monitors->custom_scene)) {
        set_preview_parent(ui, ui->content);
        if (!ui->library_open) page_parent(ui, ui->hint, ui->content);
    }
    int scrollbar = MulDiv(bar,96,ui->dpi);
    if (ui->library_layout) arrange_library(state, ui, l, scrollbar);
    else if (ui->current_category != CATEGORY_GENERAL) {
        arrange_directory(ui, l, scrollbar, ui->current_category == CATEGORY_SEARCH);
        if (l->footer-l->top >= l->pad+164) {
            page_parent(ui, ui->hint, ui->viewport);
            state->body_top = l->pad+92;
        }
    } else {
        BOOL pin = l->footer-l->top >= l->tab_line+72;
        for (int i = 0; i < ARRAYSIZE(ui->tabs); i++)
            page_parent(ui, ui->tabs[i], pin ? ui->viewport : ui->content);
        if (pin) state->body_top = l->tab_line;
    }
    if (l->footer-l->top < state->body_top+44) {
        state->body_top = 0;
        page_parent(ui, ui->heading, ui->content);
        page_parent(ui, ui->discover->back, ui->content);
        page_parent(ui, ui->discover->displays, ui->content);
    }
    RECT view;
    GetClientRect(ui->viewport, &view);
    int height = max(view.bottom, px(state->dpi, l->content_height));
    state->scroll_max = height - view.bottom;
    if (changed) state->wheel = 0;
    state->scroll = changed ? 0 : min(state->scroll, state->scroll_max);
    int top = px(state->dpi, state->body_top), inset = px(state->dpi, state->body_left);
    state->page_size = max(1, view.bottom-top);
    int edge = view.right-(state->scroll_max ? bar : 0);
    SetWindowPos(ui->body, HWND_BOTTOM, inset, top, edge-inset, state->page_size, SWP_NOACTIVATE | SWP_NOCOPYBITS);
    SetWindowPos(ui->content, NULL, -inset, -top-state->scroll, edge, height, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS);
    SetWindowPos(ui->scrollbar, NULL, edge, top, bar, state->page_size, SWP_NOZORDER | SWP_NOACTIVATE |
                 (state->scroll_max ? SWP_SHOWWINDOW : SWP_HIDEWINDOW));
    SCROLLINFO info = { .cbSize = sizeof info, .fMask = SIF_RANGE | SIF_PAGE | SIF_POS,
        .nMax = height-top-1, .nPage = state->page_size, .nPos = state->scroll };
    SetScrollInfo(ui->scrollbar, SB_CTL, &info, state->high_contrast);
    InvalidateRect(ui->scrollbar, NULL, FALSE);
    arrange_content(state, ui, page);
    if (!changed) settings_reveal_control(state, focused);
    InvalidateRect(ui->content, NULL, TRUE);
    InvalidateRect(ui->window, NULL, TRUE);
}

BOOL settings_scroll_wheel(SettingsViewport *state, WPARAM w) {
    if (!state->scroll_max) return FALSE;
    UINT lines = 3;
    SystemParametersInfoW(SPI_GETWHEELSCROLLLINES, 0, &lines, 0);
    int step = lines == WHEEL_PAGESCROLL ? state->page_size : px(state->dpi, 16) * min(lines, 100);
    state->wheel += GET_WHEEL_DELTA_WPARAM(w);
    settings_scroll_to(state, state->scroll - state->wheel / WHEEL_DELTA * step);
    state->wheel %= WHEEL_DELTA;
    return TRUE;
}

RECT settings_scroll_thumb(const SettingsViewport *state, HWND bar) {
    RECT r;
    GetClientRect(bar, &r);
    int total = state->page_size+state->scroll_max;
    int length = min(r.bottom, max(px(state->dpi, 24), MulDiv(r.bottom, state->page_size, max(1,total))));
    r.top = MulDiv(r.bottom-length, state->scroll, max(1,state->scroll_max));
    r.bottom = r.top+length;
    return r;
}
