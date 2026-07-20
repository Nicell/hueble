#include <pebble.h>
#include <stdio.h>
#include <stdlib.h>

#include "app_state.h"
#include "storage.h"
#include "ui.h"

#define COMMAND_BOOT 1
#define COMMAND_RETRY 2
#define COMMAND_TOGGLE 3
#define COMMAND_SELECT_ROOM 4
#define COMMAND_ACTIVATE_SCENE 5
#define COMMAND_BRIGHTNESS 6
#ifdef HUEBLE_ENABLE_DEMO
#define COMMAND_DEMO_ONBOARDING 99
#endif
#define ANIMATION_FRAME_MS 25
#define PHONE_RESPONSE_TIMEOUT_MS 8000

static Window *s_main_window;
static Window *s_rooms_window;
static Window *s_scenes_window;
static Layer *s_main_canvas;
static Layer *s_rooms_canvas;
static Layer *s_scenes_canvas;
static Layer *s_canvas;
static AppTimer *s_animation_timer;
#ifdef HUEBLE_ENABLE_DEMO
static AppTimer *s_demo_timer;
#endif
static AppTimer *s_phone_timeout;
static AppTimer *s_selector_scroll_timer;
static AppState s_state;
static uint16_t s_phase;
static uint16_t s_transition;
static uint16_t s_feedback;
static uint32_t s_request_id;
#ifdef HUEBLE_ENABLE_DEMO
static int s_demo_stage;
static bool s_demo_active;
#endif
static int s_pending_command;
static int s_pending_scene = -1;
static bool s_touch_active;
static bool s_touch_dirty;
static bool s_touch_tracking;
static bool s_touch_slider_candidate;
static GPoint s_touch_start;
static GPoint s_touch_last;
typedef enum {
  TOUCH_AXIS_NONE = 0,
  TOUCH_AXIS_HORIZONTAL,
  TOUCH_AXIS_VERTICAL
} TouchAxis;
static TouchAxis s_touch_axis;
static uint32_t s_touch_started_at;
static uint32_t s_touch_last_at;
static uint32_t s_backlight_on_at;
static int s_touch_velocity;
static int s_touch_initial_scroll;
static bool s_touch_suppressed;
static bool s_touch_initial_mode;
static bool s_touch_initial_on;
static uint8_t s_touch_initial_brightness;

static void mark_dirty(void) {
  if (s_main_canvas) layer_mark_dirty(s_main_canvas);
  if (s_rooms_canvas) layer_mark_dirty(s_rooms_canvas);
  if (s_scenes_canvas) layer_mark_dirty(s_scenes_canvas);
}

static void animate(void *context) {
  (void)context;
  s_animation_timer = NULL;
  s_phase += 900;
  if (s_transition < 1000) {
    // Focus changes should feel like a quick physical snap between controls.
    // Keeping this under 300 ms also avoids lingering intermediate layouts.
    int next = s_transition + 75;
    s_transition = next > 1000 ? 1000 : (uint16_t)next;
  }
  if (s_state.toggle_progress < 1000) {
    int next = s_state.toggle_progress + 125;
    s_state.toggle_progress = next > 1000 ? 1000 : (uint16_t)next;
  }
  if (s_feedback > 40) s_feedback -= 40;
  else s_feedback = 0;
  mark_dirty();
  if (s_state.companion != COMPANION_READY || s_state.pending_action ||
      s_feedback || s_transition < 1000 || s_state.toggle_progress < 1000)
    s_animation_timer = app_timer_register(ANIMATION_FRAME_MS, animate, NULL);
}

static void ensure_animation(void) {
  if (!s_animation_timer)
    s_animation_timer = app_timer_register(ANIMATION_FRAME_MS, animate, NULL);
}

static void start_toggle_animation(bool from_on, bool to_on) {
  s_state.toggle_from_on = from_on;
  s_state.toggle_to_on = to_on;
  s_state.toggle_progress = 0;
  ensure_animation();
}

static void set_focus(ControlFocus focus) {
  if (s_state.focus == focus) return;
  app_state_set_focus(&s_state, focus);
  storage_save_focus(s_state.focus);
  s_transition = 0;
  ensure_animation();
  mark_dirty();
}

static void phone_timeout(void *context) {
  (void)context;
  s_phone_timeout = NULL;
  app_state_set_companion(&s_state, COMPANION_ERROR,
                          "Phone didn't respond");
  vibes_double_pulse();
  ensure_animation();
  mark_dirty();
}

static void schedule_phone_timeout(void) {
  if (s_phone_timeout) app_timer_cancel(s_phone_timeout);
  s_phone_timeout = app_timer_register(PHONE_RESPONSE_TIMEOUT_MS,
                                       phone_timeout, NULL);
}

static void cancel_phone_timeout(void) {
  if (!s_phone_timeout) return;
  app_timer_cancel(s_phone_timeout);
  s_phone_timeout = NULL;
}

