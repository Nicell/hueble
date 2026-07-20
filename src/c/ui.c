#include "ui.h"

#include <stdio.h>
#include <string.h>

typedef struct {
  GFont tiny;
  GFont label;
  GFont body;
  GFont body_bold;
  GFont list;
  GFont list_bold;
  GFont title;
  GFont focus_title;
  GFont number;
  GFont percent;
} UiFonts;

static UiFonts s_fonts;
static int s_number_cell_width;

#define PALETTE_CACHE_ENTRIES (HUEBLE_MAX_SCENES * 2)
typedef struct {
  bool used;
  const HuebleScene *scene;
  int width;
  uint8_t color_count;
  uint32_t colors[HUEBLE_SCENE_COLORS];
  GBitmap *bitmap;
} PaletteCache;

static PaletteCache s_palette_cache[PALETTE_CACHE_ENTRIES];
static int s_palette_cache_next;

static GColor accent(void) { return GColorCyan; }
static GColor muted(void) { return GColorLightGray; }

void ui_init(void) {
  s_fonts.tiny = fonts_get_system_font(FONT_KEY_GOTHIC_14);
  s_fonts.label = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);
  s_fonts.body = fonts_get_system_font(FONT_KEY_GOTHIC_18);
  s_fonts.body_bold = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
  s_fonts.list = fonts_get_system_font(FONT_KEY_GOTHIC_24);
  s_fonts.list_bold = fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD);
  s_fonts.title = fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD);
  s_fonts.focus_title = fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD);
  s_fonts.number = fonts_get_system_font(FONT_KEY_BITHAM_42_BOLD);
  s_fonts.percent = fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD);
  s_number_cell_width = 0;
  for (char digit = '0'; digit <= '9'; digit++) {
    char value[] = {digit, '\0'};
    GSize size = graphics_text_layout_get_content_size(
      value, s_fonts.number, GRect(0, 0, 48, 55),
      GTextOverflowModeWordWrap, GTextAlignmentCenter);
    if (size.w > s_number_cell_width) s_number_cell_width = size.w;
  }
  if (s_number_cell_width > 3) s_number_cell_width -= 1;
}

void ui_deinit(void) {
  for (int index = 0; index < PALETTE_CACHE_ENTRIES; index++) {
    if (s_palette_cache[index].bitmap)
      gbitmap_destroy(s_palette_cache[index].bitmap);
    s_palette_cache[index].bitmap = NULL;
    s_palette_cache[index].used = false;
  }
}

static void text(GContext *ctx, const char *value, GFont font, GColor color,
                 GRect rect, GTextAlignment alignment) {
  graphics_context_set_text_color(ctx, color);
  graphics_draw_text(ctx, value ? value : "", font, rect,
                     GTextOverflowModeTrailingEllipsis, alignment, NULL);
}

static void draw_spinner(GContext *ctx, GPoint center, uint16_t phase) {
  const int radius = 25;
  graphics_context_set_stroke_color(ctx, GColorDarkGray);
  graphics_context_set_stroke_width(ctx, 2);
  graphics_draw_circle(ctx, center, radius);

  // A single clockwise comet reads more clearly than a ring of competing dots.
  int32_t head_angle = (uint32_t)phase * 2;
  for (int trail = 2; trail >= 0; trail--) {
    int32_t angle = head_angle - trail * TRIG_MAX_ANGLE / 18;
    GPoint point = GPoint(center.x + sin_lookup(angle) * radius / TRIG_MAX_RATIO,
                         center.y - cos_lookup(angle) * radius / TRIG_MAX_RATIO);
    graphics_context_set_fill_color(ctx,
      trail == 0 ? accent() : trail == 1 ? GColorLightGray : GColorDarkGray);
    graphics_fill_circle(ctx, point, trail == 0 ? 5 : trail == 1 ? 3 : 2);
  }
}

static void draw_bridge_shell(GContext *ctx, GPoint center, GColor ring_color) {
  GRect body = GRect(center.x - 34, center.y - 34, 68, 68);

  // Hue Bridge v2: keep only the recognizable rounded-square enclosure.
  graphics_context_set_fill_color(ctx, GColorWhite);
  graphics_fill_rect(ctx, body, 12, GCornersAll);
  graphics_context_set_stroke_color(ctx, GColorLightGray);
  graphics_context_set_stroke_width(ctx, 1);
  graphics_draw_round_rect(ctx, body, 12);

  // The large circular center is the button the user needs to press.
  graphics_context_set_fill_color(ctx, GColorLightGray);
  graphics_fill_circle(ctx, center, 17);
  graphics_context_set_fill_color(ctx, GColorWhite);
  graphics_fill_circle(ctx, center, 14);
  graphics_context_set_stroke_color(ctx, ring_color);
  graphics_context_set_stroke_width(ctx, 3);
  graphics_draw_circle(ctx, center, 15);
}

