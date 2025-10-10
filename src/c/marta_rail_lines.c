#include <pebble.h>
#include "marta_data.h"
#include "network.h"
#include "settings.h"

// Layout constants
#define HEADER_HEIGHT 40
#define FOOTER_HEIGHT 18
#define MAX_TRAINS 8  // Maximum possible trains to allocate

// App state
static Window *s_main_window;
static StatusBarLayer *s_status_bar;
static TextLayer *s_logo_layer;
static TextLayer *s_station_layer;
static TextLayer *s_arrival_layers[MAX_TRAINS];
static Layer *s_line_layers[MAX_TRAINS];
static TextLayer *s_status_layer;
static AppTimer *s_refresh_timer;
static AppTimer *s_api_timeout_timer;

// Dynamic layout
static int s_max_visible_trains = 4;
static int s_train_item_height = 20;
static int s_trains_start_y = 0;

// Loading screen
static bool s_loading_mode = true;
static Layer *s_loading_background_layer;
static TextLayer *s_loading_title_layer;
static TextLayer *s_loading_status_layer;
static AppTimer *s_loading_animation_timer;
static int s_loading_dots = 0;

static StationArrivals s_current_arrivals;
static int s_current_station_index = -1;
static bool s_data_loaded = false;
static time_t s_last_refresh = 0;

// GPS location tracking
static float s_user_lat = 33.7537; // Default to Five Points coordinates
static float s_user_lon = -84.3915;
static bool s_location_found = false;

// Forward declarations
static void update_display(void);
static void refresh_data(void);
static void arrivals_callback(StationArrivals* arrivals);
static void show_loading_screen(void);
static void show_main_screen(void);
static void loading_animation_timer_callback(void *context);
static void check_ready_for_main_screen(void);
static void calculate_layout(GRect bounds);

// Custom drawing for line color indicators
static void line_layer_update_proc(Layer *layer, GContext *ctx) {
  GRect bounds = layer_get_bounds(layer);
  
  // Get layer index to determine which line color to show
  int layer_index = -1;
  for (int i = 0; i < MAX_TRAINS; i++) {
    if (s_line_layers[i] == layer) {
      layer_index = i;
      break;
    }
  }
  
  if (layer_index >= 0 && layer_index < s_current_arrivals.arrival_count && s_data_loaded) {
    GColor line_color;
    switch (s_current_arrivals.arrivals[layer_index].line) {
      case MARTA_LINE_RED:   line_color = GColorFolly; break;        // Official MARTA Red
      case MARTA_LINE_GOLD:  line_color = GColorRajah; break;        // MARTA Yellow #FDBE43
      case MARTA_LINE_BLUE:  line_color = GColorPictonBlue; break;   // MARTA Blue #0092D0  
      case MARTA_LINE_GREEN: line_color = GColorIslamicGreen; break; // MARTA Green
      default:               line_color = GColorLightGray; break;
    }
    
    // Draw rounded rectangle for modern look
    graphics_context_set_fill_color(ctx, line_color);
    graphics_fill_rect(ctx, bounds, 2, GCornerNone);
    
    // Add subtle border using MARTA brand colors
    graphics_context_set_stroke_color(ctx, GColorBlack);
    graphics_context_set_stroke_width(ctx, 1);
    graphics_draw_rect(ctx, bounds);
  }
}



// Button handlers
static void up_click_handler(ClickRecognizerRef recognizer, void *context) {
  s_current_station_index = (s_current_station_index - 1 + MARTA_STATION_COUNT) % MARTA_STATION_COUNT;
  s_data_loaded = false;
  update_display();
  refresh_data();
}

static void down_click_handler(ClickRecognizerRef recognizer, void *context) {
  s_current_station_index = (s_current_station_index + 1) % MARTA_STATION_COUNT;
  s_data_loaded = false;
  update_display();
  refresh_data();
}

static void select_click_handler(ClickRecognizerRef recognizer, void *context) {
  // Just refresh current station data
  refresh_data();
}

static void select_long_click_handler(ClickRecognizerRef recognizer, void *context) {
  // Open settings window
  settings_window_push();
}

