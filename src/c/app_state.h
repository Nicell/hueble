#pragma once

#include <stdbool.h>
#include <stdint.h>

#define HUEBLE_MAX_ROOMS 8
#define HUEBLE_MAX_SCENES 16
#define HUEBLE_SCENE_COLORS 4
#define HUEBLE_NAME_LENGTH 32
#define HUEBLE_STATUS_LENGTH 64

typedef enum {
  COMPANION_STARTING = 0,
  COMPANION_SEARCHING = 1,
  COMPANION_PRESS_LINK = 2,
  COMPANION_CONNECTING = 3,
  COMPANION_SYNCING = 4,
  COMPANION_READY = 5,
  COMPANION_ERROR = 6
} CompanionState;

typedef enum {
  VIEW_CONTROL = 0,
  VIEW_ROOMS,
  VIEW_SCENES
} ViewState;

typedef enum {
  FOCUS_ROOM = 0,
  FOCUS_LIGHT = 1,
  FOCUS_SCENE = 2
} ControlFocus;

typedef struct {
  bool present;
  bool on;
  uint8_t brightness;
  char name[HUEBLE_NAME_LENGTH];
} HuebleRoom;

typedef struct {
  bool present;
  int8_t room_index;
  uint8_t color_count;
  uint32_t colors[HUEBLE_SCENE_COLORS];
  char name[HUEBLE_NAME_LENGTH];
} HuebleScene;

typedef struct {
  CompanionState companion;
  ViewState view;
  bool phone_connected;
  bool pending_action;
  bool action_failed;
  bool touch_mode;
  bool toggle_from_on;
  bool toggle_to_on;
  uint16_t toggle_progress;
  int room_count;
  int scene_count;
  int selected_room;
  int cursor;
  int previous_cursor;
  int room_scroll_px;
  int scene_scroll_px;
  ControlFocus focus;
  ControlFocus previous_focus;
  int8_t selected_scene_by_room[HUEBLE_MAX_ROOMS];
  HuebleRoom rooms[HUEBLE_MAX_ROOMS];
  HuebleScene scenes[HUEBLE_MAX_SCENES];
  char bridge_name[HUEBLE_NAME_LENGTH];
  char status[HUEBLE_STATUS_LENGTH];
} AppState;

void app_state_init(AppState *state, int selected_room,
                    const char *selected_name);
void app_state_begin_snapshot(AppState *state, int room_count,
                              int scene_count, int selected_room);
void app_state_set_room(AppState *state, int index, const char *name,
                        bool on, int brightness);
void app_state_set_scene(AppState *state, int index, const char *name,
                         int room_index, bool active, int color_count,
                         const uint32_t *colors);
void app_state_select_room(AppState *state, int index);
void app_state_select_scene(AppState *state, int index);
void app_state_set_focus(AppState *state, ControlFocus focus);
void app_state_set_companion(AppState *state, CompanionState companion,
                             const char *status);
int app_state_visible_scene_count(const AppState *state);
int app_state_scene_at(const AppState *state, int visible_index);
int app_state_visible_index_for_scene(const AppState *state, int scene_index);
int app_state_current_scene(const AppState *state);