static void draw_bridge(GContext *ctx, GPoint center, uint16_t phase) {
  int pulse = (sin_lookup(phase) + TRIG_MAX_RATIO) * 9 /
              (2 * TRIG_MAX_RATIO);
  draw_bridge_shell(ctx, center, accent());

  // Draw the animated ripple last so the opaque bridge cannot cover it.
  graphics_context_set_stroke_color(ctx, accent());
  graphics_context_set_stroke_width(ctx, pulse < 5 ? 3 : 2);
  graphics_draw_circle(ctx, center, 19 + pulse);
}

static GPoint point_between(GPoint from, GPoint to, int progress) {
  if (progress < 0) progress = 0;
  if (progress > 1000) progress = 1000;
  return GPoint(from.x + (to.x - from.x) * progress / 1000,
                from.y + (to.y - from.y) * progress / 1000);
}

static void draw_bridge_connected(GContext *ctx, GPoint center,
                                  uint16_t phase, uint16_t progress) {
  int pulse = (sin_lookup(phase) + TRIG_MAX_RATIO) * 9 /
              (2 * TRIG_MAX_RATIO);
  draw_bridge_shell(ctx, center, GColorGreen);

  graphics_context_set_stroke_color(ctx, GColorGreen);
  graphics_context_set_stroke_width(ctx, pulse < 5 ? 3 : 2);
  graphics_draw_circle(ctx, center, 19 + pulse);

  GPoint start = GPoint(center.x - 8, center.y);
  GPoint middle = GPoint(center.x - 2, center.y + 6);
  GPoint end = GPoint(center.x + 10, center.y - 8);
  if (progress <= 400) {
    graphics_draw_line(ctx, start,
      point_between(start, middle, progress * 1000 / 400));
  } else {
    graphics_draw_line(ctx, start, middle);
    graphics_draw_line(ctx, middle,
      point_between(middle, end, (progress - 400) * 1000 / 600));
  }
}

static const char *onboarding_title(CompanionState state) {
  switch (state) {
    case COMPANION_SEARCHING: return "Finding Hue";
    case COMPANION_PRESS_LINK: return "Connect Hue";
    case COMPANION_CONNECTING: return "Bridge connected";
    case COMPANION_SYNCING: return "Loading your home";
    case COMPANION_READY: return "Ready";
    case COMPANION_ERROR: return "Couldn't connect";
    default: return "Hue + Pebble";
  }
}

static void draw_onboarding(GContext *ctx, GRect bounds,
                            const AppState *state, uint16_t phase,
                            uint16_t transition) {
  int center_x = bounds.size.w / 2;
  text(ctx, onboarding_title(state->companion), s_fonts.title, GColorWhite,
       GRect(12, PBL_IF_ROUND_ELSE(20, 8), bounds.size.w - 24, 32),
       GTextAlignmentCenter);

  GPoint center = GPoint(center_x, bounds.size.h / 2 - 3);
  if (state->companion == COMPANION_PRESS_LINK) {
    draw_bridge(ctx, center, phase);
  } else if (state->companion == COMPANION_CONNECTING) {
    draw_bridge_connected(ctx, center, phase, transition);
  } else if (state->companion == COMPANION_ERROR) {
    graphics_context_set_stroke_color(ctx, GColorRed);
    graphics_context_set_stroke_width(ctx, 4);
    graphics_draw_circle(ctx, center, 25);
    graphics_draw_line(ctx, GPoint(center.x - 10, center.y - 10),
                       GPoint(center.x + 10, center.y + 10));
    graphics_draw_line(ctx, GPoint(center.x + 10, center.y - 10),
                       GPoint(center.x - 10, center.y + 10));
  } else {
    draw_spinner(ctx, center, phase);
  }

  const char *instruction = state->status;
  if (state->companion == COMPANION_PRESS_LINK)
    instruction = "Press the glowing\ncenter button";
  else if (state->companion == COMPANION_CONNECTING)
    instruction = "Nice. Loading\nyour home now";
  else if (state->companion == COMPANION_SYNCING)
    instruction = "Getting your rooms\nand scenes";
  int instruction_bottom = state->companion == COMPANION_ERROR ? 76 : 62;
  text(ctx, instruction, s_fonts.body, muted(),
       GRect(PBL_IF_ROUND_ELSE(25, 10), bounds.size.h - instruction_bottom,
             bounds.size.w - PBL_IF_ROUND_ELSE(50, 20), 42),
       GTextAlignmentCenter);
  if (state->companion == COMPANION_ERROR)
    text(ctx, "Select to retry", s_fonts.label, accent(),
         GRect(8, bounds.size.h - 24, bounds.size.w - 16, 20),
         GTextAlignmentCenter);
}

typedef struct {
  GRect rows[3];
} WorkspaceLayout;

