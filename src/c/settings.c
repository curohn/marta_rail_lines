#include "settings.h"
#include "network.h"
#include <pebble.h>

static Window *s_settings_window;
static StatusBarLayer *s_status_bar;
static TextLayer *s_title_layer;
static TextLayer *s_instruction_layer;
static TextLayer *s_current_key_layer;
static TextLayer *s_status_layer;
static TextLayer *s_help_layer;

static SettingsUpdateCallback s_update_callback = NULL;
static int s_current_char_index = 0;
static char s_new_api_key[64] = "";
static bool s_editing_mode = false;

// Character input for API key
static const char* s_input_chars = "0123456789abcdef-ABCDEF";
static int s_current_char_pos = 0;

static void update_display(void);
static void save_api_key(void);

// Button handlers
static void settings_up_click_handler(ClickRecognizerRef recognizer, void *context) {
  if (!s_editing_mode) {
    // Start editing mode
    s_editing_mode = true;
    s_current_char_index = 0;
    s_current_char_pos = 0;
    memset(s_new_api_key, 0, sizeof(s_new_api_key));
    update_display();
  } else {
    // Navigate through characters
    s_current_char_pos = (s_current_char_pos + 1) % strlen(s_input_chars);
    update_display();
  }
}

static void settings_down_click_handler(ClickRecognizerRef recognizer, void *context) {
  if (!s_editing_mode) {
    // Clear API key
    set_api_key("");
    text_layer_set_text(s_status_layer, "API key cleared");
    if (s_update_callback) s_update_callback();
  } else {
    // Navigate through characters (backwards)
    s_current_char_pos = (s_current_char_pos - 1 + strlen(s_input_chars)) % strlen(s_input_chars);
    update_display();
  }
}

static void settings_select_click_handler(ClickRecognizerRef recognizer, void *context) {
  if (!s_editing_mode) {
    // Exit settings
    window_stack_pop(true);
  } else {
    // Add current character to API key
    if (s_current_char_index < (int)(sizeof(s_new_api_key) - 1)) {
      s_new_api_key[s_current_char_index] = s_input_chars[s_current_char_pos];
      s_current_char_index++;
      s_new_api_key[s_current_char_index] = '\0';
      update_display();
    }
  }
}

static void settings_select_long_click_handler(ClickRecognizerRef recognizer, void *context) {
  if (s_editing_mode) {
    if (strlen(s_new_api_key) >= 36) { // UUID length
      save_api_key();
    } else if (strlen(s_new_api_key) > 0) {
      // Backspace
      s_current_char_index--;
      if (s_current_char_index < 0) s_current_char_index = 0;
      s_new_api_key[s_current_char_index] = '\0';
      update_display();
    } else {
      // Cancel editing
      s_editing_mode = false;
      update_display();
    }
  }
}

static void settings_click_config_provider(void *context) {
  window_single_click_subscribe(BUTTON_ID_UP, settings_up_click_handler);
  window_single_click_subscribe(BUTTON_ID_DOWN, settings_down_click_handler);
  window_single_click_subscribe(BUTTON_ID_SELECT, settings_select_click_handler);
  window_long_click_subscribe(BUTTON_ID_SELECT, 1000, settings_select_long_click_handler, NULL);
}

static void save_api_key(void) {
  if (is_valid_api_key(s_new_api_key)) {
    set_api_key(s_new_api_key);
    text_layer_set_text(s_status_layer, "API key saved!");
    s_editing_mode = false;
    if (s_update_callback) s_update_callback();
  } else {
    text_layer_set_text(s_status_layer, "Invalid API key format");
  }
  update_display();
}