static void click_config_provider(void *context) {
  window_single_click_subscribe(BUTTON_ID_UP, up_click_handler);
  window_single_click_subscribe(BUTTON_ID_DOWN, down_click_handler);
  window_single_click_subscribe(BUTTON_ID_SELECT, select_click_handler);
  window_long_click_subscribe(BUTTON_ID_SELECT, 700, select_long_click_handler, NULL);
}

// Loading screen animation
static void loading_animation_timer_callback(void *context) {
  if (s_loading_mode && s_loading_status_layer) {
    s_loading_dots = (s_loading_dots + 1) % 4;
    
    static char dots[5] = "";
    for (int i = 0; i < s_loading_dots; i++) {
      dots[i] = '.';
    }
    dots[s_loading_dots] = '\0';
    
    static char loading_text[64];
    const char* gps_status = s_location_found ? "Location found" : "Finding location";
    const char* api_status = s_data_loaded ? "Data loaded" : "Loading trains";
    
    snprintf(loading_text, sizeof(loading_text), "%s\n%s%s", gps_status, api_status, dots);
    text_layer_set_text(s_loading_status_layer, loading_text);
    
    // Continue animation
    s_loading_animation_timer = app_timer_register(500, loading_animation_timer_callback, NULL);
  }
}

static void loading_background_update_proc(Layer *layer, GContext *ctx) {
  GRect bounds = layer_get_bounds(layer);
  graphics_context_set_fill_color(ctx, GColorWhite);
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);
}

static void show_loading_screen(void) {
  if (!s_loading_mode) return;
  
  // Show loading background to cover everything
  if (s_loading_background_layer) layer_set_hidden(s_loading_background_layer, false);
  
  // Hide main screen elements
  if (s_logo_layer) layer_set_hidden(text_layer_get_layer(s_logo_layer), true);
  if (s_station_layer) layer_set_hidden(text_layer_get_layer(s_station_layer), true);
  if (s_status_layer) layer_set_hidden(text_layer_get_layer(s_status_layer), true);
  
  for (int i = 0; i < MAX_TRAINS; i++) {
    if (s_arrival_layers[i]) layer_set_hidden(text_layer_get_layer(s_arrival_layers[i]), true);
    if (s_line_layers[i]) layer_set_hidden(s_line_layers[i], true);
  }
  
  // Show loading elements
  if (s_loading_title_layer) layer_set_hidden(text_layer_get_layer(s_loading_title_layer), false);
  if (s_loading_status_layer) layer_set_hidden(text_layer_get_layer(s_loading_status_layer), false);
  
  // Start animation
  if (!s_loading_animation_timer) {
    s_loading_animation_timer = app_timer_register(100, loading_animation_timer_callback, NULL);
  }
}

static void show_main_screen(void) {
  s_loading_mode = false;
  
  // Cancel loading animation
  if (s_loading_animation_timer) {
    app_timer_cancel(s_loading_animation_timer);
    s_loading_animation_timer = NULL;
  }
  
  // Hide loading elements
  if (s_loading_background_layer) layer_set_hidden(s_loading_background_layer, true);
  if (s_loading_title_layer) layer_set_hidden(text_layer_get_layer(s_loading_title_layer), true);
  if (s_loading_status_layer) layer_set_hidden(text_layer_get_layer(s_loading_status_layer), true);
  
  // Show main screen elements
  if (s_logo_layer) layer_set_hidden(text_layer_get_layer(s_logo_layer), false);
  if (s_station_layer) layer_set_hidden(text_layer_get_layer(s_station_layer), false);
  if (s_status_layer) layer_set_hidden(text_layer_get_layer(s_status_layer), false);
  
  // Update main screen display
  update_display();
}

static void check_ready_for_main_screen(void) {
  // Show main screen when we have both location and data
  if (s_loading_mode && s_location_found && s_data_loaded) {
    show_main_screen();
  }
}