static int ease_out(uint16_t progress) {
  int remaining = 1000 - (progress > 1000 ? 1000 : progress);
  return 1000 - remaining * remaining / 1000 * remaining / 1000;
}

static void focus_heights(ControlFocus focus, int available, int heights[3]) {
#ifdef PBL_ROUND
  static const int round_weights[3][3] = {
    {118, 50, 48}, {44, 128, 44}, {40, 50, 126}
  };
  const int (*weights)[3] = round_weights;
#else
  static const int rect_weights[3][3] = {
    {120, 60, 40}, {44, 136, 40}, {44, 44, 132}
  };
  const int (*weights)[3] = rect_weights;
#endif
  int total = weights[focus][0] + weights[focus][1] + weights[focus][2];
  heights[0] = weights[focus][0] * available / total;
  heights[1] = weights[focus][1] * available / total;
  heights[2] = available - heights[0] - heights[1];
}

static WorkspaceLayout workspace_layout(GRect bounds, const AppState *state,
                                        uint16_t transition) {
  WorkspaceLayout layout;
  int top_padding = 0;
  int bottom_padding = 0;
  int available = bounds.size.h - top_padding - bottom_padding;
  int from[3];
  int to[3];
  focus_heights(state->previous_focus, available, from);
  focus_heights(state->focus, available, to);
  int progress = ease_out(transition);
  int y = top_padding;
  for (int index = 0; index < 3; index++) {
    int height = from[index] + (to[index] - from[index]) * progress / 1000;
    if (index == 2) height = bounds.size.h - bottom_padding - y;
    layout.rows[index] = GRect(0, y, bounds.size.w, height);
    y += height;
  }
  return layout;
}

GRect ui_workspace_row(GRect bounds, const AppState *state,
                       uint16_t transition, ControlFocus focus) {
  WorkspaceLayout layout = workspace_layout(bounds, state, transition);
  return layout.rows[focus];
}

GRect ui_power_toggle_rect(GRect bounds, const AppState *state,
                           uint16_t transition) {
  GRect row = ui_workspace_row(bounds, state, transition, FOCUS_LIGHT);
  return GRect(PBL_IF_ROUND_ELSE(30, 18), row.origin.y + 40,
               PBL_IF_ROUND_ELSE(66, 58), PBL_IF_ROUND_ELSE(34, 30));
}

GRect ui_brightness_track(GRect bounds, const AppState *state,
                          uint16_t transition) {
  WorkspaceLayout layout = workspace_layout(bounds, state, transition);
  GRect row = layout.rows[FOCUS_LIGHT];
  int margin = PBL_IF_ROUND_ELSE(30, 22);
  int y = row.origin.y + PBL_IF_ROUND_ELSE(row.size.h * 64 / 100,
                                           row.size.h - 43);
  return GRect(margin, y, bounds.size.w - margin * 2,
               PBL_IF_ROUND_ELSE(11, 4));
}

static void draw_separator(GContext *ctx, GRect bounds, int y, GColor color,
                           bool notch_down) {
  int margin = 0;
  int center = bounds.size.w / 2;
  graphics_context_set_stroke_color(ctx, color);
  graphics_context_set_stroke_width(ctx, 1);
  graphics_draw_line(ctx, GPoint(margin, y), GPoint(center - 7, y));
  graphics_draw_line(ctx, GPoint(center + 7, y),
                     GPoint(bounds.size.w - margin, y));
  int direction = notch_down ? 1 : -1;
  graphics_draw_line(ctx, GPoint(center - 7, y),
                     GPoint(center, y + direction * 6));
  graphics_draw_line(ctx, GPoint(center, y + direction * 6),
                     GPoint(center + 7, y));
}

static uint8_t color_channel(uint32_t color, int shift) {
  return (color >> shift) & 0xff;
}

static uint8_t interpolate_channel(uint8_t from, uint8_t to,
                                   int numerator, int denominator) {
  return from + ((int)to - from) * numerator / denominator;
}

static uint8_t dither_channel(uint8_t value, uint8_t threshold) {
  int lower = value / 85;
  int remainder = value - lower * 85;
  if (lower < 3 && remainder * 16 > threshold * 85) lower++;
  return lower * 85;
}

static bool palette_cache_matches(const PaletteCache *cache,
                                  const HuebleScene *scene, int width) {
  int count = scene ? scene->color_count : 0;
  if (!cache->used || !cache->bitmap || cache->scene != scene ||
      cache->width != width ||
      cache->color_count != count) return false;
  for (int index = 0; index < count; index++)
    if (cache->colors[index] != scene->colors[index]) return false;
  return true;
}

