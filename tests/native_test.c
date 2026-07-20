#include <assert.h>
#include <string.h>

#include "app_state.h"

int main(void) {
  AppState state;
  app_state_init(&state, 0, "Bedroom");
  assert(strcmp(state.rooms[0].name, "Bedroom") == 0);

  app_state_begin_snapshot(&state, 2, 3, 1);
  app_state_set_room(&state, 0, "Bedroom", true, 55);
  app_state_set_room(&state, 1, "Office", false, 0);
  uint32_t colors[] = {0xffaa55, 0x7755cc};
  app_state_set_scene(&state, 0, "Relax", 0, true, 2, colors);
  app_state_set_scene(&state, 1, "Concentrate", 1, false, 0, NULL);
  app_state_set_scene(&state, 2, "Nightlight", 0, false, 0, NULL);
  assert(state.selected_room == 1);
  assert(app_state_visible_scene_count(&state) == 1);
  assert(app_state_scene_at(&state, 0) == 1);
  assert(app_state_current_scene(&state) == -1);

  app_state_select_room(&state, 0);
  assert(app_state_visible_scene_count(&state) == 2);
  assert(app_state_scene_at(&state, 1) == 2);
  assert(app_state_current_scene(&state) == 0);
  app_state_select_scene(&state, 2);
  assert(app_state_current_scene(&state) == 2);
  assert(app_state_visible_index_for_scene(&state, 2) == 1);

  assert(state.focus == FOCUS_LIGHT);
  app_state_set_focus(&state, FOCUS_SCENE);
  assert(state.previous_focus == FOCUS_LIGHT);
  assert(state.focus == FOCUS_SCENE);
  return 0;
}
