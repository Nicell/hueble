#pragma once

#include <stddef.h>

void storage_load_selection(int *index, char *name, size_t name_size);
void storage_save_selection(int index, const char *name);
int storage_load_focus(void);
void storage_save_focus(int focus);