static GBitmap *create_palette_bitmap(const HuebleScene *scene, int width) {
  static const uint8_t bayer[4][4] = {
    {0, 8, 2, 10}, {12, 4, 14, 6},
    {3, 11, 1, 9}, {15, 7, 13, 5}
  };
  GBitmap *bitmap = gbitmap_create_blank(GSize(width, 4), GBitmapFormat8Bit);
  if (!bitmap) return NULL;
  uint8_t *data = gbitmap_get_data(bitmap);
  int stride = gbitmap_get_bytes_per_row(bitmap);
  int count = scene ? scene->color_count : 0;
  if (count > HUEBLE_SCENE_COLORS) count = HUEBLE_SCENE_COLORS;
  for (int x = 0; x < width; x++) {
    if (!count) {
      for (int y = 0; y < 4; y++)
        data[y * stride + x] =
          (((x + y) & 7) ? GColorBlack : GColorDarkGray).argb;
      continue;
    }
    int scaled = count > 1 && width > 1 ?
                 x * (count - 1) * 256 / (width - 1) : 0;
    int from_index = scaled / 256;
    int to_index = from_index + 1 < count ? from_index + 1 : from_index;
    int amount = scaled & 255;
    uint32_t from = scene->colors[from_index];
    uint32_t to = scene->colors[to_index];
    uint8_t red = interpolate_channel(color_channel(from, 16),
      color_channel(to, 16), amount, 255);
    uint8_t green = interpolate_channel(color_channel(from, 8),
      color_channel(to, 8), amount, 255);
    uint8_t blue = interpolate_channel(color_channel(from, 0),
      color_channel(to, 0), amount, 255);
    for (int y = 0; y < 4; y++) {
      uint8_t threshold = bayer[y][x & 3];
      data[y * stride + x] = GColorFromRGB(
        dither_channel(red, threshold),
        dither_channel(green, threshold),
        dither_channel(blue, threshold)).argb;
    }
  }
  return bitmap;
}

static GBitmap *palette_bitmap(const HuebleScene *scene, int width) {
  PaletteCache *entry = NULL;
  for (int index = 0; index < PALETTE_CACHE_ENTRIES; index++) {
    if (palette_cache_matches(&s_palette_cache[index], scene, width))
      return s_palette_cache[index].bitmap;
    if (!entry && !s_palette_cache[index].used) entry = &s_palette_cache[index];
  }
  if (!entry) {
    entry = &s_palette_cache[s_palette_cache_next];
    s_palette_cache_next = (s_palette_cache_next + 1) % PALETTE_CACHE_ENTRIES;
  }
  if (entry->bitmap) gbitmap_destroy(entry->bitmap);
  memset(entry, 0, sizeof(*entry));
  entry->used = true;
  entry->scene = scene;
  entry->width = width;
  entry->color_count = scene ? scene->color_count : 0;
  for (int index = 0; index < entry->color_count; index++)
    entry->colors[index] = scene->colors[index];
  entry->bitmap = create_palette_bitmap(scene, width);
  return entry->bitmap;
}

static void draw_palette_bar(GContext *ctx, const HuebleScene *scene,
                             GRect rect) {
  if (rect.size.w <= 0 || rect.size.h <= 0) return;
  GBitmap *bitmap = palette_bitmap(scene, rect.size.w);
  if (!bitmap) return;
  int y = rect.origin.y;
  int remaining = rect.size.h;
  int phase = y & 3;
  while (remaining > 0) {
    int rows = 4 - phase;
    if (rows > remaining) rows = remaining;
    if (phase == 0 && rows == 4) {
      graphics_draw_bitmap_in_rect(ctx, bitmap,
        GRect(rect.origin.x, y, rect.size.w, 4));
    } else {
      GBitmap *slice = gbitmap_create_as_sub_bitmap(
        bitmap, GRect(0, phase, rect.size.w, rows));
      if (slice) {
        graphics_draw_bitmap_in_rect(ctx, slice,
          GRect(rect.origin.x, y, rect.size.w, rows));
        gbitmap_destroy(slice);
      }
    }
    y += rows;
    remaining -= rows;
    phase = 0;
  }
}

static const HuebleScene *current_scene(const AppState *state) {
  int index = app_state_current_scene(state);
  return index >= 0 ? &state->scenes[index] : NULL;
}

static void compact_room_label(GContext *ctx, const char *name, GRect row) {
  int maximum = row.size.w - PBL_IF_ROUND_ELSE(50, 32);
  GSize size = graphics_text_layout_get_content_size(
    name, s_fonts.body, GRect(0, 0, maximum, 25),
    GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);
  int name_width = size.w > maximum ? maximum : size.w;
  int total_width = name_width + 18;
  int x = row.origin.x + (row.size.w - total_width) / 2;
  int y = row.origin.y + row.size.h / 2 - 12;
  text(ctx, name, s_fonts.body, GColorWhite,
       GRect(x, y, name_width + 2, 25), GTextAlignmentLeft);
  text(ctx, ">", s_fonts.body, muted(),
       GRect(x + name_width + 7, y, 11, 25), GTextAlignmentLeft);
}