#ifdef HUEBLE_ENABLE_DEMO
static void demo_advance(void *context) {
  (void)context;
  s_demo_timer = NULL;
  if (s_demo_stage == 0) {
    app_state_set_companion(&s_state, COMPANION_CONNECTING,
                            "Bridge connected");
    s_transition = 0;
    vibes_short_pulse();
    s_demo_stage = 1;
    s_demo_timer = app_timer_register(1600, demo_advance, NULL);
  } else {
    app_state_begin_snapshot(&s_state, 8, 12, 0);
    const char *rooms[] = {
      "Bedroom", "Living Room", "Office", "Kitchen", "Studio",
      "Hallway", "Guest Room", "Patio"
    };
    const uint8_t brightness[] = {62, 84, 48, 100, 36, 21, 70, 55};
    for (int room = 0; room < 8; room++)
      app_state_set_room(&s_state, room, rooms[room], room != 5,
                         brightness[room]);

    const char *scenes[] = {
      "Relax", "Concentrate", "Nightlight", "Energize", "Sunset",
      "Read", "Arctic aurora", "Dimmed"
    };
    const uint32_t palettes[][4] = {
      {0xffc06a, 0xff7766, 0xb34a86, 0x34327a},
      {0xfff0b0, 0xcdeeff, 0x91d8ee, 0x65b9d9},
      {0xffa22e, 0xd55b28, 0x772c58, 0x241d4e},
      {0xf6ffff, 0xc6efff, 0x85d8f4, 0x4aaed7},
      {0xffdf8b, 0xff8f56, 0xd84c73, 0x5b357f},
      {0xfff3c7, 0xffd48e, 0xf2a867, 0xd68154},
      {0x91ffd7, 0x52d6c9, 0x468fc1, 0x4c4d95},
      {0xffc48c, 0xb87870, 0x714e6e, 0x312f4f}
    };
    for (int scene = 0; scene < 8; scene++)
      app_state_set_scene(&s_state, scene, scenes[scene], 0, scene == 0,
                          4, palettes[scene]);
    app_state_set_scene(&s_state, 8, "Bright", 1, true, 4, palettes[1]);
    app_state_set_scene(&s_state, 9, "Movie time", 1, false, 4, palettes[2]);
    app_state_set_scene(&s_state, 10, "Cooking", 3, true, 4, palettes[5]);
    app_state_set_scene(&s_state, 11, "Golden hour", 4, true, 4,
                        palettes[4]);
    s_state.focus = FOCUS_LIGHT;
    s_state.previous_focus = FOCUS_LIGHT;
    app_state_set_companion(&s_state, COMPANION_READY, "Ready");
  }
  ensure_animation();
  mark_dirty();
}

static void start_onboarding_demo(void) {
  s_demo_active = true;
  if (s_demo_timer) app_timer_cancel(s_demo_timer);
  app_state_set_companion(&s_state, COMPANION_PRESS_LINK,
                          "Waiting for the bridge");
  s_state.phone_connected = true;
  s_state.view = VIEW_CONTROL;
  s_state.pending_action = false;
  s_demo_stage = 0;
  s_transition = 0;
  s_demo_timer = app_timer_register(3000, demo_advance, NULL);
  ensure_animation();
  mark_dirty();
}
#endif

static bool send_command(int command, int value) {
  DictionaryIterator *iterator = NULL;
  if (app_message_outbox_begin(&iterator) != APP_MSG_OK || !iterator)
    return false;
  s_request_id++;
  if (!s_request_id) s_request_id++;
  dict_write_int32(iterator, MESSAGE_KEY_COMMAND, command);
  dict_write_uint32(iterator, MESSAGE_KEY_REQUEST_ID, s_request_id);
  dict_write_int32(iterator, MESSAGE_KEY_ACTION_VALUE, value);
  dict_write_end(iterator);
  return app_message_outbox_send() == APP_MSG_OK;
}

static int tuple_int(DictionaryIterator *iterator, uint32_t key,
                     int fallback) {
  Tuple *tuple = dict_find(iterator, key);
  return tuple ? tuple->value->int32 : fallback;
}

static const char *tuple_text(DictionaryIterator *iterator, uint32_t key) {
  Tuple *tuple = dict_find(iterator, key);
  return tuple && tuple->type == TUPLE_CSTRING ? tuple->value->cstring : NULL;
}

