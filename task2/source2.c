#include "Header2.h"

#include <errno.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// ghi log vao task2.log (lan dau ghi de, cac lan sau ghi noi tiep)
void log_task2(const char* fmt, ...) {
    static bool first_write = true;
    FILE* fp = fopen(LOG_FILE_TASK2, first_write ? "w" : "a");
    if (fp == NULL) {
        return;
    }
    first_write = false;

    va_list args;
    va_start(args, fmt);
    vfprintf(fp, fmt, args);
    fprintf(fp, "\n");
    va_end(args);

    fclose(fp);
}
// cac ham tien ich   
static void strip_newline(char* s) {
    size_t len = strlen(s);
    while (len > 0 && (s[len - 1] == '\n' || s[len - 1] == '\r')) {
        s[--len] = '\0';
    }
}

static int count_commas(const char* s) {
    int c = 0;
    for (; *s != '\0'; s++) {
        if (*s == ',') c++;
    }
    return c;
}

static const LoadSpec* find_load_spec(const LoadSpec* specs, size_t count, int code) {
    for (size_t i = 0; i < count; i++) {
        if (specs[i].code == code) {
            return &specs[i];
        }
    }
    return NULL;
}

static bool parse_int_strict(const char* s, int* out) {
    if (s == NULL || *s == '\0') return false;
    char* endptr = NULL;
    errno = 0;
    long v = strtol(s, &endptr, 10);
    if (errno == ERANGE || endptr == s || *endptr != '\0') return false;
    *out = (int)v;
    return true;
}

static bool parse_double_strict(const char* s, double* out) {
    if (s == NULL || *s == '\0') return false;
    char* endptr = NULL;
    errno = 0;
    double v = strtod(s, &endptr);
    if (errno == ERANGE || endptr == s || *endptr != '\0') return false;
    *out = v;
    return true;
}

static bool parse_timestamp(const char* s, int* y, int* mo, int* d, int* h, int* mi, int* se) {
    if (strlen(s) != 19) return false;
    char extra;
    if (sscanf(s, "%4d:%2d:%2d %2d:%2d:%2d%c", y, mo, d, h, mi, se, &extra) != 6) {
        return false;
    }
    if (*y < 1970 || *mo < 1 || *mo > 12 || *d < 1 || *d > 31) return false;
    if (*h < 0 || *h > 23 || *mi < 0 || *mi > 59 || *se < 0 || *se > 59) return false;
    return true;
}

static const char* get_condition_name(double p, const LoadSpec* spec) {
    if (spec == NULL || p < 0.0) return "unknown";
    if (p == 0.0) return "off";
    if (p > 0.0 && p < spec->min_power) return "inefficient";
    if (p >= spec->min_power && p <= spec->max_power) return "good";
    if (p > spec->max_power && p < spec->failure_power) return "overloaded";
    if (p >= spec->failure_power) return "failure";
    return "unknown";
}