static void draw_tabular_value(GContext *ctx, const char *value,
                               int right, int top) {
  int length = strlen(value);
  int x = right - length * s_number_cell_width;
  for (int index = 0; index < length; index++) {
    char digit[] = {value[index], '\0'};
    int optical_offset = value[index] == '1' ? 2 : 0;
    if (length == 3 && index == 0) optical_offset = 4;
    int draw_padding = 4;
    text(ctx, digit, s_fonts.number, GColorWhite,
         GRect(x + index * s_number_cell_width - draw_padding + optical_offset,
               top, s_number_cell_width + draw_padding * 2, 55),
         GTextAlignmentCenter);
  }
}

static void draw_room_row(GContext *ctx, GRect row, const HuebleRoom *room,
                          bool expanded, uint16_t reveal) {
  if (!expanded || reveal < 225) {
    compact_room_label(ctx, room->name, row);
    return;
  }
  text(ctx, "Room", s_fonts.label, accent(),
       GRect(12, row.origin.y + 13, row.size.w - 24, 19),
       GTextAlignmentCenter);
  if (reveal >= 350)
    text(ctx, room->name, s_fonts.focus_title, GColorWhite,
         GRect(PBL_IF_ROUND_ELSE(16, 12), row.origin.y + 43,
               row.size.w - PBL_IF_ROUND_ELSE(32, 24), 37),
         GTextAlignmentCenter);
  if (reveal >= 550)
    text(ctx, "Change room  >", s_fonts.body_bold, accent(),
         GRect(16, row.origin.y + 91, row.size.w - 32, 29),
         GTextAlignmentCenter);
}

static void draw_light_row(GContext *ctx, GRect bounds, GRect row,
                           const HuebleRoom *room, bool expanded,
                           const AppState *state, uint16_t transition,
                           uint16_t phase, uint16_t feedback) {
  char status[28];
  if (room->on)
    snprintf(status, sizeof(status), "Light  ·  On  ·  %u%%",
             room->brightness);
  else
    snprintf(status, sizeof(status), "Light  ·  Off");
  if (!expanded || transition < 225) {
    text(ctx, status, s_fonts.body, muted(),
         GRect(PBL_IF_ROUND_ELSE(16, 9),
               row.origin.y + row.size.h / 2 - 12,
               row.size.w - PBL_IF_ROUND_ELSE(32, 18), 25),
         GTextAlignmentCenter);
    return;
  }
  text(ctx, "Light", s_fonts.label, accent(),
       GRect(12, row.origin.y + 8, row.size.w - 24, 19),
       GTextAlignmentCenter);
  if (transition >= 350) {
    GRect toggle = ui_power_toggle_rect(bounds, state, transition);
    graphics_context_set_fill_color(ctx, room->on ? accent() : GColorDarkGray);
    graphics_fill_rect(ctx, toggle, toggle.size.h / 2, GCornersAll);
    graphics_context_set_stroke_color(ctx, room->on ? accent() : muted());
    graphics_context_set_stroke_width(ctx, 2);
    graphics_draw_round_rect(ctx, toggle, toggle.size.h / 2);
    int knob_radius = toggle.size.h / 2 - 5;
    int left_x = toggle.origin.x + toggle.size.h / 2;
    int right_x = toggle.origin.x + toggle.size.w - toggle.size.h / 2;
    int from_x = state->toggle_from_on ? right_x : left_x;
    int to_x = state->toggle_to_on ? right_x : left_x;
    int toggle_progress = ease_out(state->toggle_progress);
    int knob_x = state->toggle_progress < 1000 ?
      from_x + (to_x - from_x) * toggle_progress / 1000 :
      (room->on ? right_x : left_x);
    graphics_context_set_fill_color(ctx, GColorWhite);
    graphics_fill_circle(ctx,
      GPoint(knob_x, toggle.origin.y + toggle.size.h / 2), knob_radius);
    char value[5];
    snprintf(value, sizeof(value), "%u", room->brightness);
    GSize percent_size = graphics_text_layout_get_content_size(
      "%", s_fonts.percent, GRect(0, 0, 50, 42),
      GTextOverflowModeWordWrap, GTextAlignmentLeft);
    int percent_width = percent_size.w + 3;
    int percent_right = bounds.size.w - PBL_IF_ROUND_ELSE(30, 10);
    int percent_x = percent_right - percent_width;
    draw_tabular_value(ctx, value, percent_x - 2, row.origin.y + 27);
    text(ctx, "%", s_fonts.percent, GColorWhite,
         GRect(percent_x, row.origin.y + 38, percent_width, 40),
         GTextAlignmentLeft);
  }
  GRect track = ui_brightness_track(bounds, state, transition);
  int brightness = room->brightness;
  if (brightness < 1) brightness = 1;
  if (brightness > 100) brightness = 100;
  int thumb_x = track.origin.x +
                (track.size.w - 1) * (brightness - 1) / 99;
  if (transition >= 450) {
    graphics_context_set_fill_color(ctx, GColorDarkGray);
    graphics_fill_rect(ctx, track, track.size.h / 2, GCornersAll);
    if (room->on) {
      graphics_context_set_fill_color(ctx, accent());
      graphics_fill_rect(ctx, GRect(track.origin.x, track.origin.y,
        thumb_x - track.origin.x + 1, track.size.h),
        track.size.h / 2, GCornersAll);
    }
    int pulse = state->pending_action ?
      (sin_lookup(phase) + TRIG_MAX_RATIO) * 2 / (2 * TRIG_MAX_RATIO) : 0;
    graphics_context_set_fill_color(ctx, GColorWhite);
    int track_center = track.origin.y + track.size.h / 2;
    graphics_fill_circle(ctx, GPoint(thumb_x, track_center), 9 + pulse);
    graphics_context_set_stroke_color(ctx, room->on ? accent() : muted());
    graphics_context_set_stroke_width(ctx, 2);
    graphics_draw_circle(ctx, GPoint(thumb_x, track_center), 10 + pulse);
    if (feedback) {
      int ring = 10 + (1000 - feedback) * 8 / 1000;
      graphics_context_set_stroke_color(ctx,
        state->action_failed ? GColorRed : accent());
      graphics_context_set_stroke_width(ctx, 1);
      graphics_draw_circle(ctx, GPoint(thumb_x, track_center), ring);
    }
  }
  if (transition >= 600)
    text(ctx, "Select to toggle",
         s_fonts.body, muted(),
         GRect(20, track.origin.y + track.size.h + 10,
               bounds.size.w - 40, 25), GTextAlignmentCenter);
}