static void inbox_received(DictionaryIterator *iterator, void *context) {
  (void)context;
  cancel_phone_timeout();
#ifdef HUEBLE_ENABLE_DEMO
  Tuple *command = dict_find(iterator, MESSAGE_KEY_COMMAND);
  if (command && command->value->int32 == COMMAND_DEMO_ONBOARDING) {
    start_onboarding_demo();
    return;
  }
  if (s_demo_active) return;
#endif
  bool started_snapshot = false;
  Tuple *state_tuple = dict_find(iterator, MESSAGE_KEY_STATE);
  if (state_tuple) {
    CompanionState previous = s_state.companion;
    app_state_set_companion(&s_state,
      (CompanionState)state_tuple->value->int32,
      tuple_text(iterator, MESSAGE_KEY_STATUS_TEXT));
    if (s_state.companion != previous) s_transition = 0;
    const char *bridge = tuple_text(iterator, MESSAGE_KEY_BRIDGE_NAME);
    if (bridge) snprintf(s_state.bridge_name, sizeof(s_state.bridge_name),
                         "%s", bridge);
    Tuple *room_count = dict_find(iterator, MESSAGE_KEY_ROOM_COUNT);
    if (room_count) {
      app_state_begin_snapshot(&s_state, room_count->value->int32,
        tuple_int(iterator, MESSAGE_KEY_SCENE_COUNT, 0),
        tuple_int(iterator, MESSAGE_KEY_SELECTED_ROOM, 0));
      started_snapshot = true;
    }
    if (s_state.companion == COMPANION_CONNECTING &&
        previous == COMPANION_PRESS_LINK)
      vibes_short_pulse();
    ensure_animation();
  }

  Tuple *room_index = dict_find(iterator, MESSAGE_KEY_ROOM_INDEX);
  const char *room_name = tuple_text(iterator, MESSAGE_KEY_ROOM_NAME);
  if (room_index && room_name)
    app_state_set_room(&s_state, room_index->value->int32, room_name,
      tuple_int(iterator, MESSAGE_KEY_ROOM_ON, 0),
      tuple_int(iterator, MESSAGE_KEY_ROOM_BRIGHTNESS, 0));

  Tuple *scene_index = dict_find(iterator, MESSAGE_KEY_SCENE_INDEX);
  const char *scene_name = tuple_text(iterator, MESSAGE_KEY_SCENE_NAME);
  if (scene_index && scene_name) {
    uint32_t colors[HUEBLE_SCENE_COLORS] = {
      (uint32_t)tuple_int(iterator, MESSAGE_KEY_SCENE_COLOR_0, 0),
      (uint32_t)tuple_int(iterator, MESSAGE_KEY_SCENE_COLOR_1, 0),
      (uint32_t)tuple_int(iterator, MESSAGE_KEY_SCENE_COLOR_2, 0),
      (uint32_t)tuple_int(iterator, MESSAGE_KEY_SCENE_COLOR_3, 0)
    };
    app_state_set_scene(&s_state, scene_index->value->int32, scene_name,
      tuple_int(iterator, MESSAGE_KEY_SCENE_ROOM_INDEX, -1),
      tuple_int(iterator, MESSAGE_KEY_SCENE_ACTIVE, 0) != 0,
      tuple_int(iterator, MESSAGE_KEY_SCENE_COLOR_COUNT, 0), colors);
  }

  Tuple *selected = dict_find(iterator, MESSAGE_KEY_SELECTED_ROOM);
  if (selected && !started_snapshot) {
    app_state_select_room(&s_state, selected->value->int32);
    if (s_state.selected_room < s_state.room_count)
      storage_save_selection(s_state.selected_room,
                             s_state.rooms[s_state.selected_room].name);
  }

  Tuple *result = dict_find(iterator, MESSAGE_KEY_ACTION_RESULT);
  if (result) {
    int completed_command = s_pending_command;
    s_state.pending_action = false;
    s_state.action_failed = result->value->int32 <= 0;
    s_pending_command = 0;
    s_feedback = 1000;
    if (result->value->int32 > 0) {
      if (room_index) {
        int index = room_index->value->int32;
        if (index >= 0 && index < s_state.room_count) {
          s_state.rooms[index].on = tuple_int(
            iterator, MESSAGE_KEY_ROOM_ON, s_state.rooms[index].on);
          s_state.rooms[index].brightness = tuple_int(
            iterator, MESSAGE_KEY_ROOM_BRIGHTNESS,
            s_state.rooms[index].brightness);
        }
      }
      if (completed_command == COMMAND_ACTIVATE_SCENE && s_pending_scene >= 0)
        app_state_select_scene(&s_state, s_pending_scene);
      if (completed_command == COMMAND_TOGGLE &&
          s_state.selected_room >= 0 &&
          s_state.selected_room < s_state.room_count) {
        bool actual = s_state.rooms[s_state.selected_room].on;
        if (actual != s_state.toggle_to_on)
          start_toggle_animation(s_state.toggle_to_on, actual);
      }
      vibes_short_pulse();
    } else {
      if (completed_command == COMMAND_BRIGHTNESS &&
          s_state.selected_room >= 0 &&
          s_state.selected_room < s_state.room_count) {
        s_state.rooms[s_state.selected_room].on = s_touch_initial_on;
        s_state.rooms[s_state.selected_room].brightness =
          s_touch_initial_brightness;
      }
      if (completed_command == COMMAND_TOGGLE &&
          s_state.selected_room >= 0 &&
          s_state.selected_room < s_state.room_count) {
        bool visual = s_state.toggle_to_on;
        bool restore = s_state.toggle_from_on;
        s_state.rooms[s_state.selected_room].on = restore;
        start_toggle_animation(visual, restore);
      }
      vibes_double_pulse();
    }
    s_pending_scene = -1;
    ensure_animation();
  }
  mark_dirty();
}