// Calculate optimal layout based on screen size
static void calculate_layout(GRect bounds) {
  // Reserve space for status bar (16px), header (40px), footer (18px)
  int status_bar_height = 16;
  int available_height = bounds.size.h - status_bar_height - HEADER_HEIGHT - FOOTER_HEIGHT;
  
  s_trains_start_y = status_bar_height + HEADER_HEIGHT;
  
  // Try different train item heights and see how many fit
  // With GOTHIC_24 font, we need more height per train to avoid cutoff
  if (available_height >= 140) {
    // Large screens (Emery/Diorite) - bigger trains with proper spacing for GOTHIC_24
    s_train_item_height = 28;
    s_max_visible_trains = available_height / s_train_item_height;
    if (s_max_visible_trains > MAX_TRAINS) s_max_visible_trains = MAX_TRAINS;
  } else if (available_height >= 100) {
    // Medium screens (Basalt/Chalk) - adequate height for GOTHIC_24
    s_train_item_height = 26;
    s_max_visible_trains = available_height / s_train_item_height;
    if (s_max_visible_trains > MAX_TRAINS) s_max_visible_trains = MAX_TRAINS;
  } else {
    // Small screens (Aplite) - minimum height needed for GOTHIC_24
    s_train_item_height = 24;
    s_max_visible_trains = available_height / s_train_item_height;
    if (s_max_visible_trains > MAX_TRAINS) s_max_visible_trains = MAX_TRAINS;
  }
  
  // Ensure we show at least 3 trains minimum
  if (s_max_visible_trains < 3) {
    s_max_visible_trains = 3;
    s_train_item_height = available_height / 3;
  }
  
  APP_LOG(APP_LOG_LEVEL_INFO, "Layout: %dx%d screen, %d trains, %dpx each, start_y=%d", 
          bounds.size.w, bounds.size.h, s_max_visible_trains, s_train_item_height, s_trains_start_y);
}

// Handle GPS location response
static void location_received(float lat, float lng) {
  s_user_lat = lat;
  s_user_lon = lng;
  s_location_found = true;
  
  APP_LOG(APP_LOG_LEVEL_INFO, "GPS location received: %.6f, %.6f", 
          (double)s_user_lat, (double)s_user_lon);
  
  // Find closest station
  int closest_station = find_closest_station(s_user_lat, s_user_lon);
  
  if (closest_station != s_current_station_index && closest_station >= 0) {
    s_current_station_index = closest_station;
    s_data_loaded = false; // Reset data for new station
    refresh_data(); // Get data for new station
    APP_LOG(APP_LOG_LEVEL_INFO, "Switched to closest station: %d (%s)", 
            closest_station, MARTA_STATIONS[closest_station].name);
  }
  
  // Check if ready to show main screen
  check_ready_for_main_screen();
}

// Network callbacks
static void arrivals_callback(StationArrivals *arrivals) {
  if (arrivals != NULL) {
    // Use API data
    s_current_arrivals = *arrivals;
    s_data_loaded = true;
    s_last_refresh = time(NULL);
    
    APP_LOG(APP_LOG_LEVEL_INFO, "Received %d arrivals from API", arrivals->arrival_count);
  } else {
    // API failed - no fallback, just indicate no data
    APP_LOG(APP_LOG_LEVEL_INFO, "API failed, no data available");
    s_current_arrivals.arrival_count = 0;
    s_data_loaded = false;
    s_last_refresh = time(NULL);
  }
  
  // Check if ready to show main screen
  check_ready_for_main_screen();
  
  // Update display (either loading screen or main screen)
  if (!s_loading_mode) {
    update_display();
  }
}

// Timeout callback - show error if API takes too long
static void api_timeout_callback(void *context) {
  if (!s_data_loaded) {
    APP_LOG(APP_LOG_LEVEL_INFO, "API timeout, no data available");
    arrivals_callback(NULL); // Trigger error display
  }
}

static void refresh_data(void) {
  if (s_current_station_index < 0 || s_current_station_index >= MARTA_STATION_COUNT) {
    return;
  }
  
  const MartaStation *station = &MARTA_STATIONS[s_current_station_index];
  
  // Reset data loaded flag
  s_data_loaded = false;
  
  // Cancel any existing timeout timer
  if (s_api_timeout_timer) {
    app_timer_cancel(s_api_timeout_timer);
  }
  
  // Set 5-second timeout for API response
  s_api_timeout_timer = app_timer_register(5000, api_timeout_callback, NULL);
  
  // Request arrivals from API
  const char* api_key = get_stored_api_key();
  request_station_arrivals(station->station_id, api_key, arrivals_callback);
  
  update_display();
}

