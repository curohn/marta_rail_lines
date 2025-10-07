#pragma once

#include <pebble.h>
#include "marta_data.h"

// Schedule entry structure
typedef struct {
  int hour;
  int minute;
} ScheduleTime;

// Station schedule for a specific direction
typedef struct {
  const char* station_id;
  const char* direction; // "North", "South", "East", "West"
  ScheduleTime times[60]; // Max 60 trains per direction per day
  int time_count;
} StationSchedule;

// Day type for different schedules
typedef enum {
  SCHEDULE_WEEKDAY = 0,
  SCHEDULE_SATURDAY = 1,
  SCHEDULE_SUNDAY = 2
} ScheduleType;

// Timetable functions
void timetable_init(void);
void get_next_arrivals_from_schedule(const char* station_id, 
                                   ScheduleType schedule_type,
                                   TrainArrival* arrivals, 
                                   int* arrival_count);
ScheduleType get_current_schedule_type(void);
bool has_api_key_configured(void);
