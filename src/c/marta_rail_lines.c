#include <pebble.h>
#include "marta_data.h"
#include "network.h"
#include "settings.h"
#include "timetable.h"

// App state
static Window *s_main_window;
static StatusBarLayer *s_status_bar;
static TextLayer *s_logo_layer;
static TextLayer *s_station_layer;
static TextLayer *s_arrival_layers[4];
static Layer *s_line_layers[4];
static TextLayer *s_status_layer;
static AppTimer *s_refresh_timer;
static AppTimer *s_api_timeout_timer;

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

// Custom drawing for line color indicators
static void line_layer_update_proc(Layer *layer, GContext *ctx) {
  GRect bounds = layer_get_bounds(layer);
  
  // Get layer index to determine which line color to show
  int layer_index = -1;
  for (int i = 0; i < 4; i++) {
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
    update_display();
    refresh_data(); // Get data for new station
    APP_LOG(APP_LOG_LEVEL_INFO, "Switched to closest station: %d (%s)", 
            closest_station, MARTA_STATIONS[closest_station].name);
  }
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
  
  update_display();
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
    // Show API data
    for (int i = 0; i < 4; i++) {
      if (i < s_current_arrivals.arrival_count) {
        TrainArrival *arrival = &s_current_arrivals.arrivals[i];
        
        // Format: "N 3 min" (color swatch shown separately)
        static char arrival_text[32];
        snprintf(arrival_text, sizeof(arrival_text), "%c %s", 
                 arrival->direction, 
                 arrival->time_str);
        
        text_layer_set_text(s_arrival_layers[i], arrival_text);
        layer_set_hidden(text_layer_get_layer(s_arrival_layers[i]), false);
        layer_set_hidden(s_line_layers[i], false);
      } else {
        text_layer_set_text(s_arrival_layers[i], "");
        layer_set_hidden(text_layer_get_layer(s_arrival_layers[i]), true);
        layer_set_hidden(s_line_layers[i], true);
      }
    }
  } else {
    // No data available - show error message
    text_layer_set_text(s_arrival_layers[0], "No API response");
    layer_set_hidden(text_layer_get_layer(s_arrival_layers[0]), false);
    layer_set_hidden(s_line_layers[0], true);
    
    text_layer_set_text(s_arrival_layers[1], "Check API key");
    layer_set_hidden(text_layer_get_layer(s_arrival_layers[1]), false);
    layer_set_hidden(s_line_layers[1], true);
    
    // Hide the other layers
    for (int i = 2; i < 4; i++) {
      text_layer_set_text(s_arrival_layers[i], "");
      layer_set_hidden(text_layer_get_layer(s_arrival_layers[i]), true);
      layer_set_hidden(s_line_layers[i], true);
    }
  }
  
  // Update status
  if (s_data_loaded) {
    static char status_text[60];
    time_t age = time(NULL) - s_last_refresh;
    
    // Show data source and GPS status
    NetworkStatus net_status = get_network_status();
    const char* source = (net_status == NETWORK_STATUS_SUCCESS) ? "API" : "Error";
    const char* gps_status = s_location_found ? "GPS" : "Default";
    
    snprintf(status_text, sizeof(status_text), "%s %ds | %s", source, (int)age, gps_status);
    text_layer_set_text(s_status_layer, status_text);
  } else {
    const char* gps_status = s_location_found ? "GPS: Found" : "GPS: Searching";
    static char loading_text[40];
    snprintf(loading_text, sizeof(loading_text), "Loading...\n%s", gps_status);
    text_layer_set_text(s_status_layer, loading_text);
  }
}

static void main_window_load(Window *window) {
  Layer *window_layer = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(window_layer);
  
  // Set white background
  window_set_background_color(window, GColorWhite);
  
  // Status bar with white theme
  s_status_bar = status_bar_layer_create();
  #ifdef PBL_COLOR
    status_bar_layer_set_colors(s_status_bar, GColorWhite, GColorBlack);
  #endif
  layer_add_child(window_layer, status_bar_layer_get_layer(s_status_bar));
  
  // MARTA text header with official colors
  s_logo_layer = text_layer_create(GRect(0, 20, bounds.size.w, 30));
  text_layer_set_text(s_logo_layer, "MARTA");
  text_layer_set_text_alignment(s_logo_layer, GTextAlignmentCenter);
  text_layer_set_font(s_logo_layer, fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD));
  #ifdef PBL_COLOR
    text_layer_set_text_color(s_logo_layer, GColorPictonBlue);  // Official MARTA Blue
  #else
    text_layer_set_text_color(s_logo_layer, GColorBlack);
  #endif
  text_layer_set_background_color(s_logo_layer, GColorClear);
  layer_add_child(window_layer, text_layer_get_layer(s_logo_layer));
  
  // Station name
  s_station_layer = text_layer_create(GRect(0, 50, bounds.size.w, 30));
  text_layer_set_text(s_station_layer, "Five Points");
  text_layer_set_text_alignment(s_station_layer, GTextAlignmentCenter);
  text_layer_set_font(s_station_layer, fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD));
  text_layer_set_text_color(s_station_layer, GColorBlack);
  text_layer_set_background_color(s_station_layer, GColorClear);
  layer_add_child(window_layer, text_layer_get_layer(s_station_layer));
  
  // Arrival lines (4 trains)
  for (int i = 0; i < 4; i++) {
    int y = 85 + (i * 25);
    
    // Line color indicator
    s_line_layers[i] = layer_create(GRect(5, y, 10, 20));
    layer_set_update_proc(s_line_layers[i], line_layer_update_proc);
    layer_add_child(window_layer, s_line_layers[i]);
    
    // Arrival text
    s_arrival_layers[i] = text_layer_create(GRect(20, y, bounds.size.w - 25, 20));
    text_layer_set_font(s_arrival_layers[i], fonts_get_system_font(FONT_KEY_GOTHIC_14));
    text_layer_set_text_alignment(s_arrival_layers[i], GTextAlignmentLeft);
    text_layer_set_text_color(s_arrival_layers[i], GColorBlack);
    text_layer_set_background_color(s_arrival_layers[i], GColorClear);
    layer_add_child(window_layer, text_layer_get_layer(s_arrival_layers[i]));
  }
  
  // Status
  s_status_layer = text_layer_create(GRect(0, bounds.size.h - 35, bounds.size.w, 30));
  text_layer_set_text(s_status_layer, "Loading...\nLong press: Settings");
  text_layer_set_text_alignment(s_status_layer, GTextAlignmentCenter);
  text_layer_set_font(s_status_layer, fonts_get_system_font(FONT_KEY_GOTHIC_14));
  text_layer_set_text_color(s_status_layer, GColorDarkGray);
  text_layer_set_background_color(s_status_layer, GColorClear);
  layer_add_child(window_layer, text_layer_get_layer(s_status_layer));
}

static void main_window_unload(Window *window) {
  // Destroy text layers
  text_layer_destroy(s_logo_layer);
  text_layer_destroy(s_station_layer);
  text_layer_destroy(s_status_layer);
  
  for (int i = 0; i < 4; i++) {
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
  timetable_init();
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
