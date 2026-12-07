#ifndef TASK2_H
#define TASK2_H

#include <stdbool.h>
#include <stddef.h>

#define DEFAULT_LOAD_FILE     "load_specs.csv"
#define DEFAULT_DATA_FILE     "power_sensor.csv"
#define OUTLIER_CSV_FILE      "power_outlier.csv"
#define VALID_CSV_FILE        "power_valid.csv"
#define CONDITION_CSV_FILE    "load_condition.csv"
#define SUMMARY_CSV_FILE      "power_summary.csv"
#define LOG_FILE_TASK2        "task2.log"
#define METER_MIN_POWER       1.0
#define METER_MAX_POWER       3000.0
#define MAX_LINE_LEN          256
#define MAX_NAME_LEN          64

// thong so phu tai doc tu load_specs.csv
typedef struct {
    int code;
    char name[MAX_NAME_LEN];
    double min_power;
    double max_power;
    double failure_power;
} LoadSpec;

// mot dong du lieu cam bien doc tu data_filename.csv
typedef struct {
    int id;
    int year, month, day, hour, min, sec;
    char time_str[32];
    double power;
    int load_code;
    int line_num; // So dong trong file goc
} PowerRecord;

// ket qua trung binh theo gio
typedef struct {
    int id;
    int year, month, day, hour;
    char hour_str[32]; // dinh dang YYYY:MM:DD hh:00:00
    double avg_power;
    double energy;
    int load_code;
    char condition[16];
} HourlyRecord;

// khai bao cac ham chinh 
void log_task2(const char* fmt, ...);
bool load_specs_file(const char* filename, LoadSpec** out_specs, size_t* out_count);
bool load_and_filter_data(const char* filename, const LoadSpec* specs, size_t spec_count,
    PowerRecord** out_valid, size_t* valid_count,
    PowerRecord** out_outlier, size_t* outlier_count);
bool write_task2_1(const PowerRecord* valid, size_t valid_count,
    const PowerRecord* outlier, size_t outlier_count);
bool process_and_write_task2_2(const PowerRecord* valid, size_t valid_count,
    const LoadSpec* specs, size_t spec_count,
    HourlyRecord** out_hourly, size_t* hourly_count);
bool process_and_write_task2_3(const HourlyRecord* hourly, size_t hourly_count,
    const LoadSpec* specs, size_t spec_count);

#endif