// doc va kiem tra tep load_specs.csv 
bool load_specs_file(const char* filename, LoadSpec** out_specs, size_t* out_count) {
    FILE* fp = fopen(filename, "r");
    if (fp == NULL) {
        log_task2("Error 01: input file not found or not accessible");
        return false;
    }

    char line[MAX_LINE_LEN];
    if (fgets(line, sizeof(line), fp) == NULL) {
        fclose(fp);
        log_task2("Error 03: invalid input load file");
        return false;
    }
    strip_newline(line);
    if (count_commas(line) != 4 || strstr(line, "code") == NULL || strstr(line, "failure") == NULL) {
        fclose(fp);
        log_task2("Error 03: invalid input load file");
        return false;
    }

    size_t cap = 16, cnt = 0;
    LoadSpec* specs = malloc(cap * sizeof(LoadSpec));
    if (specs == NULL) {
        fclose(fp);
        return false;
    }

    while (fgets(line, sizeof(line), fp) != NULL) {
        strip_newline(line);
        if (line[0] == '\0') continue;

        if (count_commas(line) != 4) {
            free(specs);
            fclose(fp);
            log_task2("Error 03: invalid input load file");
            return false;
        }

        LoadSpec item;
        char extra;
        if (sscanf(line, "%d,%63[^,],%lf,%lf,%lf%c",
            &item.code, item.name,
            &item.min_power, &item.max_power, &item.failure_power, &extra) != 5) {
            free(specs);
            fclose(fp);
            log_task2("Error 03: invalid input load file");
            return false;
        }

        // kiem tra tinh tuong thich voi dong ho
        if (item.code <= 0 || item.min_power < METER_MIN_POWER ||
            item.max_power < item.min_power || item.failure_power <= item.max_power ||
            item.failure_power > METER_MAX_POWER) {
            free(specs);
            fclose(fp);
            log_task2("Error 04: invalid input load file");
            return false;
        }

        if (cnt >= cap) {
            cap *= 2;
            LoadSpec* tmp = realloc(specs, cap * sizeof(LoadSpec));
            if (tmp == NULL) {
                free(specs);
                fclose(fp);
                return false;
            }
            specs = tmp;
        }
        specs[cnt++] = item;
    }

    fclose(fp);
    if (cnt == 0) {
        free(specs);
        log_task2("Error 03: invalid input load file");
        return false;
    }

    *out_specs = specs;
    *out_count = cnt;
    return true;
}

// doc power_sensor.csv, bat Error 06/07 va loc Outlier 
static bool is_duplicate(const PowerRecord* arr, size_t n, int id, const char* time_str, int* first_line) {
    for (size_t i = 0; i < n; i++) {
        if (arr[i].id == id && strcmp(arr[i].time_str, time_str) == 0) {
            *first_line = arr[i].line_num;
            return true;
        }
    }
    return false;
}