static void outbox_failed(DictionaryIterator *iterator,
                          AppMessageResult reason, void *context) {
  (void)iterator;
  (void)reason;
  (void)context;
  if (s_pending_command == COMMAND_BRIGHTNESS &&
      s_state.selected_room >= 0 &&
      s_state.selected_room < s_state.room_count) {
    s_state.rooms[s_state.selected_room].on = s_touch_initial_on;
    s_state.rooms[s_state.selected_room].brightness =
      s_touch_initial_brightness;
  }
  if (s_pending_command == COMMAND_TOGGLE &&
      s_state.selected_room >= 0 &&
      s_state.selected_room < s_state.room_count) {
    bool visual = s_state.toggle_to_on;
    bool restore = s_state.toggle_from_on;
    s_state.rooms[s_state.selected_room].on = restore;
    start_toggle_animation(visual, restore);
  }
  s_pending_command = 0;
  s_pending_scene = -1;
  s_state.pending_action = false;
  vibes_double_pulse();
  mark_dirty();
}

static void connection_changed(bool connected) {
  s_state.phone_connected = connected;
  if (connected && s_state.companion != COMPANION_READY) {
    send_command(COMMAND_BOOT, s_state.selected_room);
    schedule_phone_timeout();
  } else if (!connected) {
    cancel_phone_timeout();
  }
  mark_dirty();
}

static int *selector_scroll(void) {
  return s_state.view == VIEW_SCENES ? &s_state.scene_scroll_px :
                                      &s_state.room_scroll_px;
}

static uint32_t clock_ms(void) {
  time_t seconds;
  uint16_t milliseconds;
  time_ms(&seconds, &milliseconds);
  return (uint32_t)seconds * 1000 + milliseconds;
}

static void backlight_handler(bool on) {
  if (!on) return;
  s_backlight_on_at = clock_ms();
  if (s_touch_tracking &&
      (int32_t)(s_backlight_on_at - s_touch_started_at) >= -150)
    s_touch_suppressed = true;
}

static bool touch_woke_backlight(uint32_t liftoff_at) {
  int32_t transition_from_touch =
    (int32_t)(s_backlight_on_at - s_touch_started_at);
  uint32_t touch_duration = liftoff_at - s_touch_started_at;
  return transition_from_touch >= -150 &&
         transition_from_touch <= (int32_t)touch_duration;
}

static void cancel_selector_scroll(void) {
  if (!s_selector_scroll_timer) return;
  app_timer_cancel(s_selector_scroll_timer);
  s_selector_scroll_timer = NULL;
}

static void set_selector_scroll(int value) {
  if (!s_canvas) return;
  GRect bounds = layer_get_bounds(s_canvas);
  bool scenes = s_state.view == VIEW_SCENES;
  int limit = ui_selector_scroll_limit(bounds, &s_state, scenes);
  if (value < 0) value = 0;
  if (value > limit) value = limit;
  *selector_scroll() = value;
}

static void selector_scroll_step(void *context) {
  (void)context;
  s_selector_scroll_timer = NULL;
  int before = *selector_scroll();
  int delta = s_touch_velocity * ANIMATION_FRAME_MS / 1000;
  if (!delta) delta = s_touch_velocity > 0 ? 1 : -1;
  set_selector_scroll(before + delta);
  int after = *selector_scroll();
  s_touch_velocity = s_touch_velocity * 84 / 100;
  mark_dirty();
  if (after != before && abs(s_touch_velocity) >= 24)
    s_selector_scroll_timer = app_timer_register(
      ANIMATION_FRAME_MS, selector_scroll_step, NULL);
}

static void start_selector_scroll(void) {
  cancel_selector_scroll();
  if (s_touch_velocity > 1200) s_touch_velocity = 1200;
  if (s_touch_velocity < -1200) s_touch_velocity = -1200;
  if (abs(s_touch_velocity) >= 60)
    s_selector_scroll_timer = app_timer_register(
      ANIMATION_FRAME_MS, selector_scroll_step, NULL);
}

static void enter_button_mode(void) {
  cancel_selector_scroll();
  if (!s_state.touch_mode) return;
  if (s_state.view != VIEW_CONTROL && s_canvas) {
    GRect bounds = layer_get_bounds(s_canvas);
    bool scenes = s_state.view == VIEW_SCENES;
    int center = (PBL_IF_ROUND_ELSE(32, 29) + bounds.size.h) / 2;
    int index = ui_selector_index_at_y(bounds, &s_state, scenes,
                                        s_transition, center);
    if (index >= 0) {
      s_state.cursor = index;
      s_state.previous_cursor = index;
      *selector_scroll() = ui_selector_scroll_for_cursor(
        bounds, &s_state, scenes, index);
    }
  }
  s_state.touch_mode = false;
  s_transition = 1000;
}

