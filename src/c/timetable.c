#include "timetable.h"
#include "network.h"
#include <pebble.h>

// Red/Gold Line Schedule - Five Points (Sample station)
// Weekday schedules based on typical MARTA patterns
static const ScheduleTime five_points_red_north_weekday[] = {
  {5, 15}, {5, 45}, {6, 0}, {6, 12}, {6, 24}, {6, 36}, {6, 48},
  {7, 0}, {7, 8}, {7, 16}, {7, 24}, {7, 32}, {7, 40}, {7, 48}, {7, 56},
  {8, 4}, {8, 12}, {8, 20}, {8, 28}, {8, 36}, {8, 44}, {8, 52},
  {9, 0}, {9, 15}, {9, 30}, {9, 45}, {10, 0}, {10, 15}, {10, 30}, {10, 45},
  {11, 0}, {11, 15}, {11, 30}, {11, 45}, {12, 0}, {12, 15}, {12, 30}, {12, 45},
  {13, 0}, {13, 15}, {13, 30}, {13, 45}, {14, 0}, {14, 15}, {14, 30}, {14, 45},
  {15, 0}, {15, 12}, {15, 24}, {15, 36}, {15, 48}, {16, 0}, {16, 8}, {16, 16},
  {16, 24}, {16, 32}, {16, 40}, {16, 48}, {16, 56}, {17, 4}, {17, 12}, {17, 20},
  {17, 28}, {17, 36}, {17, 44}, {17, 52}, {18, 0}, {18, 8}, {18, 16}, {18, 24},
  {18, 32}, {18, 40}, {18, 48}, {18, 56}, {19, 4}, {19, 12}, {19, 20}, {19, 30},
  {19, 45}, {20, 0}, {20, 15}, {20, 30}, {20, 45}, {21, 0}, {21, 20}, {21, 40},
  {22, 0}, {22, 20}, {22, 40}, {23, 0}, {23, 30}
};

static const ScheduleTime five_points_red_south_weekday[] = {
  {5, 30}, {6, 0}, {6, 12}, {6, 24}, {6, 36}, {6, 48}, {7, 0}, {7, 8},
  {7, 16}, {7, 24}, {7, 32}, {7, 40}, {7, 48}, {7, 56}, {8, 4}, {8, 12},
  {8, 20}, {8, 28}, {8, 36}, {8, 44}, {8, 52}, {9, 0}, {9, 15}, {9, 30},
  {9, 45}, {10, 0}, {10, 15}, {10, 30}, {10, 45}, {11, 0}, {11, 15}, {11, 30},
  {11, 45}, {12, 0}, {12, 15}, {12, 30}, {12, 45}, {13, 0}, {13, 15}, {13, 30},
  {13, 45}, {14, 0}, {14, 15}, {14, 30}, {14, 45}, {15, 0}, {15, 12}, {15, 24},
  {15, 36}, {15, 48}, {16, 0}, {16, 8}, {16, 16}, {16, 24}, {16, 32}, {16, 40},
  {16, 48}, {16, 56}, {17, 4}, {17, 12}, {17, 20}, {17, 28}, {17, 36}, {17, 44},
  {17, 52}, {18, 0}, {18, 8}, {18, 16}, {18, 24}, {18, 32}, {18, 40}, {18, 48},
  {18, 56}, {19, 4}, {19, 15}, {19, 30}, {19, 45}, {20, 0}, {20, 15}, {20, 30},
  {20, 45}, {21, 0}, {21, 20}, {21, 40}, {22, 0}, {22, 20}, {22, 40}, {23, 0}
};

// Blue Line Schedule - Five Points
static const ScheduleTime five_points_blue_east_weekday[] = {
  {5, 20}, {5, 50}, {6, 5}, {6, 17}, {6, 29}, {6, 41}, {6, 53}, {7, 5},
  {7, 13}, {7, 21}, {7, 29}, {7, 37}, {7, 45}, {7, 53}, {8, 1}, {8, 9},
  {8, 17}, {8, 25}, {8, 33}, {8, 41}, {8, 49}, {8, 57}, {9, 5}, {9, 20},
  {9, 35}, {9, 50}, {10, 5}, {10, 20}, {10, 35}, {10, 50}, {11, 5}, {11, 20},
  {11, 35}, {11, 50}, {12, 5}, {12, 20}, {12, 35}, {12, 50}, {13, 5}, {13, 20},
  {13, 35}, {13, 50}, {14, 5}, {14, 20}, {14, 35}, {14, 50}, {15, 5}, {15, 17},
  {15, 29}, {15, 41}, {15, 53}, {16, 5}, {16, 13}, {16, 21}, {16, 29}, {16, 37},
  {16, 45}, {16, 53}, {17, 1}, {17, 9}, {17, 17}, {17, 25}, {17, 33}, {17, 41},
  {17, 49}, {17, 57}, {18, 5}, {18, 13}, {18, 21}, {18, 29}, {18, 37}, {18, 45},
  {18, 53}, {19, 1}, {19, 10}, {19, 25}, {19, 40}, {19, 55}, {20, 10}, {20, 25},
  {20, 40}, {20, 55}, {21, 10}, {21, 30}, {21, 50}, {22, 10}, {22, 30}, {22, 50}
};