bool load_and_filter_data(const char* filename, const LoadSpec* specs, size_t spec_count,
    PowerRecord** out_valid, size_t* valid_count,
    PowerRecord** out_outlier, size_t* outlier_count) {
    FILE* fp = fopen(filename, "r");
    if (fp == NULL) {
        log_task2("Error 01: input file not found or not accessible");
        return false;
    }

    char line[MAX_LINE_LEN];
    if (fgets(line, sizeof(line), fp) == NULL) {
        fclose(fp);
        log_task2("Error 02: invalid input data file");
        return false;
    }
    strip_newline(line);
    if (count_commas(line) != 3 || strstr(line, "id") == NULL || strstr(line, "power") == NULL) {
        fclose(fp);
        log_task2("Error 02: invalid input data file");
        return false;
    }

    size_t v_cap = 1024, v_cnt = 0;
    size_t o_cap = 128, o_cnt = 0;
    size_t seen_cap = 1024, seen_cnt = 0;

    PowerRecord* valid = malloc(v_cap * sizeof(PowerRecord));
    PowerRecord* outlier = malloc(o_cap * sizeof(PowerRecord));
    PowerRecord* seen = malloc(seen_cap * sizeof(PowerRecord));
    if (!valid || !outlier || !seen) {
        free(valid); free(outlier); free(seen);
        fclose(fp);
        return false;
    }

    int line_num = 0;
    bool has_any_matching_load = false;

    while (fgets(line, sizeof(line), fp) != NULL) {
        strip_newline(line);
        if (line[0] == '\0') continue;
        line_num++;

        if (count_commas(line) != 3) {
            log_task2("Error 06: invalid data at line %d", line_num);
            continue;
        }

        // tach 4 truong de bat duoc truong rong (vi du "2,2026:..., ,3")
        char* p1 = line;
        char* c1 = strchr(p1, ',');
        char* c2 = strchr(c1 + 1, ',');
        char* c3 = strchr(c2 + 1, ',');
        *c1 = '\0'; *c2 = '\0'; *c3 = '\0';

        char* f_id = p1;
        char* f_time = c1 + 1;
        char* f_power = c2 + 1;
        char* f_load = c3 + 1;

        PowerRecord rec;
        rec.line_num = line_num;
        if (!parse_int_strict(f_id, &rec.id) || rec.id <= 0 ||
            !parse_timestamp(f_time, &rec.year, &rec.month, &rec.day, &rec.hour, &rec.min, &rec.sec) ||
            !parse_double_strict(f_power, &rec.power) ||
            !parse_int_strict(f_load, &rec.load_code) || rec.load_code <= 0) {
            log_task2("Error 06: invalid data at line %d", line_num);
            continue;
        }
        strncpy(rec.time_str, f_time, sizeof(rec.time_str) - 1);
        rec.time_str[sizeof(rec.time_str) - 1] = '\0';

        // kiem tra trung lap
        int first_line = 0;
        if (is_duplicate(seen, seen_cnt, rec.id, rec.time_str, &first_line)) {
            log_task2("Error 07: data at line %d and %d are duplicated", first_line, line_num);
            continue;
        }

        // luu vao danh sach da gap
        if (seen_cnt >= seen_cap) {
            seen_cap *= 2;
            seen = realloc(seen, seen_cap * sizeof(PowerRecord));
        }
        seen[seen_cnt++] = rec;

        if (find_load_spec(specs, spec_count, rec.load_code) != NULL) {
            has_any_matching_load = true;
        }

        // phan loai valid vs outlier 
        bool is_valid = (rec.power == 0.0) || (rec.power >= METER_MIN_POWER && rec.power <= METER_MAX_POWER);
        if (is_valid) {
            if (v_cnt >= v_cap) {
                v_cap *= 2;
                valid = realloc(valid, v_cap * sizeof(PowerRecord));
            }
            valid[v_cnt++] = rec;
        }
        else {
            if (o_cnt >= o_cap) {
                o_cap *= 2;
                outlier = realloc(outlier, o_cap * sizeof(PowerRecord));
            }
            outlier[o_cnt++] = rec;
        }
    }

    fclose(fp);
    free(seen);

    if ((v_cnt + o_cnt) > 0 && !has_any_matching_load) {
        free(valid);
        free(outlier);
        log_task2("Error 04: invalid input load file");
        return false;
    }

    *out_valid = valid;
    *valid_count = v_cnt;
    *out_outlier = outlier;
    *outlier_count = o_cnt;
    return true;
}

// ghi tep power_outlier.csv va power_valid.csv
bool write_task2_1(const PowerRecord* valid, size_t valid_count,
    const PowerRecord* outlier, size_t outlier_count) {
    FILE* fo = fopen(OUTLIER_CSV_FILE, "w");
    if (fo == NULL) {
        log_task2("Error 08: cannot override output file");
        return false;
    }
    fprintf(fo, "number of outliers: %zu\n", outlier_count);
    fprintf(fo, "id,time,power,load\n");
    for (size_t i = 0; i < outlier_count; i++) {
        fprintf(fo, "%d,%s,%.1f,%d\n",
            outlier[i].id, outlier[i].time_str, outlier[i].power, outlier[i].load_code);
    }
    fclose(fo);

    FILE* fv = fopen(VALID_CSV_FILE, "w");
    if (fv == NULL) {
        log_task2("Error 08: cannot override output file");
        return false;
    }
    fprintf(fv, "id,time,power,load\n");
    for (size_t i = 0; i < valid_count; i++) {
        fprintf(fv, "%d,%s,%.1f,%d\n",
            valid[i].id, valid[i].time_str, valid[i].power, valid[i].load_code);
    }
    fclose(fv);
    return true;
}
// tinh trung binh gio, dien nang tich luy & ghi load_condition.csv
typedef struct {
    int id;
    int year, month, day, hour;
    int load_code;
    double sum_power;
    int count;
} HourBucket;

