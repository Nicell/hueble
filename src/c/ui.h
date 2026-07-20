#pragma once

#include <pebble.h>

#include "app_state.h"

void ui_init(void);
void ui_deinit(void);
GRect ui_brightness_track(GRect bounds, const AppState *state,
                          uint16_t transition);
GRect ui_workspace_row(GRect bounds, const AppState *state,
                       uint16_t transition, ControlFocus focus);
GRect ui_power_toggle_rect(GRect bounds, const AppState *state,
                           uint16_t transition);
int ui_selector_index_at_y(GRect bounds, const AppState *state,
                           bool scenes, uint16_t transition, int y);
int ui_selector_scroll_limit(GRect bounds, const AppState *state,
                             bool scenes);
int ui_selector_scroll_for_cursor(GRect bounds, const AppState *state,
                                  bool scenes, int cursor);
void ui_draw(GContext *ctx, GRect bounds, const AppState *state,
             uint16_t phase, uint16_t transition, uint16_t feedback);
void ui_draw_view(GContext *ctx, GRect bounds, const AppState *state,
                  ViewState view, uint16_t phase, uint16_t transition,
                  uint16_t feedback);