static void open_selector(ViewState view) {
  s_state.view = view;
  if (view == VIEW_ROOMS) {
    s_state.cursor = s_state.selected_room;
  } else {
    int current = app_state_current_scene(&s_state);
    int visible = app_state_visible_index_for_scene(&s_state, current);
    s_state.cursor = visible >= 0 ? visible : 0;
  }
  s_state.previous_cursor = s_state.cursor;
  if (s_canvas) {
    GRect bounds = layer_get_bounds(s_canvas);
    bool scenes = view == VIEW_SCENES;
    *selector_scroll() = ui_selector_scroll_for_cursor(
      bounds, &s_state, scenes, s_state.cursor);
  }
  // The window push supplies the entrance motion. Render the list in its
  // settled state so the two animation systems do not fight each other.
  s_transition = 1000;
  window_stack_push(view == VIEW_ROOMS ? s_rooms_window : s_scenes_window,
                    true);
  mark_dirty();
}

static void select_click(ClickRecognizerRef recognizer, void *context) {
  (void)context;
  if (recognizer) enter_button_mode();
  if (s_state.companion == COMPANION_ERROR) {
    app_state_set_companion(&s_state, COMPANION_SEARCHING, "Trying again");
    send_command(COMMAND_RETRY, 0);
    schedule_phone_timeout();
    ensure_animation();
    mark_dirty();
    return;
  }
  if (s_state.companion != COMPANION_READY || s_state.pending_action) return;
  s_state.action_failed = false;
  if (s_state.view == VIEW_ROOMS) {
    app_state_select_room(&s_state, s_state.cursor);
    storage_save_selection(s_state.selected_room,
                           s_state.rooms[s_state.selected_room].name);
    send_command(COMMAND_SELECT_ROOM, s_state.selected_room);
    s_state.view = VIEW_CONTROL;
    set_focus(FOCUS_LIGHT);
    window_stack_pop(true);
  } else if (s_state.view == VIEW_SCENES) {
    int scene = app_state_scene_at(&s_state, s_state.cursor);
    if (scene >= 0) {
      s_pending_command = COMMAND_ACTIVATE_SCENE;
      s_pending_scene = scene;
      s_state.pending_action = send_command(COMMAND_ACTIVATE_SCENE, scene);
      if (!s_state.pending_action) {
        s_pending_command = 0;
        s_pending_scene = -1;
      }
      ensure_animation();
    }
  } else if (s_state.room_count) {
    if (s_state.focus == FOCUS_ROOM) {
      open_selector(VIEW_ROOMS);
    } else if (s_state.focus == FOCUS_SCENE) {
      open_selector(VIEW_SCENES);
    } else {
      HuebleRoom *room = &s_state.rooms[s_state.selected_room];
      bool previous = room->on;
      s_pending_command = COMMAND_TOGGLE;
      s_state.pending_action = send_command(COMMAND_TOGGLE,
                                            s_state.selected_room);
      if (!s_state.pending_action) {
        s_pending_command = 0;
      } else {
        room->on = !previous;
        start_toggle_animation(previous, !previous);
      }
    }
  }
  mark_dirty();
}

static int current_list_count(void) {
  return s_state.view == VIEW_SCENES ?
         app_state_visible_scene_count(&s_state) : s_state.room_count;
}

static void move_list_cursor(int delta) {
  int count = current_list_count();
  int next = s_state.cursor + delta;
  if (next < 0 || next >= count || next == s_state.cursor) return;
  s_state.previous_cursor = s_state.cursor;
  s_state.cursor = next;
  if (s_canvas) {
    GRect bounds = layer_get_bounds(s_canvas);
    bool scenes = s_state.view == VIEW_SCENES;
    *selector_scroll() = ui_selector_scroll_for_cursor(
      bounds, &s_state, scenes, next);
  }
  s_transition = 0;
  ensure_animation();
  mark_dirty();
}

static void up_click(ClickRecognizerRef recognizer, void *context) {
  (void)recognizer;
  (void)context;
  enter_button_mode();
  if (s_state.companion != COMPANION_READY) return;
  if (s_state.view == VIEW_CONTROL) {
    if (s_state.focus > FOCUS_ROOM)
      set_focus((ControlFocus)(s_state.focus - 1));
  } else move_list_cursor(-1);
  mark_dirty();
}

static void down_click(ClickRecognizerRef recognizer, void *context) {
  (void)recognizer;
  (void)context;
  enter_button_mode();
  if (s_state.companion != COMPANION_READY) return;
  if (s_state.view == VIEW_CONTROL) {
    if (s_state.focus < FOCUS_SCENE)
      set_focus((ControlFocus)(s_state.focus + 1));
  } else move_list_cursor(1);
  mark_dirty();
}

static void back_click(ClickRecognizerRef recognizer, void *context) {
  (void)recognizer;
  (void)context;
  cancel_selector_scroll();
  if (s_state.view != VIEW_CONTROL) {
    s_state.view = VIEW_CONTROL;
    window_stack_pop(true);
    mark_dirty();
  } else {
    window_stack_pop(true);
  }
}

static void click_config(void *context) {
  (void)context;
  window_single_click_subscribe(BUTTON_ID_SELECT, select_click);
  window_single_repeating_click_subscribe(BUTTON_ID_UP, 250, up_click);
  window_single_repeating_click_subscribe(BUTTON_ID_DOWN, 250, down_click);
  window_single_click_subscribe(BUTTON_ID_BACK, back_click);
}