static void draw_scene_row(GContext *ctx, GRect row,
                           const HuebleScene *scene, bool has_scenes,
                           bool expanded,
                           uint16_t reveal) {
  const char *name = scene ? scene->name : has_scenes ? "Choose" : "No scenes";
  if (!expanded || reveal < 225) {
    char label[HUEBLE_NAME_LENGTH + 16];
    snprintf(label, sizeof(label), "Scene  ·  %s  >", name);
    text(ctx, label, s_fonts.body, muted(),
         GRect(PBL_IF_ROUND_ELSE(25, 8), row.origin.y + 5,
               row.size.w - PBL_IF_ROUND_ELSE(50, 16), 25),
         GTextAlignmentCenter);
    int bar_width = row.size.w;
    int bar_height = PBL_IF_ROUND_ELSE(20, 10);
    draw_palette_bar(ctx, scene,
      GRect((row.size.w - bar_width) / 2,
            row.origin.y + row.size.h - bar_height, bar_width, bar_height));
    return;
  }
  text(ctx, "Scene", s_fonts.label, accent(),
       GRect(12, row.origin.y + 5, row.size.w - 24, 19),
       GTextAlignmentCenter);
  if (reveal >= 350) {
    char label[HUEBLE_NAME_LENGTH + 4];
    snprintf(label, sizeof(label), "%s  >", name);
    text(ctx, label, s_fonts.focus_title, GColorWhite,
         GRect(PBL_IF_ROUND_ELSE(26, 12), row.origin.y + 27,
               row.size.w - PBL_IF_ROUND_ELSE(52, 24), 39),
         GTextAlignmentCenter);
  }
  int bar_width = row.size.w;
  int full_height = row.size.h - 69;
  int collapsed_height = PBL_IF_ROUND_ELSE(20, 10);
  if (full_height < collapsed_height) full_height = collapsed_height;
  int bar_height = collapsed_height;
  if (reveal >= 750) bar_height = full_height;
  else if (reveal > 225)
    bar_height += (full_height - collapsed_height) *
                  (reveal - 225) / 525;
  int bar_y = row.origin.y + row.size.h - bar_height;
  if (bar_height > 0)
    draw_palette_bar(ctx, scene,
      GRect((row.size.w - bar_width) / 2,
            bar_y, bar_width, bar_height));
}

static void draw_control(GContext *ctx, GRect bounds, const AppState *state,
                         uint16_t phase, uint16_t transition,
                         uint16_t feedback) {
  if (!state->room_count || state->selected_room >= state->room_count) {
    text(ctx, "No rooms", s_fonts.title, GColorWhite,
         GRect(10, bounds.size.h / 2 - 20, bounds.size.w - 20, 32),
         GTextAlignmentCenter);
    return;
  }
  const HuebleRoom *room = &state->rooms[state->selected_room];
  WorkspaceLayout layout = workspace_layout(bounds, state, transition);
  draw_room_row(ctx, layout.rows[FOCUS_ROOM], room,
                state->focus == FOCUS_ROOM, transition);
  draw_light_row(ctx, bounds, layout.rows[FOCUS_LIGHT], room,
                 state->focus == FOCUS_LIGHT,
                 state, transition,
                 phase, feedback);
  draw_scene_row(ctx, layout.rows[FOCUS_SCENE], current_scene(state),
                 app_state_visible_scene_count(state) > 0,
                 state->focus == FOCUS_SCENE, transition);
  for (int index = 0; index < 2; index++) {
    int y = layout.rows[index].origin.y + layout.rows[index].size.h;
    bool active_boundary = state->focus == index || state->focus == index + 1;
    draw_separator(ctx, bounds, y,
                   active_boundary ? accent() : GColorDarkGray,
                   state->focus == index);
  }
}

