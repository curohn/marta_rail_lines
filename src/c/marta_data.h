#pragma once

#include <pebble.h>

// MARTA Line definitions
typedef enum {
  MARTA_LINE_RED = 0,
  MARTA_LINE_GOLD = 1,
  MARTA_LINE_BLUE = 2,
  MARTA_LINE_GREEN = 3,
  MARTA_LINE_COUNT = 4
} MartaLine;

// MARTA Station structure
typedef struct {
  char name[32];
  char station_id[16];
  float latitude;
  float longitude;
  MartaLine lines[2]; // Most stations serve 1-2 lines
  int line_count;
} MartaStation;

// Train arrival information
typedef struct {
  char destination[32];
  char time_str[16]; // "2 min", "Arriving", etc.
  int minutes;
  MartaLine line;
  char direction; // 'N', 'S', 'E', 'W'
} TrainArrival;

// Station arrivals data
typedef struct {
  MartaStation *station;
  TrainArrival arrivals[8]; // Max 8 upcoming trains
  int arrival_count;
  time_t last_updated;
  char arrival_text_buffers[8][32]; // Text buffers for display formatting
} StationArrivals;

// MARTA station database - major stations
extern const MartaStation MARTA_STATIONS[];
extern const int MARTA_STATION_COUNT;

// Line color mapping (implemented as functions for Pebble compatibility)

// Function declarations
float calculate_distance(float lat1, float lon1, float lat2, float lon2);
int find_closest_station(float user_lat, float user_lon);
const char* get_line_name(MartaLine line);
GColor get_line_color(MartaLine line);
bool is_valid_api_key(const char* api_key);
