#include "app_state.h"

#include <string.h>

static void copy_text(char *target, size_t size, const char *source) {
  if (!target || !size) return;
  if (!source) source = "";
  strncpy(target, source, size - 1);
  target[size - 1] = '\0';
}

void app_state_init(AppState *state, int selected_room,
                    const char *selected_name) {
  if (!state) return;
  memset(state, 0, sizeof(*state));
  state->companion = COMPANION_STARTING;
  state->view = VIEW_CONTROL;
  state->phone_connected = true;
  state->selected_room = selected_room >= 0 ? selected_room : 0;
  state->previous_cursor = 0;
  state->focus = FOCUS_LIGHT;
  state->previous_focus = FOCUS_LIGHT;
  state->toggle_progress = 1000;
  for (int index = 0; index < HUEBLE_MAX_ROOMS; index++)
    state->selected_scene_by_room[index] = -1;
  if (selected_name && selected_name[0]) {
    state->rooms[state->selected_room].present = true;
    copy_text(state->rooms[state->selected_room].name,
              sizeof(state->rooms[state->selected_room].name), selected_name);
  }
  copy_text(state->status, sizeof(state->status), "Waking phone");
}

void app_state_begin_snapshot(AppState *state, int room_count,
                              int scene_count, int selected_room) {
  if (!state) return;
  if (room_count < 0) room_count = 0;
  if (room_count > HUEBLE_MAX_ROOMS) room_count = HUEBLE_MAX_ROOMS;
  if (scene_count < 0) scene_count = 0;
  if (scene_count > HUEBLE_MAX_SCENES) scene_count = HUEBLE_MAX_SCENES;
  memset(state->rooms, 0, sizeof(state->rooms));
  memset(state->scenes, 0, sizeof(state->scenes));
  for (int index = 0; index < HUEBLE_MAX_ROOMS; index++)
    state->selected_scene_by_room[index] = -1;
  state->room_count = room_count;
  state->scene_count = scene_count;
  state->selected_room = selected_room >= 0 && selected_room < room_count ?
                         selected_room : 0;
  state->cursor = 0;
  state->previous_cursor = 0;
}

void app_state_set_room(AppState *state, int index, const char *name,
                        bool on, int brightness) {
  if (!state || index < 0 || index >= HUEBLE_MAX_ROOMS) return;
  HuebleRoom *room = &state->rooms[index];
  room->present = true;
  room->on = on;
  if (brightness < 0) brightness = 0;
  if (brightness > 100) brightness = 100;
  room->brightness = (uint8_t)brightness;
  copy_text(room->name, sizeof(room->name), name);
}

void app_state_set_scene(AppState *state, int index, const char *name,
                         int room_index, bool active, int color_count,
                         const uint32_t *colors) {
  if (!state || index < 0 || index >= HUEBLE_MAX_SCENES) return;
  HuebleScene *scene = &state->scenes[index];
  scene->present = true;
  scene->room_index = (int8_t)room_index;
  if (color_count < 0) color_count = 0;
  if (color_count > HUEBLE_SCENE_COLORS) color_count = HUEBLE_SCENE_COLORS;
  scene->color_count = (uint8_t)color_count;
  memset(scene->colors, 0, sizeof(scene->colors));
  for (int color = 0; color < color_count; color++)
    scene->colors[color] = colors ? colors[color] : 0;
  copy_text(scene->name, sizeof(scene->name), name);
  if (room_index >= 0 && room_index < HUEBLE_MAX_ROOMS) {
    if (active)
      state->selected_scene_by_room[room_index] = (int8_t)index;
    else if (state->selected_scene_by_room[room_index] == index)
      state->selected_scene_by_room[room_index] = -1;
  }
}

void app_state_select_room(AppState *state, int index) {
  if (!state || index < 0 || index >= state->room_count ||
      !state->rooms[index].present) return;
  state->selected_room = index;
  state->cursor = 0;
}

void app_state_select_scene(AppState *state, int index) {
  if (!state || index < 0 || index >= state->scene_count ||
      !state->scenes[index].present) return;
  int room = state->scenes[index].room_index;
  if (room < 0 || room >= HUEBLE_MAX_ROOMS) return;
  state->selected_scene_by_room[room] = (int8_t)index;
}

void app_state_set_focus(AppState *state, ControlFocus focus) {
  if (!state || focus > FOCUS_SCENE ||
      state->focus == focus) return;
  state->previous_focus = state->focus;
  state->focus = focus;
}

void app_state_set_companion(AppState *state, CompanionState companion,
                             const char *status) {
  if (!state) return;
  state->companion = companion;
  copy_text(state->status, sizeof(state->status), status);
  if (companion == COMPANION_ERROR) state->pending_action = false;
}

int app_state_visible_scene_count(const AppState *state) {
  if (!state) return 0;
  int count = 0;
  for (int index = 0; index < state->scene_count; index++) {
    if (state->scenes[index].present &&
        state->scenes[index].room_index == state->selected_room) count++;
  }
  return count;
}

int app_state_scene_at(const AppState *state, int visible_index) {
  if (!state || visible_index < 0) return -1;
  int visible = 0;
  for (int index = 0; index < state->scene_count; index++) {
    if (!state->scenes[index].present ||
        state->scenes[index].room_index != state->selected_room) continue;
    if (visible == visible_index) return index;
    visible++;
  }
  return -1;
}

int app_state_visible_index_for_scene(const AppState *state, int scene_index) {
  if (!state || scene_index < 0 || scene_index >= state->scene_count) return -1;
  int visible = 0;
  for (int index = 0; index < state->scene_count; index++) {
    if (!state->scenes[index].present ||
        state->scenes[index].room_index != state->selected_room) continue;
    if (index == scene_index) return visible;
    visible++;
  }
  return -1;
}

int app_state_current_scene(const AppState *state) {
  if (!state || state->selected_room < 0 ||
      state->selected_room >= HUEBLE_MAX_ROOMS) return -1;
  int scene = state->selected_scene_by_room[state->selected_room];
  if (scene >= 0 && scene < state->scene_count &&
      state->scenes[scene].present &&
      state->scenes[scene].room_index == state->selected_room) return scene;
  return -1;
}