static void update_display(void) {
  if (s_current_station_index < 0 || s_current_station_index >= MARTA_STATION_COUNT) {
    return;
  }
  
  const MartaStation *station = &MARTA_STATIONS[s_current_station_index];
  
  // Update station name
  text_layer_set_text(s_station_layer, station->name);
  
  // Update arrivals display
  if (s_data_loaded && s_current_arrivals.arrival_count > 0) {
    // Show API data up to our maximum visible trains
    for (int i = 0; i < s_max_visible_trains; i++) {
      if (i < s_current_arrivals.arrival_count) {
        TrainArrival *arrival = &s_current_arrivals.arrivals[i];
        
        // Format text based on screen capabilities
        // Use a buffer in the TrainArrival struct to avoid static variable issues
        char *arrival_text = s_current_arrivals.arrival_text_buffers[i];
        
        #ifdef PBL_COLOR
          // Color screens: just show direction and time (color box shows line)
          snprintf(arrival_text, 32, "%c %s", 
                   arrival->direction, 
                   arrival->time_str);
        #else
          // B&W screens: include line color since no colored indicators
          const char* line_name;
          switch (arrival->line) {
            case MARTA_LINE_RED:   line_name = "RED"; break;
            case MARTA_LINE_GOLD:  line_name = "GOLD"; break;
            case MARTA_LINE_BLUE:  line_name = "BLUE"; break;
            case MARTA_LINE_GREEN: line_name = "GREEN"; break;
            default:               line_name = "?"; break;
          }
          snprintf(arrival_text, 32, "%s %c %s", 
                   line_name, arrival->direction, 
                   arrival->time_str);
        #endif
        
        text_layer_set_text(s_arrival_layers[i], arrival_text);
        layer_set_hidden(text_layer_get_layer(s_arrival_layers[i]), false);
        layer_set_hidden(s_line_layers[i], false);
      } else {
        text_layer_set_text(s_arrival_layers[i], "");
        layer_set_hidden(text_layer_get_layer(s_arrival_layers[i]), true);
        layer_set_hidden(s_line_layers[i], true);
      }
    }
    
    // Hide any trains beyond our visible maximum
    for (int i = s_max_visible_trains; i < MAX_TRAINS; i++) {
      text_layer_set_text(s_arrival_layers[i], "");
      layer_set_hidden(text_layer_get_layer(s_arrival_layers[i]), true);
      layer_set_hidden(s_line_layers[i], true);
    }
  } else {
    // No data available - show error message
    text_layer_set_text(s_arrival_layers[0], "No API response");
    layer_set_hidden(text_layer_get_layer(s_arrival_layers[0]), false);
    layer_set_hidden(s_line_layers[0], true);
    
    text_layer_set_text(s_arrival_layers[1], "Check API key");
    layer_set_hidden(text_layer_get_layer(s_arrival_layers[1]), false);
    layer_set_hidden(s_line_layers[1], true);
    
    // Hide the other layers beyond what we show for errors
    for (int i = 2; i < MAX_TRAINS; i++) {
      text_layer_set_text(s_arrival_layers[i], "");
      layer_set_hidden(text_layer_get_layer(s_arrival_layers[i]), true);
      layer_set_hidden(s_line_layers[i], true);
    }
  }
  
  // Update status - just show last updated time
  if (s_data_loaded) {
    static char status_text[32];
    time_t age = time(NULL) - s_last_refresh;
    
    if (age < 60) {
      snprintf(status_text, sizeof(status_text), "Updated %ds ago", (int)age);
    } else {
      int mins = age / 60;
      snprintf(status_text, sizeof(status_text), "Updated %dm ago", mins);
    }
    text_layer_set_text(s_status_layer, status_text);
  } else {
    // This shouldn't show when in loading mode, but just in case
    text_layer_set_text(s_status_layer, "Loading...");
  }
}