static bool point_in_rect(GPoint point, GRect rect) {
  return point.x >= rect.origin.x && point.x < rect.origin.x + rect.size.w &&
         point.y >= rect.origin.y && point.y < rect.origin.y + rect.size.h;
}

static void update_touch_brightness(int16_t x) {
  if (!s_canvas || s_state.selected_room < 0 ||
      s_state.selected_room >= s_state.room_count) return;
  GRect bounds = layer_get_bounds(s_canvas);
  GRect track = ui_brightness_track(bounds, &s_state, s_transition);
  int value = (x - track.origin.x) * 99 /
              (track.size.w > 1 ? track.size.w - 1 : 1) + 1;
  if (value < 1) value = 1;
  if (value > 100) value = 100;
  HuebleRoom *room = &s_state.rooms[s_state.selected_room];
  if (!room->on || room->brightness != value) s_touch_dirty = true;
  room->on = true;
  room->brightness = (uint8_t)value;
  mark_dirty();
}

static void touch_handler(const TouchEvent *event, void *context) {
  (void)context;
  if (!event || !s_canvas || s_state.companion != COMPANION_READY ||
      !s_state.room_count) return;
  GRect bounds = layer_get_bounds(s_canvas);
  GPoint point = GPoint(event->x, event->y);

  if (event->type == TouchEvent_Touchdown) {
    s_touch_started_at = clock_ms();
    s_touch_last_at = s_touch_started_at;
    s_touch_suppressed = false;
    s_touch_dirty = false;
    s_touch_initial_mode = s_state.touch_mode;
  } else if (event->type == TouchEvent_PositionUpdate &&
             s_touch_tracking && s_touch_suppressed) {
    s_touch_last = point;
    return;
  } else if (event->type == TouchEvent_Liftoff && s_touch_tracking &&
             (s_touch_suppressed || touch_woke_backlight(clock_ms()))) {
    if (s_state.view != VIEW_CONTROL) {
      *selector_scroll() = s_touch_initial_scroll;
    } else if (s_touch_dirty && s_state.selected_room >= 0 &&
               s_state.selected_room < s_state.room_count) {
      s_state.rooms[s_state.selected_room].on = s_touch_initial_on;
      s_state.rooms[s_state.selected_room].brightness =
        s_touch_initial_brightness;
    }
    s_touch_tracking = false;
    s_touch_active = false;
    s_touch_slider_candidate = false;
    s_touch_axis = TOUCH_AXIS_NONE;
    s_state.touch_mode = s_touch_initial_mode;
    mark_dirty();
    return;
  }

  if (s_state.view != VIEW_CONTROL) {
    if (event->type == TouchEvent_Touchdown) {
      cancel_selector_scroll();
      s_touch_tracking = true;
      s_touch_start = point;
      s_touch_last = point;
      s_touch_axis = TOUCH_AXIS_NONE;
      s_touch_initial_scroll = *selector_scroll();
      s_touch_velocity = 0;
      return;
    }
    if (!s_touch_tracking) return;
    if (event->type == TouchEvent_PositionUpdate) {
      int total_dx = point.x - s_touch_start.x;
      int total_dy = point.y - s_touch_start.y;
      if (s_touch_axis == TOUCH_AXIS_NONE &&
          (abs(total_dx) >= 9 || abs(total_dy) >= 9)) {
        s_state.touch_mode = true;
        s_touch_axis = abs(total_dx) > abs(total_dy) ?
                       TOUCH_AXIS_HORIZONTAL : TOUCH_AXIS_VERTICAL;
      }
      if (s_touch_axis == TOUCH_AXIS_VERTICAL) {
        int delta = s_touch_last.y - point.y;
        if (delta) {
          uint32_t now = clock_ms();
          uint32_t elapsed = now - s_touch_last_at;
          if (elapsed) {
            int instantaneous = delta * 1000 / (int)elapsed;
            s_touch_velocity = s_touch_velocity ?
              (s_touch_velocity * 2 + instantaneous) / 3 : instantaneous;
          }
          set_selector_scroll(*selector_scroll() + delta);
          s_touch_last_at = now;
          mark_dirty();
        }
      }
      s_touch_last = point;
      return;
    }
    if (event->type != TouchEvent_Liftoff) return;
    s_touch_tracking = false;
    s_state.touch_mode = true;
    int dx = point.x - s_touch_start.x;
    int dy = point.y - s_touch_start.y;
    if (dx >= 34 &&
        (s_touch_axis == TOUCH_AXIS_HORIZONTAL ||
         (s_touch_axis == TOUCH_AXIS_NONE && abs(dx) > abs(dy) + 8))) {
      back_click(NULL, NULL);
    } else if (s_touch_axis == TOUCH_AXIS_VERTICAL ||
               (abs(dy) >= 22 && abs(dy) > abs(dx))) {
      int final_delta = s_touch_last.y - point.y;
      if (final_delta) {
        uint32_t now = clock_ms();
        uint32_t elapsed = now - s_touch_last_at;
        if (elapsed) s_touch_velocity = final_delta * 1000 / (int)elapsed;
        set_selector_scroll(*selector_scroll() + final_delta);
      } else if (s_touch_axis == TOUCH_AXIS_NONE) {
        uint32_t elapsed = clock_ms() - s_touch_started_at;
        if (elapsed) s_touch_velocity = -dy * 1000 / (int)elapsed;
      }
      start_selector_scroll();
      mark_dirty();
    } else if (abs(dx) <= 14 && abs(dy) <= 14) {
      int index = ui_selector_index_at_y(
        bounds, &s_state, s_state.view == VIEW_SCENES,
        s_transition, point.y);
      if (index >= 0) {
        s_state.previous_cursor = index;
        s_state.cursor = index;
        select_click(NULL, NULL);
      }
    }
    return;
  }
  if (s_state.pending_action) return;

  GRect track = ui_brightness_track(bounds, &s_state, s_transition);
  GRect hit = GRect(track.origin.x - 12, track.origin.y - 24,
                    track.size.w + 24, track.size.h + 48);
  if (event->type == TouchEvent_Touchdown) {
    s_touch_tracking = true;
    s_touch_start = point;
    s_touch_active = false;
    s_touch_slider_candidate = false;
    s_touch_dirty = false;
    if (s_state.focus == FOCUS_LIGHT && s_transition >= 450 &&
        point_in_rect(point, hit)) {
      HuebleRoom *room = &s_state.rooms[s_state.selected_room];
      s_touch_slider_candidate = true;
      s_touch_initial_on = room->on;
      s_touch_initial_brightness = room->brightness;
    }
    return;
  }
  if (!s_touch_tracking) return;
  if (event->type == TouchEvent_PositionUpdate) {
    if (s_touch_active) {
      update_touch_brightness(event->x);
    } else if (s_touch_slider_candidate) {
      int dx = event->x - s_touch_start.x;
      int dy = event->y - s_touch_start.y;
      if (abs(dx) >= 10 || abs(dy) >= 10) {
        if (abs(dy) > abs(dx)) {
          // Lock vertically: leave brightness untouched and allow the gesture
          // to change workspace focus on liftoff.
          s_touch_slider_candidate = false;
        } else {
          s_touch_slider_candidate = false;
          s_touch_active = true;
          update_touch_brightness(event->x);
        }
      }
    }
    return;
  }
  if (event->type != TouchEvent_Liftoff) return;
  s_touch_tracking = false;
  s_state.touch_mode = true;
  if (s_touch_slider_candidate) {
    int final_dx = event->x - s_touch_start.x;
    int final_dy = event->y - s_touch_start.y;
    s_touch_slider_candidate = false;
    if (abs(final_dy) < 10 || abs(final_dy) <= abs(final_dx)) {
      // A tap or horizontal gesture on the track is a direct brightness
      // change; vertical movement remains available to workspace navigation.
      s_touch_active = true;
      update_touch_brightness(event->x);
    }
  }
  if (s_touch_active) {
    update_touch_brightness(event->x);
    s_touch_active = false;
    if (!s_touch_dirty) return;
    s_pending_command = COMMAND_BRIGHTNESS;
    s_state.pending_action = send_command(
      COMMAND_BRIGHTNESS,
      s_state.rooms[s_state.selected_room].brightness);
    if (!s_state.pending_action) {
      s_pending_command = 0;
      s_state.rooms[s_state.selected_room].on = s_touch_initial_on;
      s_state.rooms[s_state.selected_room].brightness =
        s_touch_initial_brightness;
      vibes_double_pulse();
    } else {
      ensure_animation();
    }
    mark_dirty();
    return;
  }

  int dx = point.x - s_touch_start.x;
  int dy = point.y - s_touch_start.y;
  if (abs(dy) >= 28 && abs(dy) > abs(dx) + 8) {
    if (dy < 0 && s_state.focus < FOCUS_SCENE)
      set_focus((ControlFocus)(s_state.focus + 1));
    else if (dy > 0 && s_state.focus > FOCUS_ROOM)
      set_focus((ControlFocus)(s_state.focus - 1));
    return;
  }
  if (abs(dx) > 14 || abs(dy) > 14) return;

  GRect room_row = ui_workspace_row(bounds, &s_state, s_transition,
                                     FOCUS_ROOM);
  GRect light_row = ui_workspace_row(bounds, &s_state, s_transition,
                                      FOCUS_LIGHT);
  GRect scene_row = ui_workspace_row(bounds, &s_state, s_transition,
                                      FOCUS_SCENE);
  if (point_in_rect(point, room_row)) {
    set_focus(FOCUS_ROOM);
    select_click(NULL, NULL);
  } else if (point_in_rect(point, scene_row)) {
    set_focus(FOCUS_SCENE);
    select_click(NULL, NULL);
  } else if (point_in_rect(point, light_row)) {
    GRect toggle = ui_power_toggle_rect(bounds, &s_state, s_transition);
    if (s_state.focus == FOCUS_LIGHT && s_transition >= 350 &&
        point_in_rect(point, toggle)) {
      select_click(NULL, NULL);
    } else {
      set_focus(FOCUS_LIGHT);
    }
  }
}

