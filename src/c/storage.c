#include "storage.h"

#include <pebble.h>
#include <string.h>

#define PERSIST_ROOM_INDEX 1
#define PERSIST_ROOM_NAME 2
#define PERSIST_FOCUS 3

void storage_load_selection(int *index, char *name, size_t name_size) {
  if (index) *index = persist_exists(PERSIST_ROOM_INDEX) ?
                      persist_read_int(PERSIST_ROOM_INDEX) : 0;
  if (!name || !name_size) return;
  name[0] = '\0';
  if (persist_exists(PERSIST_ROOM_NAME))
    persist_read_string(PERSIST_ROOM_NAME, name, name_size);
}

void storage_save_selection(int index, const char *name) {
  persist_write_int(PERSIST_ROOM_INDEX, index);
  if (name && name[0]) persist_write_string(PERSIST_ROOM_NAME, name);
}

int storage_load_focus(void) {
  int focus = persist_exists(PERSIST_FOCUS) ?
              persist_read_int(PERSIST_FOCUS) : 1;
  return focus >= 0 && focus <= 2 ? focus : 1;
}

void storage_save_focus(int focus) {
  if (focus >= 0 && focus <= 2) persist_write_int(PERSIST_FOCUS, focus);
}
