#ifndef TASK3_H
#define TASK3_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define PACKET_START_BYTE  0x1A
#define PACKET_STOP_BYTE   0x1F
#define PACKET_LENGTH      19      // 0x13 bytes

#define MAX_LINE_LEN       256
#define LOG_FILE_TASK3     "task3.log"

//khai bao cac ham chinh
void log_task3(const char* fmt, ...);
bool convert_csv_to_dat(const char* input_file, const char* output_file);
bool convert_dat_to_csv(const char* input_file, const char* output_file);

#endif 