static void main_canvas_update(Layer *layer, GContext *ctx) {
  ui_draw_view(ctx, layer_get_bounds(layer), &s_state, VIEW_CONTROL,
               s_phase, s_transition, s_feedback);
}

static void rooms_canvas_update(Layer *layer, GContext *ctx) {
  ui_draw_view(ctx, layer_get_bounds(layer), &s_state, VIEW_ROOMS,
               s_phase, s_transition, s_feedback);
}

static void scenes_canvas_update(Layer *layer, GContext *ctx) {
  ui_draw_view(ctx, layer_get_bounds(layer), &s_state, VIEW_SCENES,
               s_phase, s_transition, s_feedback);
}

static Layer *create_canvas(Window *window, LayerUpdateProc update_proc) {
  Layer *root = window_get_root_layer(window);
  Layer *canvas = layer_create(layer_get_bounds(root));
  layer_set_update_proc(canvas, update_proc);
  layer_add_child(root, canvas);
  return canvas;
}

static void main_window_load(Window *window) {
  s_main_canvas = create_canvas(window, main_canvas_update);
}

static void rooms_window_load(Window *window) {
  s_rooms_canvas = create_canvas(window, rooms_canvas_update);
}

static void scenes_window_load(Window *window) {
  s_scenes_canvas = create_canvas(window, scenes_canvas_update);
}

