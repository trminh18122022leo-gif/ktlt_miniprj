#include "Header3.h"

#include <ctype.h>
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

// ghi log vao task3.log 
void log_task3(const char* fmt, ...) {
    static bool first_write = true;
    FILE* fp = fopen(LOG_FILE_TASK3, first_write ? "w" : "a");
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

//cac ham tien ich
static void strip_newline(char* s) {
    size_t len = strlen(s);
    while (len > 0 && (s[len - 1] == '\n' || s[len - 1] == '\r')) {
        s[--len] = '\0';
    }
}

static bool has_extension(const char* filename, const char* ext) {
    size_t flen = strlen(filename);
    size_t elen = strlen(ext);
    if (flen < elen) return false;
    const char* p = filename + (flen - elen);
    for (size_t i = 0; i < elen; i++) {
        if (tolower((unsigned char)p[i]) != tolower((unsigned char)ext[i])) {
            return false;
        }
    }
    return true;
}

static int count_commas(const char* s) {
    int c = 0;
    for (; *s != '\0'; s++) {
        if (*s == ',') c++;
    }
    return c;
}

static char* copy_string(const char* s) {
    size_t len = strlen(s) + 1;
    char* dup = malloc(len);
    if (dup != NULL) {
        memcpy(dup, s, len);
    }
    return dup;
}

typedef struct {
    char* text;
    int line_num;
} SeenLine;

typedef struct {
    SeenLine* items;
    size_t count;
    size_t capacity;
} SeenList;

static void seen_init(SeenList* list) {
    list->capacity = 256;
    list->count = 0;
    list->items = malloc(list->capacity * sizeof(SeenLine));
}

static void seen_free(SeenList* list) {
    for (size_t i = 0; i < list->count; i++) {
        free(list->items[i].text);
    }
    free(list->items);
}

static bool seen_check_and_add(SeenList* list, const char* line, int line_num, int* first_line) {
    for (size_t i = 0; i < list->count; i++) {
        if (strcmp(list->items[i].text, line) == 0) {
            *first_line = list->items[i].line_num;
            return true; /* Bi trung lap */
        }
    }
    if (list->count >= list->capacity) {
        list->capacity *= 2;
        SeenLine* tmp = realloc(list->items, list->capacity * sizeof(SeenLine));
        if (tmp == NULL) return false;
        list->items = tmp;
    }
    list->items[list->count].text = copy_string(line);
    list->items[list->count].line_num = line_num;
    list->count++;
    return false;
}

// cac ham chuyen doi Big-Endian, IEEE 754, Checksum va Condition
static void write_u32_be(uint8_t* buf, uint32_t val) {
    buf[0] = (uint8_t)((val >> 24) & 0xFFU);
    buf[1] = (uint8_t)((val >> 16) & 0xFFU);
    buf[2] = (uint8_t)((val >> 8) & 0xFFU);
    buf[3] = (uint8_t)(val & 0xFFU);
}

static uint32_t read_u32_be(const uint8_t* buf) {
    return ((uint32_t)buf[0] << 24) |
        ((uint32_t)buf[1] << 16) |
        ((uint32_t)buf[2] << 8) |
        ((uint32_t)buf[3]);
}

static void write_float_be(uint8_t* buf, float val) {
    uint32_t bits = 0;
    memcpy(&bits, &val, sizeof(bits));
    write_u32_be(buf, bits);
}

static float read_float_be(const uint8_t* buf) {
    uint32_t bits = read_u32_be(buf);
    float val = 0.0f;
    memcpy(&val, &bits, sizeof(val));
    return val;
}

// Checksum bu 2 cua 16 byte tu packet[1] den packet[16]
static uint8_t calc_checksum(const uint8_t* pkt) {
    uint32_t sum = 0;
    for (int i = 1; i <= 16; i++) {
        sum += pkt[i];
    }
    return (uint8_t)((0U - sum) & 0xFFU);
}

static int condition_to_code(const char* s) {
    if (strcmp(s, "unknown") == 0)     return 0;
    if (strcmp(s, "off") == 0)         return 1;
    if (strcmp(s, "inefficient") == 0) return 2;
    if (strcmp(s, "good") == 0)        return 3;
    if (strcmp(s, "overloaded") == 0)  return 4;
    if (strcmp(s, "failure") == 0)     return 5;
    return -1;
}

static const char* code_to_condition(uint8_t code) {
    switch (code) {
    case 0: return "unknown";
    case 1: return "off";
    case 2: return "inefficient";
    case 3: return "good";
    case 4: return "overloaded";
    case 5: return "failure";
    default: return NULL;
    }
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

static bool parse_float_strict(const char* s, float* out) {
    if (s == NULL || *s == '\0') return false;
    char* endptr = NULL;
    errno = 0;
    double v = strtod(s, &endptr);
    if (errno == ERANGE || endptr == s || *endptr != '\0') return false;
    *out = (float)v;
    return true;
}

static bool parse_time_to_unix(const char* s, uint32_t* out_ts) {
    if (strlen(s) != 19) return false;
    int y, mo, d, h, mi, se;
    char extra;
    if (sscanf(s, "%4d:%2d:%2d %2d:%2d:%2d%c", &y, &mo, &d, &h, &mi, &se, &extra) != 6) {
        return false;
    }
    if (y < 1970 || mo < 1 || mo > 12 || d < 1 || d > 31) return false;
    if (h < 0 || h > 23 || mi < 0 || mi > 59 || se < 0 || se > 59) return false;

    struct tm t_info;
    memset(&t_info, 0, sizeof(t_info));
    t_info.tm_year = y - 1900;
    t_info.tm_mon = mo - 1;
    t_info.tm_mday = d;
    t_info.tm_hour = h;
    t_info.tm_min = mi;
    t_info.tm_sec = se;
    t_info.tm_isdst = -1;

    time_t ts = mktime(&t_info);
    if (ts < 0) return false;

    // kiem tra nguoc de loai bo ngay khong ton tai
    if (t_info.tm_year != y - 1900 || t_info.tm_mon != mo - 1 || t_info.tm_mday != d) {
        return false;
    }

    *out_ts = (uint32_t)ts;
    return true;
}

// TRUONG HOP 1: Chuyen doi CSV -> DAT             
bool convert_csv_to_dat(const char* input_file, const char* output_file) {
    FILE* fin = fopen(input_file, "r");
    if (fin == NULL) {
        log_task3("Error 01: input file not found or not accessible");
        return false;
    }

    char line[MAX_LINE_LEN];
    if (fgets(line, sizeof(line), fin) == NULL) {
        fclose(fin);
        log_task3("Error 02: invalid input file format");
        return false;
    }
    strip_newline(line);
    if (count_commas(line) != 5 || strstr(line, "id") == NULL || strstr(line, "condition") == NULL) {
        fclose(fin);
        log_task3("Error 02: invalid input file format");
        return false;
    }

    FILE* fout = fopen(output_file, "w");
    if (fout == NULL) {
        fclose(fin);
        log_task3("Error 07: cannot override output file");
        return false;
    }

    SeenList seen;
    seen_init(&seen);
    int line_num = 0;

    while (fgets(line, sizeof(line), fin) != NULL) {
        strip_newline(line);
        if (line[0] == '\0') continue;
        line_num++;

        int first_line = 0;
        if (seen_check_and_add(&seen, line, line_num, &first_line)) {
            log_task3("Error 06: data at line %d and %d are duplicated", first_line, line_num);
            continue;
        }

        if (count_commas(line) != 5) {
            log_task3("Error 04: invalid data at line %d", line_num);
            continue;
        }

        // tach 6 truong thu cong de bat truong rong
        char* f[6];
        char* p = line;
        for (int i = 0; i < 5; i++) {
            f[i] = p;
            char* comma = strchr(p, ',');
            *comma = '\0';
            p = comma + 1;
        }
        f[5] = p;

        int id = 0, load_code = 0, cond_code = -1;
        uint32_t ts = 0;
        float power = 0.0f, energy = 0.0f;

        if (!parse_int_strict(f[0], &id) || id <= 0 || id > 255 ||
            !parse_time_to_unix(f[1], &ts) ||
            !parse_float_strict(f[2], &power) || power < 0.0f ||
            !parse_float_strict(f[3], &energy) || energy < 0.0f ||
            !parse_int_strict(f[4], &load_code) || load_code <= 0 || load_code > 255 ||
            (cond_code = condition_to_code(f[5])) < 0) {
            log_task3("Error 04: invalid data at line %d", line_num);
            continue;
        }

        uint8_t pkt[PACKET_LENGTH];
        pkt[0] = PACKET_START_BYTE;
        pkt[1] = PACKET_LENGTH;
        pkt[2] = (uint8_t)id;
        write_u32_be(&pkt[3], ts);
        write_float_be(&pkt[7], power);
        write_float_be(&pkt[11], energy);
        pkt[15] = (uint8_t)load_code;
        pkt[16] = (uint8_t)cond_code;
        pkt[17] = calc_checksum(pkt);
        pkt[18] = PACKET_STOP_BYTE;

        for (int i = 0; i < PACKET_LENGTH; i++) {
            fprintf(fout, "%02X%c", pkt[i], (i == PACKET_LENGTH - 1) ? '\n' : ' ');
        }
    }

    seen_free(&seen);
    fclose(fout);
    fclose(fin);
    return true;
}

// TRUONG HOP 2: Chuyen doi DAT -> CSV 
static bool parse_hex_packet(const char* line, uint8_t* out_pkt, int* out_len) {
    int count = 0;
    const char* p = line;

    while (*p != '\0') {
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '\0') break;

        if (!isxdigit((unsigned char)p[0]) || !isxdigit((unsigned char)p[1])) {
            return false;
        }
        if (p[2] != '\0' && p[2] != ' ' && p[2] != '\t') {
            return false;
        }
        if (count >= PACKET_LENGTH) {
            return false;
        }

        char hex[3] = { p[0], p[1], '\0' };
        out_pkt[count++] = (uint8_t)strtoul(hex, NULL, 16);
        p += 2;
    }

    *out_len = count;
    return (count == PACKET_LENGTH);
}

bool convert_dat_to_csv(const char* input_file, const char* output_file) {
    FILE* fin = fopen(input_file, "r");
    if (fin == NULL) {
        log_task3("Error 01: input file not found or not accessible");
        return false;
    }

    FILE* fout = fopen(output_file, "w");
    if (fout == NULL) {
        fclose(fin);
        log_task3("Error 07: cannot override output file");
        return false;
    }

    fprintf(fout, "id,time,power,energy,load,condition\n");

    SeenList seen;
    seen_init(&seen);
    char line[MAX_LINE_LEN];
    int line_num = 0;
    time_t now = time(NULL);

    while (fgets(line, sizeof(line), fin) != NULL) {
        strip_newline(line);
        if (line[0] == '\0') continue;
        line_num++;

        int first_line = 0;
        if (seen_check_and_add(&seen, line, line_num, &first_line)) {
            log_task3("Error 06: data at line %d and %d are duplicated", first_line, line_num);
            continue;
        }

        uint8_t pkt[PACKET_LENGTH];
        int actual_len = 0;
        if (!parse_hex_packet(line, pkt, &actual_len) ||
            pkt[0] != PACKET_START_BYTE ||
            pkt[PACKET_LENGTH - 1] != PACKET_STOP_BYTE ||
            pkt[1] != (uint8_t)actual_len ||
            pkt[2] == 0 ||
            pkt[17] != calc_checksum(pkt)) {
            log_task3("Error 05: data packet error at line %d", line_num);
            continue;
        }

        uint32_t ts = read_u32_be(&pkt[3]);
        const char* cond_str = code_to_condition(pkt[16]);
        if ((time_t)ts > now || cond_str == NULL) {
            log_task3("Error 05: data packet error at line %d", line_num);
            continue;
        }

        time_t t_val = (time_t)ts;
        struct tm* local_tm = localtime(&t_val);
        if (local_tm == NULL) {
            log_task3("Error 05: data packet error at line %d", line_num);
            continue;
        }

        char time_buf[32];
        strftime(time_buf, sizeof(time_buf), "%Y:%m:%d %H:%M:%S", local_tm);

        float power = read_float_be(&pkt[7]);
        float energy = read_float_be(&pkt[11]);

        fprintf(fout, "%u,%s,%.1f,%.1f,%u,%s\n",
            (unsigned)pkt[2], time_buf, power, energy, (unsigned)pkt[15], cond_str);
    }

    seen_free(&seen);
    fclose(fout);
    fclose(fin);
    return true;
}
int main(int argc, char* argv[]) {
    if (argc != 3) {
        log_task3("Error 03: invalid command");
        return EXIT_FAILURE;
    }

    const char* in_file = argv[1];
    const char* out_file = argv[2];

    if (has_extension(in_file, ".csv") && has_extension(out_file, ".dat")) {
        return convert_csv_to_dat(in_file, out_file) ? EXIT_SUCCESS : EXIT_FAILURE;
    }

    if (has_extension(in_file, ".dat") && has_extension(out_file, ".csv")) {
        return convert_dat_to_csv(in_file, out_file) ? EXIT_SUCCESS : EXIT_FAILURE;
    }

    log_task3("Error 03: invalid command");
    return EXIT_FAILURE;
}