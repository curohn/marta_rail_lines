#include "network.h"
#include <pebble.h>
#include <string.h>

#define MARTA_API_URL "http://developer.itsmarta.com/RealtimeTrain/RestServiceNextTrain/GetRealtimeArrivals"
#define API_KEY_STORAGE_KEY 1
#define MAX_API_KEY_LENGTH 64

static NetworkStatus s_network_status = NETWORK_STATUS_IDLE;
static ArrivalsCallback s_callback = NULL;
static LocationCallback s_location_callback = NULL;
static char s_api_key[MAX_API_KEY_LENGTH];
static StationArrivals s_current_arrivals;

// Helper function for case-insensitive string comparison
static int str_case_equal(const char* a, const char* b) {
  if (!a || !b) return 0;
  
  while (*a && *b) {
    char ca = (*a >= 'A' && *a <= 'Z') ? (*a + 32) : *a;
    char cb = (*b >= 'A' && *b <= 'Z') ? (*b + 32) : *b;
    if (ca != cb) return 0;
    a++;
    b++;
  }
  return *a == *b;
}

// Parse message type from response
static MartaLine parse_line_from_string(const char* line_str) {
  if (!line_str) return MARTA_LINE_RED;
  
  if (str_case_equal(line_str, "RED")) return MARTA_LINE_RED;
  if (str_case_equal(line_str, "GOLD")) return MARTA_LINE_GOLD;
  if (str_case_equal(line_str, "BLUE")) return MARTA_LINE_BLUE;
  if (str_case_equal(line_str, "GREEN")) return MARTA_LINE_GREEN;
  
  return MARTA_LINE_RED; // Default
}

// Parse responses from JavaScript
static void parse_response(DictionaryIterator *iter) {
  // Check message type
  Tuple *message_type_tuple = dict_find(iter, MESSAGE_KEY_message_type);
  if (!message_type_tuple) {
    // No response from API - signal failure to fall back to schedules
    s_network_status = NETWORK_STATUS_FAILED;
    
    if (s_callback) {
      s_callback(NULL); // Signal failure - will use schedules
    }
    return;
  }
  
  const char* message_type = message_type_tuple->value->cstring;
  
  if (strcmp(message_type, "arrivals_success") == 0) {
    // Parse real arrivals data
    Tuple *count_tuple = dict_find(iter, MESSAGE_KEY_arrival_count);
    if (count_tuple) {
      int count = count_tuple->value->int32;
      s_current_arrivals.arrival_count = (count > 8) ? 8 : count;
      
      // Parse each arrival
      for (int i = 0; i < s_current_arrivals.arrival_count; i++) {
        // Get destination
        Tuple *dest_tuple = dict_find(iter, MESSAGE_KEY_dest_0 + i);
        if (dest_tuple) {
          strncpy(s_current_arrivals.arrivals[i].destination, 
                  dest_tuple->value->cstring, 
                  sizeof(s_current_arrivals.arrivals[i].destination) - 1);
        }
        
        // Get time
        Tuple *time_tuple = dict_find(iter, MESSAGE_KEY_time_0 + i);
        if (time_tuple) {
          strncpy(s_current_arrivals.arrivals[i].time_str, 
                  time_tuple->value->cstring, 
                  sizeof(s_current_arrivals.arrivals[i].time_str) - 1);
        }
        
        // Get direction first
        Tuple *dir_tuple = dict_find(iter, MESSAGE_KEY_dir_0 + i);
        if (dir_tuple) {
          const char* dir_str = dir_tuple->value->cstring;
          s_current_arrivals.arrivals[i].direction = dir_str[0]; // First character (N, S, E, W)
        } else {
          s_current_arrivals.arrivals[i].direction = '?'; // Default if not provided
        }
        
        // Get line
        Tuple *line_tuple = dict_find(iter, MESSAGE_KEY_line_0 + i);
        if (line_tuple) {
          s_current_arrivals.arrivals[i].line = parse_line_from_string(line_tuple->value->cstring);
        }
      }
      
      s_current_arrivals.last_updated = time(NULL);
      s_network_status = NETWORK_STATUS_SUCCESS;
    }
  } else if (strcmp(message_type, "arrivals_error") == 0) {
    s_network_status = NETWORK_STATUS_FAILED;
  } else if (strcmp(message_type, "location_response") == 0) {
    // Handle GPS location response
    Tuple *lat_tuple = dict_find(iter, 10005);  // Use numeric key for latitude
    Tuple *lng_tuple = dict_find(iter, 10006);  // Use numeric key for longitude
    
    if (lat_tuple && lng_tuple && s_location_callback) {
      float lat = lat_tuple->value->int32 / 1000000.0f;  // Convert from Pebble format
      float lng = lng_tuple->value->int32 / 1000000.0f;
      s_location_callback(lat, lng);
    }
    return; // Don't call arrivals callback for location updates
  } else if (strcmp(message_type, "config_update") == 0) {
    // Handle API key update
    Tuple *api_key_tuple = dict_find(iter, MESSAGE_KEY_api_key);
    if (api_key_tuple) {
      set_api_key(api_key_tuple->value->cstring);
    }
    return; // Don't call callback for config updates
  }
  
  if (s_callback) {
    s_callback(s_network_status == NETWORK_STATUS_SUCCESS ? &s_current_arrivals : NULL);
  }
}

