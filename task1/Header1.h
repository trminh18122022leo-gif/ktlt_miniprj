#ifndef TASK1_H
#define TASK1_H

#include <stdbool.h>
#include <stddef.h>

// cac hang so cau hinh mac dinh va gioi han
#define DEFAULT_NUM_SENSORS   1
#define DEFAULT_SAMPLING_SEC  300     
#define DEFAULT_INTERVAL_HR   24     
#define MIN_SAMPLING_SEC      60      
#define MIN_INTERVAL_HR       1      

#define MAX_LINE_LEN          256
#define MAX_NAME_LEN          64
#define FAILURE_PROBABILITY   0.00001 

#define OUTPUT_FILENAME       "power_sensor.csv"
#define LOG_FILE_TASK1        "task1.log"

// ma loi muc II.1
typedef enum {
    ERR_NONE = 0,
    ERR_INVALID_COMMAND = 1,
    ERR_INVALID_ARGUMENT = 2,
    ERR_LOAD_NOT_EXIST = 3,
    ERR_INVALID_LOAD_FILE = 4,
    ERR_FILE_ACCESS = 5
} Task1Error;

// thong so loai phu tai doc tu load_specs.csv 
typedef struct {
    int code;
    char name[MAX_NAME_LEN];
    double min_power;
    double max_power;
    double failure_power;
} LoadSpec;

// Trang thai cam bien trong mo phong 
typedef struct {
    int id;
    int load_index;
    bool is_failed;
} Sensor;

// tham so dong lenh
typedef struct {
    const char* load_file;
    int num_sensors;
    int sampling;
    int interval;
} Config;

// khai bao nguyen mau cac ham
void log_error(Task1Error code);
Task1Error parse_arg(int argc, char* argv[], Config* cfg);
Task1Error read_load_specs_csv(const char* filename, LoadSpec** out_spec, size_t* count);
Task1Error run_simulation(const Config* cfg, const LoadSpec* load, size_t load_cnt);

#endif 