static void main_window_load(Window *window) {
  Layer *window_layer = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(window_layer);
  
  // Calculate optimal layout for this screen size
  calculate_layout(bounds);
  
  // Set white background
  window_set_background_color(window, GColorWhite);
  
  // Status bar with white theme
  s_status_bar = status_bar_layer_create();
  #ifdef PBL_COLOR
    status_bar_layer_set_colors(s_status_bar, GColorWhite, GColorBlack);
  #endif
  layer_add_child(window_layer, status_bar_layer_get_layer(s_status_bar));
  
  // Header region - MARTA logo and station name
  s_logo_layer = text_layer_create(GRect(0, 16, bounds.size.w, 16));
  text_layer_set_text(s_logo_layer, "MARTA");
  text_layer_set_text_alignment(s_logo_layer, GTextAlignmentCenter);
  text_layer_set_font(s_logo_layer, fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD));
  #ifdef PBL_COLOR
    text_layer_set_text_color(s_logo_layer, GColorPictonBlue);  // Official MARTA Blue
  #else
    text_layer_set_text_color(s_logo_layer, GColorBlack);
  #endif
  text_layer_set_background_color(s_logo_layer, GColorClear);
  layer_add_child(window_layer, text_layer_get_layer(s_logo_layer));
  
  s_station_layer = text_layer_create(GRect(0, 32, bounds.size.w, 22));
  text_layer_set_text(s_station_layer, "Five Points");
  text_layer_set_text_alignment(s_station_layer, GTextAlignmentCenter);
  text_layer_set_font(s_station_layer, fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD));
  text_layer_set_text_color(s_station_layer, GColorBlack);
  text_layer_set_background_color(s_station_layer, GColorClear);
  layer_add_child(window_layer, text_layer_get_layer(s_station_layer));
  
  // Dynamic train arrival lines - use calculated layout
  for (int i = 0; i < MAX_TRAINS; i++) {
    int y = s_trains_start_y + (i * s_train_item_height);
    
    // Line color indicator - slightly bigger for larger trains
    int indicator_width = (s_train_item_height >= 22) ? 10 : 8;
    int indicator_height = s_train_item_height - 2;
    s_line_layers[i] = layer_create(GRect(5, y, indicator_width, indicator_height));
    layer_set_update_proc(s_line_layers[i], line_layer_update_proc);
    layer_add_child(window_layer, s_line_layers[i]);
    
    // Arrival text - larger font for better readability
    GFont font = fonts_get_system_font(FONT_KEY_GOTHIC_24);
    int text_x = 5 + indicator_width + 3;
    s_arrival_layers[i] = text_layer_create(GRect(text_x, y, bounds.size.w - text_x - 5, s_train_item_height));
    text_layer_set_font(s_arrival_layers[i], font);
    text_layer_set_text_alignment(s_arrival_layers[i], GTextAlignmentLeft);
    text_layer_set_text_color(s_arrival_layers[i], GColorBlack);
    text_layer_set_background_color(s_arrival_layers[i], GColorClear);
    layer_add_child(window_layer, text_layer_get_layer(s_arrival_layers[i]));
    
    // Initially hide trains beyond our calculated maximum
    if (i >= s_max_visible_trains) {
      layer_set_hidden(text_layer_get_layer(s_arrival_layers[i]), true);
      layer_set_hidden(s_line_layers[i], true);
    }
  }
  
  // Footer region - status at bottom
  s_status_layer = text_layer_create(GRect(0, bounds.size.h - FOOTER_HEIGHT, bounds.size.w, FOOTER_HEIGHT));
  text_layer_set_text(s_status_layer, "Loading...");
  text_layer_set_text_alignment(s_status_layer, GTextAlignmentCenter);
  text_layer_set_font(s_status_layer, fonts_get_system_font(FONT_KEY_GOTHIC_14));
  text_layer_set_text_color(s_status_layer, GColorDarkGray);
  text_layer_set_background_color(s_status_layer, GColorClear);
  layer_add_child(window_layer, text_layer_get_layer(s_status_layer));
  
  // Loading screen background - covers entire screen
  s_loading_background_layer = layer_create(bounds);
  layer_set_update_proc(s_loading_background_layer, loading_background_update_proc);
  layer_add_child(window_layer, s_loading_background_layer);
  
  // Loading screen elements - positioned to not overlap with main screen
  s_loading_title_layer = text_layer_create(GRect(0, 50, bounds.size.w, 60));
  text_layer_set_text(s_loading_title_layer, "MARTA\nRail Lines");
  text_layer_set_text_alignment(s_loading_title_layer, GTextAlignmentCenter);
  text_layer_set_font(s_loading_title_layer, fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD));
  #ifdef PBL_COLOR
    text_layer_set_text_color(s_loading_title_layer, GColorPictonBlue);  // Official MARTA Blue
  #else
    text_layer_set_text_color(s_loading_title_layer, GColorBlack);
  #endif
  text_layer_set_background_color(s_loading_title_layer, GColorClear);
  layer_add_child(window_layer, text_layer_get_layer(s_loading_title_layer));
  
  s_loading_status_layer = text_layer_create(GRect(0, 110, bounds.size.w, 40));
  text_layer_set_text(s_loading_status_layer, "Finding location\nLoading trains...");
  text_layer_set_text_alignment(s_loading_status_layer, GTextAlignmentCenter);
  text_layer_set_font(s_loading_status_layer, fonts_get_system_font(FONT_KEY_GOTHIC_14));
  text_layer_set_text_color(s_loading_status_layer, GColorDarkGray);
  text_layer_set_background_color(s_loading_status_layer, GColorClear);
  layer_add_child(window_layer, text_layer_get_layer(s_loading_status_layer));
  
  // Start in loading mode
  show_loading_screen();
}

