#pragma once

#include <pebble.h>

// Settings window functions
void settings_window_push(void);
void settings_window_init(void);
void settings_window_deinit(void);

// Settings callbacks
typedef void (*SettingsUpdateCallback)(void);
void settings_set_update_callback(SettingsUpdateCallback callback);