static void update_display(void) {
  const char* current_key = get_stored_api_key();
  
  if (!s_editing_mode) {
    // Display current key status
    if (strlen(current_key) > 0) {
      static char key_display[50];
      snprintf(key_display, sizeof(key_display), "Key: %.8s...%.8s", 
               current_key, current_key + strlen(current_key) - 8);
      text_layer_set_text(s_current_key_layer, key_display);
      
      if (is_valid_api_key(current_key)) {
        text_layer_set_text(s_status_layer, "Valid API key set");
      } else {
        text_layer_set_text(s_status_layer, "Invalid API key");
      }
    } else {
      text_layer_set_text(s_current_key_layer, "No API key set");
      text_layer_set_text(s_status_layer, "Configure key for live data");
    }
    
    text_layer_set_text(s_help_layer, "UP: Edit key\nDOWN: Clear key\nSELECT: Exit");
  } else {
    // Display editing interface
    static char edit_display[70];
    static char help_text[100];
    
    snprintf(edit_display, sizeof(edit_display), "Enter: %s%c", 
             s_new_api_key, s_input_chars[s_current_char_pos]);
    text_layer_set_text(s_current_key_layer, edit_display);
    
    snprintf(help_text, sizeof(help_text), 
             "UP/DOWN: Char (%c)\nSELECT: Add char\nLONG: %s", 
             s_input_chars[s_current_char_pos],
             (strlen(s_new_api_key) >= 36) ? "Save" : "Backspace");
    text_layer_set_text(s_help_layer, help_text);
    
    if (strlen(s_new_api_key) >= 36) {
      text_layer_set_text(s_status_layer, "Ready to save!");
    } else {
      static char progress[30];
      snprintf(progress, sizeof(progress), "Progress: %d/36", (int)strlen(s_new_api_key));
      text_layer_set_text(s_status_layer, progress);
    }
  }
}

static void settings_window_load(Window *window) {
  Layer *window_layer = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(window_layer);
  
  // Status bar
  s_status_bar = status_bar_layer_create();
  layer_add_child(window_layer, status_bar_layer_get_layer(s_status_bar));
  
  // Title
  s_title_layer = text_layer_create(GRect(0, 16, bounds.size.w, 20));
  text_layer_set_text(s_title_layer, "MARTA Settings");
  text_layer_set_text_alignment(s_title_layer, GTextAlignmentCenter);
  text_layer_set_font(s_title_layer, fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD));
  layer_add_child(window_layer, text_layer_get_layer(s_title_layer));
  
  // Instructions
  s_instruction_layer = text_layer_create(GRect(5, 40, bounds.size.w - 10, 25));
  text_layer_set_text(s_instruction_layer, "Configure your MARTA API key:");
  text_layer_set_font(s_instruction_layer, fonts_get_system_font(FONT_KEY_GOTHIC_14));
  layer_add_child(window_layer, text_layer_get_layer(s_instruction_layer));
  
  // Current key display
  s_current_key_layer = text_layer_create(GRect(5, 70, bounds.size.w - 10, 40));
  text_layer_set_font(s_current_key_layer, fonts_get_system_font(FONT_KEY_GOTHIC_14));
  text_layer_set_overflow_mode(s_current_key_layer, GTextOverflowModeWordWrap);
  layer_add_child(window_layer, text_layer_get_layer(s_current_key_layer));
  
  // Status
  s_status_layer = text_layer_create(GRect(5, 115, bounds.size.w - 10, 20));
  text_layer_set_font(s_status_layer, fonts_get_system_font(FONT_KEY_GOTHIC_14));
  text_layer_set_text_alignment(s_status_layer, GTextAlignmentCenter);
  layer_add_child(window_layer, text_layer_get_layer(s_status_layer));
  
  // Help text
  s_help_layer = text_layer_create(GRect(5, 140, bounds.size.w - 10, bounds.size.h - 145));
  text_layer_set_font(s_help_layer, fonts_get_system_font(FONT_KEY_GOTHIC_14));
  text_layer_set_overflow_mode(s_help_layer, GTextOverflowModeWordWrap);
  layer_add_child(window_layer, text_layer_get_layer(s_help_layer));
  
  update_display();
}

static void settings_window_unload(Window *window) {
  status_bar_layer_destroy(s_status_bar);
  text_layer_destroy(s_title_layer);
  text_layer_destroy(s_instruction_layer);
  text_layer_destroy(s_current_key_layer);
  text_layer_destroy(s_status_layer);
  text_layer_destroy(s_help_layer);
}

void settings_window_push(void) {
  if (!s_settings_window) {
    settings_window_init();
  }
  window_stack_push(s_settings_window, true);
}

void settings_window_init(void) {
  s_settings_window = window_create();
  window_set_click_config_provider(s_settings_window, settings_click_config_provider);
  window_set_window_handlers(s_settings_window, (WindowHandlers) {
    .load = settings_window_load,
    .unload = settings_window_unload,
  });
}

void settings_window_deinit(void) {
  if (s_settings_window) {
    window_destroy(s_settings_window);
    s_settings_window = NULL;
  }
}

void settings_set_update_callback(SettingsUpdateCallback callback) {
  s_update_callback = callback;
}