static int clamp_int(int value, int minimum, int maximum) {
  if (value < minimum) return minimum;
  if (value > maximum) return maximum;
  return value;
}

static int selector_pitch(bool scenes) {
  // Four large scene targets or five large room targets fill Gabbro's usable
  // height. These are touch controls first, not a data-density exercise.
  return scenes ? PBL_IF_ROUND_ELSE(57, 49) : PBL_IF_ROUND_ELSE(44, 39);
}

static int selector_header_height(void) {
  return PBL_IF_ROUND_ELSE(32, 29);
}

static int selector_scroll(const AppState *state, bool scenes) {
  return scenes ? state->scene_scroll_px : state->room_scroll_px;
}

int ui_selector_scroll_limit(GRect bounds, const AppState *state,
                             bool scenes) {
  int count = scenes ? app_state_visible_scene_count(state) : state->room_count;
  int content = count * selector_pitch(scenes);
  int viewport = bounds.size.h - selector_header_height();
  return content > viewport ? content - viewport : 0;
}

int ui_selector_scroll_for_cursor(GRect bounds, const AppState *state,
                                  bool scenes, int cursor) {
  int pitch = selector_pitch(scenes);
  int scroll = selector_scroll(state, scenes);
  int viewport = bounds.size.h - selector_header_height();
  int row_top = cursor * pitch;
  if (row_top < scroll) scroll = row_top;
  else if (row_top + pitch > scroll + viewport)
    scroll = row_top + pitch - viewport;
  return clamp_int(scroll, 0, ui_selector_scroll_limit(bounds, state, scenes));
}

static int selector_row_inset(bool scenes) {
  if (scenes) return 0;
  return PBL_IF_ROUND_ELSE(20, 6);
}

static int selector_item_center(const AppState *state, int visible,
                                bool scenes) {
  return selector_header_height() + visible * selector_pitch(scenes) +
         selector_pitch(scenes) / 2 - selector_scroll(state, scenes);
}

int ui_selector_index_at_y(GRect bounds, const AppState *state,
                           bool scenes, uint16_t transition, int y) {
  (void)transition;
  int count = scenes ? app_state_visible_scene_count(state) : state->room_count;
  if (!count || y < selector_header_height() || y >= bounds.size.h) return -1;
  int content_y = y - selector_header_height() + selector_scroll(state, scenes);
  int index = content_y / selector_pitch(scenes);
  return index >= 0 && index < count ? index : -1;
}