static int cmp_hourly(const void* a, const void* b) {
    const HourlyRecord* ha = (const HourlyRecord*)a;
    const HourlyRecord* hb = (const HourlyRecord*)b;
    if (ha->year != hb->year) return ha->year - hb->year;
    if (ha->month != hb->month) return ha->month - hb->month;
    if (ha->day != hb->day) return ha->day - hb->day;
    if (ha->hour != hb->hour) return ha->hour - hb->hour;
    return ha->id - hb->id;
}

bool process_and_write_task2_2(const PowerRecord* valid, size_t valid_count,
    const LoadSpec* specs, size_t spec_count,
    HourlyRecord** out_hourly, size_t* hourly_count) {
    size_t b_cap = 256, b_cnt = 0;
    HourBucket* buckets = malloc(b_cap * sizeof(HourBucket));
    if (buckets == NULL) return false;

    for (size_t i = 0; i < valid_count; i++) {
        const PowerRecord* r = &valid[i];
        size_t found = b_cnt;
        for (size_t j = 0; j < b_cnt; j++) {
            if (buckets[j].id == r->id && buckets[j].year == r->year &&
                buckets[j].month == r->month && buckets[j].day == r->day &&
                buckets[j].hour == r->hour) {
                found = j;
                break;
            }
        }
        if (found == b_cnt) {
            if (b_cnt >= b_cap) {
                b_cap *= 2;
                buckets = realloc(buckets, b_cap * sizeof(HourBucket));
            }
            buckets[b_cnt].id = r->id;
            buckets[b_cnt].year = r->year;
            buckets[b_cnt].month = r->month;
            buckets[b_cnt].day = r->day;
            buckets[b_cnt].hour = r->hour;
            buckets[b_cnt].load_code = r->load_code;
            buckets[b_cnt].sum_power = r->power;
            buckets[b_cnt].count = 1;
            b_cnt++;
        }
        else {
            buckets[found].sum_power += r->power;
            buckets[found].count++;
        }
    }

    HourlyRecord* hourly = malloc((b_cnt > 0 ? b_cnt : 1) * sizeof(HourlyRecord));
    if (hourly == NULL) {
        free(buckets);
        return false;
    }

    int max_id = 0;
    for (size_t i = 0; i < b_cnt; i++) {
        hourly[i].id = buckets[i].id;
        hourly[i].year = buckets[i].year;
        hourly[i].month = buckets[i].month;
        hourly[i].day = buckets[i].day;
        hourly[i].hour = buckets[i].hour;
        hourly[i].load_code = buckets[i].load_code;
        snprintf(hourly[i].hour_str, sizeof(hourly[i].hour_str),
            "%04d:%02d:%02d %02d:00:00",
            buckets[i].year, buckets[i].month, buckets[i].day, buckets[i].hour);

        double avg = buckets[i].sum_power / (double)buckets[i].count;
        hourly[i].avg_power = round(avg * 10.0) / 10.0;
        hourly[i].energy = 0.0;

        const LoadSpec* sp = find_load_spec(specs, spec_count, hourly[i].load_code);
        strncpy(hourly[i].condition, get_condition_name(hourly[i].avg_power, sp),
            sizeof(hourly[i].condition) - 1);
        hourly[i].condition[sizeof(hourly[i].condition) - 1] = '\0';

        if (hourly[i].id > max_id) max_id = hourly[i].id;
    }
    free(buckets);

    // sap xep theo thoi gian tang dan, sau do theo id
    qsort(hourly, b_cnt, sizeof(HourlyRecord), cmp_hourly);

    // tinh dien nang tich luy cho tung sensor id
    double* acc_energy = calloc((size_t)(max_id + 1), sizeof(double));
    if (acc_energy == NULL) {
        free(hourly);
        return false;
    }

    FILE* fc = fopen(CONDITION_CSV_FILE, "w");
    if (fc == NULL) {
        free(acc_energy);
        free(hourly);
        log_task2("Error 08: cannot override output file");
        return false;
    }

    fprintf(fc, "id,time,power,energy,load,condition\n");
    for (size_t i = 0; i < b_cnt; i++) {
        acc_energy[hourly[i].id] += hourly[i].avg_power;
        hourly[i].energy = round(acc_energy[hourly[i].id] * 10.0) / 10.0;
        fprintf(fc, "%d,%s,%.1f,%.1f,%d,%s\n",
            hourly[i].id, hourly[i].hour_str, hourly[i].avg_power,
            hourly[i].energy, hourly[i].load_code, hourly[i].condition);
    }

    fclose(fc);
    free(acc_energy);

    *out_hourly = hourly;
    *hourly_count = b_cnt;
    return true;
}
// tong hop theo loai phu tai va gio trong ngay
bool process_and_write_task2_3(const HourlyRecord* hourly, size_t hourly_count,
    const LoadSpec* specs, size_t spec_count) {
    FILE* fs = fopen(SUMMARY_CSV_FILE, "w");
    if (fs == NULL) {
        log_task2("Error 08: cannot override output file");
        return false;
    }

    fprintf(fs, "load,time,meters,power\n");

    for (size_t s = 0; s < spec_count; s++) {
        int code = specs[s].code;

        // dem so luong dong ho (sensor id) khac nhau do phu tai nay
        int unique_ids[1024];
        int meter_cnt = 0;
        double hour_total[24] = { 0.0 };

        for (size_t i = 0; i < hourly_count; i++) {
            if (hourly[i].load_code != code) continue;

            hour_total[hourly[i].hour] += hourly[i].avg_power;

            bool exists = false;
            for (int k = 0; k < meter_cnt; k++) {
                if (unique_ids[k] == hourly[i].id) {
                    exists = true;
                    break;
                }
            }
            if (!exists && meter_cnt < 1024) {
                unique_ids[meter_cnt++] = hourly[i].id;
            }
        }

        if (meter_cnt == 0) continue;

        for (int h = 0; h < 24; h++) {
            double total_p = round(hour_total[h] * 10.0) / 10.0;
            fprintf(fs, "%d,%d,%d,%.1f\n", code, h, meter_cnt, total_p);
        }
    }

    fclose(fs);
    return true;
}