static const ScheduleTime five_points_blue_west_weekday[] = {
  {5, 35}, {6, 5}, {6, 17}, {6, 29}, {6, 41}, {6, 53}, {7, 5}, {7, 13},
  {7, 21}, {7, 29}, {7, 37}, {7, 45}, {7, 53}, {8, 1}, {8, 9}, {8, 17},
  {8, 25}, {8, 33}, {8, 41}, {8, 49}, {8, 57}, {9, 5}, {9, 20}, {9, 35},
  {9, 50}, {10, 5}, {10, 20}, {10, 35}, {10, 50}, {11, 5}, {11, 20}, {11, 35},
  {11, 50}, {12, 5}, {12, 20}, {12, 35}, {12, 50}, {13, 5}, {13, 20}, {13, 35},
  {13, 50}, {14, 5}, {14, 20}, {14, 35}, {14, 50}, {15, 5}, {15, 17}, {15, 29},
  {15, 41}, {15, 53}, {16, 5}, {16, 13}, {16, 21}, {16, 29}, {16, 37}, {16, 45},
  {16, 53}, {17, 1}, {17, 9}, {17, 17}, {17, 25}, {17, 33}, {17, 41}, {17, 49},
  {17, 57}, {18, 5}, {18, 13}, {18, 21}, {18, 29}, {18, 37}, {18, 45}, {18, 53},
  {19, 1}, {19, 10}, {19, 25}, {19, 40}, {19, 55}, {20, 10}, {20, 25}, {20, 40},
  {20, 55}, {21, 10}, {21, 30}, {21, 50}, {22, 10}, {22, 30}
};

// Weekend schedules (reduced frequency)
static const ScheduleTime five_points_red_north_weekend[] = {
  {6, 0}, {6, 30}, {7, 0}, {7, 20}, {7, 40}, {8, 0}, {8, 20}, {8, 40},
  {9, 0}, {9, 20}, {9, 40}, {10, 0}, {10, 20}, {10, 40}, {11, 0}, {11, 20},
  {11, 40}, {12, 0}, {12, 20}, {12, 40}, {13, 0}, {13, 20}, {13, 40}, {14, 0},
  {14, 20}, {14, 40}, {15, 0}, {15, 20}, {15, 40}, {16, 0}, {16, 20}, {16, 40},
  {17, 0}, {17, 20}, {17, 40}, {18, 0}, {18, 20}, {18, 40}, {19, 0}, {19, 20},
  {19, 40}, {20, 0}, {20, 30}, {21, 0}, {21, 30}, {22, 0}, {22, 30}
};

static const ScheduleTime five_points_red_south_weekend[] = {
  {6, 15}, {6, 45}, {7, 15}, {7, 35}, {7, 55}, {8, 15}, {8, 35}, {8, 55},
  {9, 15}, {9, 35}, {9, 55}, {10, 15}, {10, 35}, {10, 55}, {11, 15}, {11, 35},
  {11, 55}, {12, 15}, {12, 35}, {12, 55}, {13, 15}, {13, 35}, {13, 55}, {14, 15},
  {14, 35}, {14, 55}, {15, 15}, {15, 35}, {15, 55}, {16, 15}, {16, 35}, {16, 55},
  {17, 15}, {17, 35}, {17, 55}, {18, 15}, {18, 35}, {18, 55}, {19, 15}, {19, 35},
  {19, 55}, {20, 15}, {20, 45}, {21, 15}, {21, 45}, {22, 15}, {22, 45}
};

void timetable_init(void) {
  // Initialize timetable data - currently just loads static schedules
  APP_LOG(APP_LOG_LEVEL_INFO, "Timetable initialized with offline schedules");
}

ScheduleType get_current_schedule_type(void) {
  time_t now = time(NULL);
  struct tm* time_info = localtime(&now);
  
  // Sunday = 0, Saturday = 6 in tm_wday
  if (time_info->tm_wday == 0) {
    return SCHEDULE_SUNDAY;
  } else if (time_info->tm_wday == 6) {
    return SCHEDULE_SATURDAY;
  } else {
    return SCHEDULE_WEEKDAY;
  }
}

bool has_api_key_configured(void) {
  const char* api_key = get_stored_api_key();
  return api_key && strlen(api_key) > 0 && is_valid_api_key(api_key) && 
         strcmp(api_key, "your-api-key-here") != 0;
}

static void format_time_until(int target_hour, int target_min, char* buffer, size_t buffer_size) {
  time_t now = time(NULL);
  struct tm* time_info = localtime(&now);
  
  int current_minutes = time_info->tm_hour * 60 + time_info->tm_min;
  int target_minutes = target_hour * 60 + target_min;
  
  // Handle next day schedules
  if (target_minutes <= current_minutes) {
    target_minutes += 24 * 60;
  }
  
  int minutes_until = target_minutes - current_minutes;
  
  if (minutes_until <= 1) {
    snprintf(buffer, buffer_size, "Arriving");
  } else if (minutes_until < 60) {
    snprintf(buffer, buffer_size, "%d min", minutes_until);
  } else {
    int hours = minutes_until / 60;
    int mins = minutes_until % 60;
    snprintf(buffer, buffer_size, "%d:%02d", hours, mins);
  }
}

static void get_generic_station_schedule(ScheduleType schedule_type, 
                                        const ScheduleTime** schedule,
                                        int* count) {
  // Use Five Points schedule as baseline for all stations with slight variations
  if (schedule_type == SCHEDULE_WEEKDAY) {
    *schedule = five_points_red_north_weekday;
    *count = sizeof(five_points_red_north_weekday) / sizeof(ScheduleTime);
  } else {
    *schedule = five_points_red_north_weekend;
    *count = sizeof(five_points_red_north_weekend) / sizeof(ScheduleTime);
  }
}

void get_next_arrivals_from_schedule(const char* station_id, 
                                   ScheduleType schedule_type,
                                   TrainArrival* arrivals, 
                                   int* arrival_count) {
  // No offline schedules - just indicate no data available
  *arrival_count = 0;
}
