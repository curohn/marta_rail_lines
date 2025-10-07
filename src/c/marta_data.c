#include "marta_data.h"
#include <string.h>

// Helper to get line color at runtime
GColor get_line_color_impl(int line) {
  switch (line) {
    case MARTA_LINE_RED: return GColorRed;
    case MARTA_LINE_GOLD: return GColorOrange; // Closest to gold
    case MARTA_LINE_BLUE: return GColorBlue;
    case MARTA_LINE_GREEN: return GColorGreen;
    default: return GColorWhite;
  }
}



// MARTA Station Database - Major stations with coordinates
const MartaStation MARTA_STATIONS[] = {
  // Red/Gold Line - North-South
  {"North Springs", "N01", 33.9949, -84.3581, {MARTA_LINE_RED}, 1},
  {"Sandy Springs", "N02", 33.9321, -84.3513, {MARTA_LINE_RED}, 1},
  {"Dunwoody", "N03", 33.9289, -84.3456, {MARTA_LINE_RED}, 1},
  {"Medical Center", "N04", 33.9106, -84.3507, {MARTA_LINE_RED}, 1},
  {"Buckhead", "N05", 33.8476, -84.3668, {MARTA_LINE_RED, MARTA_LINE_GOLD}, 2},
  {"Lindbergh Center", "N06", 33.8225, -84.3693, {MARTA_LINE_RED, MARTA_LINE_GOLD}, 2},
  {"Arts Center", "N07", 33.7892, -84.3871, {MARTA_LINE_RED, MARTA_LINE_GOLD}, 2},
  {"Midtown", "N08", 33.7806, -84.3863, {MARTA_LINE_RED, MARTA_LINE_GOLD}, 2},
  {"North Avenue", "N09", 33.7717, -84.3873, {MARTA_LINE_RED, MARTA_LINE_GOLD}, 2},
  {"Civic Center", "N10", 33.7663, -84.3875, {MARTA_LINE_RED, MARTA_LINE_GOLD}, 2},
  {"Peachtree Center", "N11", 33.7595, -84.3875, {MARTA_LINE_RED, MARTA_LINE_GOLD}, 2},
  {"Five Points", "F01", 33.7537, -84.3915, {MARTA_LINE_RED, MARTA_LINE_GOLD}, 2}, // Transfer hub
  {"Garnett", "S01", 33.7482, -84.3953, {MARTA_LINE_RED, MARTA_LINE_GOLD}, 2},
  {"West End", "S02", 33.7357, -84.4123, {MARTA_LINE_RED, MARTA_LINE_GOLD}, 2},
  {"Oakland City", "S03", 33.7171, -84.4278, {MARTA_LINE_RED, MARTA_LINE_GOLD}, 2},
  {"Lakewood/Ft McPherson", "S04", 33.7007, -84.4291, {MARTA_LINE_RED, MARTA_LINE_GOLD}, 2},
  {"East Point", "S05", 33.6776, -84.4405, {MARTA_LINE_RED, MARTA_LINE_GOLD}, 2},
  {"College Park", "S06", 33.6515, -84.4498, {MARTA_LINE_RED, MARTA_LINE_GOLD}, 2},
  {"Airport", "S07", 33.6397, -84.4443, {MARTA_LINE_RED, MARTA_LINE_GOLD}, 2},
  
  // Blue Line - East-West
  {"Hamilton E Holmes", "W01", 33.7548, -84.4709, {MARTA_LINE_BLUE}, 1},
  {"West Lake", "W02", 33.7528, -84.4460, {MARTA_LINE_BLUE}, 1},
  {"Ashby", "W03", 33.7565, -84.4196, {MARTA_LINE_BLUE}, 1},
  {"Vine City", "W04", 33.7566, -84.4040, {MARTA_LINE_BLUE}, 1},
  {"Omni Dome", "W05", 33.7589, -84.3958, {MARTA_LINE_BLUE}, 1},
  // Five Points already defined above - transfer station
  {"Georgia State", "E01", 33.7490, -84.3854, {MARTA_LINE_BLUE, MARTA_LINE_GREEN}, 2},
  {"King Memorial", "E02", 33.7493, -84.3727, {MARTA_LINE_BLUE, MARTA_LINE_GREEN}, 2},
  {"Inman Park", "E03", 33.7573, -84.3535, {MARTA_LINE_BLUE, MARTA_LINE_GREEN}, 2},
  {"Edgewood Candler Park", "E04", 33.7614, -84.3401, {MARTA_LINE_BLUE, MARTA_LINE_GREEN}, 2},
  {"East Lake", "E05", 33.7650, -84.3138, {MARTA_LINE_BLUE, MARTA_LINE_GREEN}, 2},
  {"Decatur", "E06", 33.7744, -84.2967, {MARTA_LINE_BLUE, MARTA_LINE_GREEN}, 2},
  {"Avondale", "E07", 33.7771, -84.2807, {MARTA_LINE_GREEN}, 1},
  {"Kensington", "E08", 33.7723, -84.2520, {MARTA_LINE_GREEN}, 1},
  {"Indian Creek", "E09", 33.7698, -84.2291, {MARTA_LINE_GREEN}, 1}
};

const int MARTA_STATION_COUNT = sizeof(MARTA_STATIONS) / sizeof(MARTA_STATIONS[0]);

// Helper functions
float calculate_distance(float lat1, float lon1, float lat2, float lon2) {
  // Simplified distance calculation using Euclidean distance approximation
  // Good enough for finding closest station in Atlanta metro area
  float dLat = lat2 - lat1;
  float dLon = lon2 - lon1;
  
  // Convert to approximate miles (rough conversion for Atlanta latitude)
  dLat *= 69.0; // 1 degree latitude ≈ 69 miles
  dLon *= 54.6; // 1 degree longitude ≈ 54.6 miles at Atlanta latitude
  
  // Simple distance approximation (avoiding sqrt for simplicity)
  return (dLat * dLat) + (dLon * dLon);
}

int find_closest_station(float user_lat, float user_lon) {
  if (MARTA_STATION_COUNT == 0) return -1;
  
  float min_distance = calculate_distance(user_lat, user_lon, 
                                         MARTA_STATIONS[0].latitude, 
                                         MARTA_STATIONS[0].longitude);
  int closest_index = 0;
  
  for (int i = 1; i < MARTA_STATION_COUNT; i++) {
    float distance = calculate_distance(user_lat, user_lon,
                                       MARTA_STATIONS[i].latitude,
                                       MARTA_STATIONS[i].longitude);
    if (distance < min_distance) {
      min_distance = distance;
      closest_index = i;
    }
  }
  
  return closest_index;
}

const char* get_line_name(MartaLine line) {
  switch (line) {
    case MARTA_LINE_RED: return "Red";
    case MARTA_LINE_GOLD: return "Gold";  
    case MARTA_LINE_BLUE: return "Blue";
    case MARTA_LINE_GREEN: return "Green";
    default: return "Unknown";
  }
}

GColor get_line_color(MartaLine line) {
  return get_line_color_impl((int)line);
}

bool is_valid_api_key(const char* api_key) {
  // Basic validation - MARTA API keys are typically UUIDs
  if (!api_key || strlen(api_key) != 36) return false;
  
  // Check for UUID format: 8-4-4-4-12
  int dash_positions[] = {8, 13, 18, 23};
  for (int i = 0; i < 4; i++) {
    if (api_key[dash_positions[i]] != '-') return false;
  }
  
  return true;
}