static void draw_list(GContext *ctx, GRect bounds, const AppState *state,
                      bool scenes, uint16_t transition) {
  int count = scenes ? app_state_visible_scene_count(state) : state->room_count;
  if (!count) {
    text(ctx, scenes ? "No scenes for this room" : "No rooms found",
         s_fonts.body, muted(), GRect(20, bounds.size.h / 2 - 20,
         bounds.size.w - 40, 50), GTextAlignmentCenter);
    return;
  }
  int cursor = clamp_int(state->cursor, 0, count - 1);
  int previous = clamp_int(state->previous_cursor, 0, count - 1);
  int progress = ease_out(transition);
  int pitch = selector_pitch(scenes);
  int visual_cursor = progress < 500 ? previous : cursor;
  int active_scene = scenes ? app_state_current_scene(state) : -1;
  if (!state->touch_mode && !scenes) {
    int previous_center = selector_item_center(state, previous, scenes);
    int current_center = selector_item_center(state, cursor, scenes);
    int selection_center = previous_center +
                           (current_center - previous_center) * progress / 1000;
    int inset = selector_row_inset(scenes);
    GRect selection = GRect(inset, selection_center - pitch / 2 + 1,
                            bounds.size.w - inset * 2, pitch - 2);
    graphics_context_set_fill_color(ctx, GColorDarkGray);
    graphics_fill_rect(ctx, selection, scenes ? 0 : 8,
                       scenes ? GCornerNone : GCornersAll);
  }

  for (int visible = 0; visible < count; visible++) {
    int item_center = selector_item_center(state, visible, scenes);
    int row_top = item_center - pitch / 2;
    if (row_top + pitch <= selector_header_height() ||
        row_top >= bounds.size.h) continue;
    int inset = selector_row_inset(scenes);
    GRect row = GRect(inset, row_top, bounds.size.w - inset * 2, pitch);
    int actual = scenes ? app_state_scene_at(state, visible) : visible;
    const char *name = scenes ? state->scenes[actual].name :
                                state->rooms[actual].name;
    bool selected_visual = !state->touch_mode && visible == visual_cursor;
    if (scenes) {
      draw_palette_bar(ctx, &state->scenes[actual],
                       GRect(0, row.origin.y, bounds.size.w, pitch));

      GFont plate_font = selected_visual ? s_fonts.body_bold : s_fonts.body;
      GSize name_size = graphics_text_layout_get_content_size(
        name, plate_font, GRect(0, 0, 160, 28),
        GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter);
      int plate_width = name_size.w + 28;
      if (plate_width < 76) plate_width = 76;
      if (plate_width > 160) plate_width = 160;
      GRect plate = GRect((bounds.size.w - plate_width) / 2,
                          row.origin.y + (pitch - 28) / 2,
                          plate_width, 28);
      graphics_context_set_fill_color(ctx, selected_visual ?
                                            GColorDarkGray : GColorBlack);
      graphics_fill_rect(ctx, plate, 14, GCornersAll);
      if (selected_visual) {
        graphics_context_set_stroke_color(ctx, accent());
        graphics_context_set_stroke_width(ctx, 2);
        graphics_draw_round_rect(ctx, plate, 14);
      }
      text(ctx, name, plate_font, GColorWhite,
           GRect(plate.origin.x + 11, plate.origin.y + 1,
                 plate.size.w - 22, plate.size.h - 1), GTextAlignmentCenter);
      if (actual == active_scene) {
        graphics_context_set_fill_color(ctx, accent());
        graphics_fill_circle(ctx, GPoint(plate.origin.x + 10,
                                         plate.origin.y + 14), 3);
      }
    } else {
      text(ctx, name, selected_visual ? s_fonts.list_bold : s_fonts.list,
           selected_visual || actual == state->selected_room ?
             GColorWhite : muted(),
           GRect(PBL_IF_ROUND_ELSE(50, 18), row.origin.y + 5,
                 bounds.size.w - PBL_IF_ROUND_ELSE(100, 52), pitch - 5),
           GTextAlignmentCenter);
      if (actual == state->selected_room) {
        graphics_context_set_fill_color(ctx, accent());
        graphics_fill_circle(ctx, GPoint(PBL_IF_ROUND_ELSE(48, 20),
                                          item_center), 4);
      }
      graphics_context_set_stroke_color(ctx, GColorDarkGray);
      graphics_context_set_stroke_width(ctx, 1);
      graphics_draw_line(ctx, GPoint(0, row_top + pitch - 1),
                         GPoint(bounds.size.w, row_top + pitch - 1));
    }
    if (selected_visual && !scenes) {
      text(ctx, ">", s_fonts.body_bold, accent(),
           GRect(bounds.size.w - PBL_IF_ROUND_ELSE(49, 30),
                 row.origin.y + (scenes ? 1 : 8), 18, 25),
           GTextAlignmentCenter);
    }
  }

  // Rows can scroll underneath the compact fixed title, so paint the header
  // last as a deliberate mask instead of letting labels collide with it.
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_rect(ctx, GRect(0, 0, bounds.size.w,
                                selector_header_height()), 0, GCornerNone);
  text(ctx, scenes ? "Scenes" : "Rooms", s_fonts.title, GColorWhite,
       GRect(18, PBL_IF_ROUND_ELSE(1, -2), bounds.size.w - 36,
             selector_header_height()), GTextAlignmentCenter);
}

void ui_draw_view(GContext *ctx, GRect bounds, const AppState *state,
                  ViewState view, uint16_t phase, uint16_t transition,
                  uint16_t feedback) {
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);
  if (!state->phone_connected) {
    text(ctx, "Phone disconnected", s_fonts.title, GColorWhite,
         GRect(15, bounds.size.h / 2 - 35, bounds.size.w - 30, 35),
         GTextAlignmentCenter);
    text(ctx, "Reconnect Bluetooth", s_fonts.body, muted(),
         GRect(15, bounds.size.h / 2 + 3, bounds.size.w - 30, 30),
         GTextAlignmentCenter);
    return;
  }
  if (state->companion != COMPANION_READY) {
    draw_onboarding(ctx, bounds, state, phase, transition);
  } else if (view == VIEW_ROOMS) {
    draw_list(ctx, bounds, state, false, transition);
  } else if (view == VIEW_SCENES) {
    draw_list(ctx, bounds, state, true, transition);
  } else {
    draw_control(ctx, bounds, state, phase, transition, feedback);
  }
}

void ui_draw(GContext *ctx, GRect bounds, const AppState *state,
             uint16_t phase, uint16_t transition, uint16_t feedback) {
  ui_draw_view(ctx, bounds, state, state->view, phase, transition, feedback);
}
