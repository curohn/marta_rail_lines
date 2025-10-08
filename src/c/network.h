#pragma once

#include <pebble.h>
#include "marta_data.h"

// Network status
typedef enum {
  NETWORK_STATUS_IDLE,
  NETWORK_STATUS_REQUESTING,
  NETWORK_STATUS_SUCCESS,
  NETWORK_STATUS_FAILED
} NetworkStatus;

// Callback for when train arrivals are received
typedef void (*ArrivalsCallback)(StationArrivals* arrivals);

// Callback for when GPS location is received
typedef void (*LocationCallback)(float lat, float lng);

// Network functions
void network_init(void);
void network_deinit(void);
void request_station_arrivals(const char* station_id, const char* api_key, ArrivalsCallback callback);
void request_gps_location(LocationCallback callback);
NetworkStatus get_network_status(void);
void set_api_key(const char* api_key);
const char* get_stored_api_key(void);