static void main_window_appear(Window *window) {
  (void)window;
  s_canvas = s_main_canvas;
}

static void rooms_window_appear(Window *window) {
  (void)window;
  s_canvas = s_rooms_canvas;
}

static void scenes_window_appear(Window *window) {
  (void)window;
  s_canvas = s_scenes_canvas;
}

static void main_window_unload(Window *window) {
  (void)window;
  if (s_canvas == s_main_canvas) s_canvas = NULL;
  layer_destroy(s_main_canvas);
  s_main_canvas = NULL;
}

static void rooms_window_unload(Window *window) {
  (void)window;
  if (s_canvas == s_rooms_canvas) s_canvas = s_main_canvas;
  layer_destroy(s_rooms_canvas);
  s_rooms_canvas = NULL;
}

static void scenes_window_unload(Window *window) {
  (void)window;
  if (s_canvas == s_scenes_canvas) s_canvas = s_main_canvas;
  layer_destroy(s_scenes_canvas);
  s_scenes_canvas = NULL;
}

static void startup(void *context) {
  (void)context;
  send_command(COMMAND_BOOT, s_state.selected_room);
  if (s_state.phone_connected) schedule_phone_timeout();
}

static void init(void) {
  int selected_room;
  char selected_name[HUEBLE_NAME_LENGTH];
  storage_load_selection(&selected_room, selected_name, sizeof(selected_name));
  app_state_init(&s_state, selected_room, selected_name);
  s_state.focus = (ControlFocus)storage_load_focus();
  s_state.previous_focus = s_state.focus;
  s_state.phone_connected = connection_service_peek_pebble_app_connection();
  ui_init();

  app_message_register_inbox_received(inbox_received);
  app_message_register_outbox_failed(outbox_failed);
  app_message_open(768, 128);
  connection_service_subscribe((ConnectionHandlers) {
    .pebble_app_connection_handler = connection_changed
  });
  touch_service_subscribe(touch_handler, NULL);
  backlight_service_subscribe(backlight_handler);

  s_main_window = window_create();
  window_set_background_color(s_main_window, GColorBlack);
  window_set_click_config_provider(s_main_window, click_config);
  window_set_window_handlers(s_main_window, (WindowHandlers) {
    .load = main_window_load,
    .appear = main_window_appear,
    .unload = main_window_unload
  });

  s_rooms_window = window_create();
  window_set_background_color(s_rooms_window, GColorBlack);
  window_set_click_config_provider(s_rooms_window, click_config);
  window_set_window_handlers(s_rooms_window, (WindowHandlers) {
    .load = rooms_window_load,
    .appear = rooms_window_appear,
    .unload = rooms_window_unload
  });

  s_scenes_window = window_create();
  window_set_background_color(s_scenes_window, GColorBlack);
  window_set_click_config_provider(s_scenes_window, click_config);
  window_set_window_handlers(s_scenes_window, (WindowHandlers) {
    .load = scenes_window_load,
    .appear = scenes_window_appear,
    .unload = scenes_window_unload
  });

  window_stack_push(s_main_window, true);
  ensure_animation();
  app_timer_register(400, startup, NULL);
}

static void deinit(void) {
  if (s_animation_timer) app_timer_cancel(s_animation_timer);
#ifdef HUEBLE_ENABLE_DEMO
  if (s_demo_timer) app_timer_cancel(s_demo_timer);
#endif
  cancel_selector_scroll();
  cancel_phone_timeout();
  touch_service_unsubscribe();
  backlight_service_unsubscribe();
  connection_service_unsubscribe();
  ui_deinit();
  window_destroy(s_scenes_window);
  window_destroy(s_rooms_window);
  window_destroy(s_main_window);
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}