// Handle successful HTTP response
static void http_success_callback(DictionaryIterator *iter, void *context) {
  APP_LOG(APP_LOG_LEVEL_INFO, "HTTP request successful");
  parse_response(iter);
}

// Handle failed HTTP outbox
static void outbox_failed_callback(DictionaryIterator *iterator, AppMessageResult reason, void *context) {
  APP_LOG(APP_LOG_LEVEL_WARNING, "Outbox failed: %d", reason);
  s_network_status = NETWORK_STATUS_FAILED;
  
  if (s_callback) {
    s_callback(NULL); // Signal failure
  }
}

// Handle dropped messages
static void http_dropped_callback(AppMessageResult reason, void *context) {
  APP_LOG(APP_LOG_LEVEL_WARNING, "HTTP request dropped: %d", reason);
  s_network_status = NETWORK_STATUS_FAILED;
  
  if (s_callback) {
    s_callback(NULL); // Signal failure
  }
}

void network_init(void) {
  // Initialize AppMessage for communication with PebbleKit JS
  app_message_register_inbox_received(http_success_callback);
  app_message_register_inbox_dropped(http_dropped_callback);
  app_message_register_outbox_failed(outbox_failed_callback);
  
  const int inbox_size = 1024;
  const int outbox_size = 1024;
  app_message_open(inbox_size, outbox_size);
  
  // Load stored API key 
  if (persist_exists(API_KEY_STORAGE_KEY)) {
    persist_read_string(API_KEY_STORAGE_KEY, s_api_key, sizeof(s_api_key));
  } else {
    // No API key stored - user needs to set one through the watch interface
    strncpy(s_api_key, "d561a89d-a8ed-4ede-b852-b17f75d35ffd", sizeof(s_api_key) - 1); s_api_key[sizeof(s_api_key) - 1] = '\0';
  }
  
  APP_LOG(APP_LOG_LEVEL_INFO, "Network initialized");
}

void network_deinit(void) {
  app_message_deregister_callbacks();
}

void request_station_arrivals(const char* station_id, const char* api_key, ArrivalsCallback callback) {
  if (!station_id || !callback) return;
  
  s_callback = callback;
  s_network_status = NETWORK_STATUS_REQUESTING;
  
  // Send message to PebbleKit JS to make HTTP request
  DictionaryIterator *iter;
  AppMessageResult result = app_message_outbox_begin(&iter);
  
  if (result == APP_MSG_OK) {
    // Use provided API key or stored one
    const char* key_to_use = api_key ? api_key : s_api_key;
    
    dict_write_cstring(iter, MESSAGE_KEY_dummy, "request_arrivals");
    dict_write_cstring(iter, MESSAGE_KEY_station_id, station_id);
    dict_write_cstring(iter, MESSAGE_KEY_api_key, key_to_use);
    
    result = app_message_outbox_send();
    
    if (result != APP_MSG_OK) {
      APP_LOG(APP_LOG_LEVEL_ERROR, "Failed to send outbox message: %d", result);
      s_network_status = NETWORK_STATUS_FAILED;
      callback(NULL);
    }
  } else {
    APP_LOG(APP_LOG_LEVEL_ERROR, "Failed to prepare outbox: %d", result);
    s_network_status = NETWORK_STATUS_FAILED;
    callback(NULL);
  }
}

void request_gps_location(LocationCallback callback) {
  if (!callback) return;
  
  s_location_callback = callback;
  
  // Send message to PebbleKit JS to get GPS location
  DictionaryIterator *iter;
  AppMessageResult result = app_message_outbox_begin(&iter);
  
  if (result == APP_MSG_OK) {
    dict_write_cstring(iter, MESSAGE_KEY_dummy, "get_location");
    
    result = app_message_outbox_send();
    
    if (result != APP_MSG_OK) {
      APP_LOG(APP_LOG_LEVEL_ERROR, "Failed to send GPS request: %d", result);
    }
  } else {
    APP_LOG(APP_LOG_LEVEL_ERROR, "Failed to prepare GPS request: %d", result);
  }
}

NetworkStatus get_network_status(void) {
  return s_network_status;
}

void set_api_key(const char* api_key) {
  if (api_key && strlen(api_key) < MAX_API_KEY_LENGTH) {
    strncpy(s_api_key, api_key, sizeof(s_api_key));
    persist_write_string(API_KEY_STORAGE_KEY, s_api_key);
  }
}

const char* get_stored_api_key(void) {
  return s_api_key;
}