int main(int argc, char* argv[]) {
    const char* load_file = DEFAULT_LOAD_FILE;
    const char* data_file = DEFAULT_DATA_FILE;

    if (argc == 2) {
        load_file = argv[1];
    }
    else if (argc == 3) {
        load_file = argv[1];
        data_file = argv[2];
    }
    else if (argc > 3) {
        log_task2("Error 05: invalid command");
        return EXIT_FAILURE;
    }

    LoadSpec* specs = NULL;
    size_t spec_count = 0;
    if (!load_specs_file(load_file, &specs, &spec_count)) {
        return EXIT_FAILURE;
    }

    PowerRecord* valid = NULL, * outlier = NULL;
    size_t valid_count = 0, outlier_count = 0;
    if (!load_and_filter_data(data_file, specs, spec_count,
        &valid, &valid_count, &outlier, &outlier_count)) {
        free(specs);
        return EXIT_FAILURE;
    }

    if (!write_task2_1(valid, valid_count, outlier, outlier_count)) {
        free(specs); free(valid); free(outlier);
        return EXIT_FAILURE;
    }

    HourlyRecord* hourly = NULL;
    size_t hourly_count = 0;
    if (!process_and_write_task2_2(valid, valid_count, specs, spec_count,
        &hourly, &hourly_count)) {
        free(specs); free(valid); free(outlier);
        return EXIT_FAILURE;
    }

    if (!process_and_write_task2_3(hourly, hourly_count, specs, spec_count)) {
        free(specs); free(valid); free(outlier); free(hourly);
        return EXIT_FAILURE;
    }

    free(specs);
    free(valid);
    free(outlier);
    free(hourly);
    return EXIT_SUCCESS;
}