static void main_window_unload(Window *window) {
  // Cancel loading animation timer
  if (s_loading_animation_timer) {
    app_timer_cancel(s_loading_animation_timer);
    s_loading_animation_timer = NULL;
  }
  
  // Destroy text layers
  text_layer_destroy(s_logo_layer);
  text_layer_destroy(s_station_layer);
  text_layer_destroy(s_status_layer);
  text_layer_destroy(s_loading_title_layer);
  text_layer_destroy(s_loading_status_layer);
  layer_destroy(s_loading_background_layer);
  
  for (int i = 0; i < MAX_TRAINS; i++) {
    text_layer_destroy(s_arrival_layers[i]);
    layer_destroy(s_line_layers[i]);
  }
  
  status_bar_layer_destroy(s_status_bar);
}

static void settings_updated(void) {
  // Refresh data when settings change (API key updated)
  refresh_data();
}

static void timer_callback(void *context) {
  // Refresh data every 30 seconds
  refresh_data();
  s_refresh_timer = app_timer_register(30000, timer_callback, NULL);
}

static void init(void) {
  // Initialize modules
  network_init();
  settings_window_init();
  settings_set_update_callback(settings_updated);
  
  // Set initial station based on GPS coordinates (Five Points default)
  int closest_station = find_closest_station(s_user_lat, s_user_lon);
  s_current_station_index = (closest_station >= 0) ? closest_station : 0;
  
  // Create main window
  s_main_window = window_create();
  window_set_click_config_provider(s_main_window, click_config_provider);
  window_set_window_handlers(s_main_window, (WindowHandlers) {
    .load = main_window_load,
    .unload = main_window_unload,
  });
  
  window_stack_push(s_main_window, true);
  
  // Start refresh timer
  s_refresh_timer = app_timer_register(1000, timer_callback, NULL);
  
  // Request GPS location after a short delay
  app_timer_register(2000, (AppTimerCallback)request_gps_location, location_received);
  
  // Initial data load
  refresh_data();
}

static void deinit(void) {
  settings_window_deinit();
  network_deinit();
  window_destroy(s_main_window);
}

int main(void) {
  init();
  
  APP_LOG(APP_LOG_LEVEL_DEBUG, "MARTA Rail Lines app started");
  app_event_loop();
  
  deinit();
  
  return 0;
}
