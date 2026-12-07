#include "Header1.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <stdbool.h>
#include <errno.h>
#include <limits.h>
#include <math.h>

//viet file log
void log_error(Task1Error code) {
	const char* desc = NULL;
	switch (code) {
	case ERR_INVALID_COMMAND:   desc = "invalid command"; break;
	case ERR_INVALID_ARGUMENT:  desc = "invalid argument"; break;
	case ERR_LOAD_NOT_EXIST:    desc = "load file not exist"; break;
	case ERR_INVALID_LOAD_FILE: desc = "invalid load file"; break;
	case ERR_FILE_ACCESS:       desc = "file access denied"; break;
	default: return;
	}
	FILE* log_fp = fopen(LOG_FILE_TASK1, "w");
	if (log_fp != NULL) {
		fprintf(log_fp, "Error %02d: %s\n", (int)code, desc);
		fclose(log_fp);
	}
}

static bool positive_check_int(const char* str, int* out_value) {
	if (str == NULL || *str == '\0' || *str == '-' || *str == '+' || *str == ' ')return false;
	char* endptr = NULL;
	errno = 0;
	long val = strtol(str, &endptr, 10);//chuyen sang co so 10
	if (errno == ERANGE || endptr == str || *endptr != '\0' || val <= 0 || val > INT_MAX) return false;
	*out_value = (int)val;
	return true;
}

//ham sinh 100k gia tri
static double random_value(void) {
	double r1 = (double)rand();
	double r2 = (double)rand();
	double max_1 = (double)RAND_MAX + 1.0;
	return (r1 * max_1 + r2) / (max_1 * max_1);
}
static double random_range(double min_val, double max_val) {
	return min_val + random_value() * (max_val - min_val);
}
//check gia tri đau vao
Task1Error parse_arg(int argc, char* argv[], Config* cfg) {
	cfg->load_file = NULL;
	cfg->num_sensors = DEFAULT_NUM_SENSORS;
	cfg->sampling = DEFAULT_SAMPLING_SEC;
	cfg->interval = DEFAULT_INTERVAL_HR;

	bool has_l = false, has_n = false, has_s = false, has_i = false;

	for (int i = 1; i < argc; i++) {
		if (strcmp(argv[i], "-l") == 0) {
			if (has_l || i + 1 >= argc || argv[i + 1][0] == '-') {
				return ERR_INVALID_COMMAND;
			}
			cfg->load_file = argv[++i];
			has_l = true;
		}
		else if (strcmp(argv[i], "-n") == 0) {
			if (has_n || i + 1 >= argc) {
				return ERR_INVALID_COMMAND;
			}
			if (!positive_check_int(argv[++i], &cfg->num_sensors)) {
				return ERR_INVALID_ARGUMENT;
			}
			has_n = true;
		}
		else if (strcmp(argv[i], "-s") == 0) {
			if (has_s || i + 1 >= argc) {
				return ERR_INVALID_COMMAND;
			}
			if (!positive_check_int(argv[++i], &cfg->sampling) || cfg->sampling < MIN_SAMPLING_SEC) {
				return ERR_INVALID_ARGUMENT;
			}
			has_s = true;
		}
		else if (strcmp(argv[i], "-i") == 0) {
			if (has_i || i + 1 >= argc) {
				return ERR_INVALID_COMMAND;
			}
			if (!positive_check_int(argv[++i], &cfg->interval) || cfg->interval < MIN_INTERVAL_HR) {
				return ERR_INVALID_ARGUMENT;
			}
			has_i = true;
		}
		else {
			return ERR_INVALID_COMMAND;
		}
	} // <-- DAU NGOAC DONG VONG FOR PHAI O DAY

	if (!has_l || cfg->load_file == NULL) {
		return ERR_INVALID_COMMAND;
	}
	return ERR_NONE;
}
//doc csv
Task1Error read_load_specs_csv(const char* filename, LoadSpec** out_spec, size_t* count) {
	FILE* fp = fopen(filename, "r");
	if (fp == NULL) {
		return ERR_LOAD_NOT_EXIST;
	}

	char line[MAX_LINE_LEN];
	if (fgets(line, sizeof(line), fp) == NULL ||
		strstr(line, "code") == NULL || strstr(line, "failure") == NULL) {
		fclose(fp);
		return ERR_INVALID_LOAD_FILE;
	}

	size_t capacity = 512;
	size_t index_cnt = 0;
	LoadSpec* spec = malloc(capacity * sizeof(LoadSpec));
	if (spec == NULL) {
		fclose(fp);
		return ERR_INVALID_LOAD_FILE;
	}

	while (fgets(line, sizeof(line), fp) != NULL) {
		if (line[0] == '\n' || line[0] == '\r') {
			continue;
		}
		LoadSpec item;
		char extra;
		// Sua &item.name thanh item.name va kiem tra du 5 truong
		if (sscanf(line, "%d,%63[^,],%lf,%lf,%lf %c",
			&item.code, item.name,
			&item.min_power, &item.max_power, &item.failure_power, &extra) != 5 ||
			item.code <= 0 || item.min_power < 0.0 ||
			item.max_power < item.min_power || item.failure_power < item.max_power) {
			free(spec);
			fclose(fp);
			return ERR_INVALID_LOAD_FILE;
		}

		if (index_cnt >= capacity) {
			capacity *= 2;
			LoadSpec* cap_temp = realloc(spec, capacity * sizeof(LoadSpec));
			if (cap_temp == NULL) {
				free(spec);
				fclose(fp);
				return ERR_INVALID_LOAD_FILE;
			}
			spec = cap_temp;
		}
		spec[index_cnt++] = item;
	}

	fclose(fp);
	if (index_cnt == 0) {
		free(spec);
		return ERR_INVALID_LOAD_FILE;
	}

	*out_spec = spec;
	*count = index_cnt;
	return ERR_NONE;
}

//main
Task1Error run_simulation(const Config* cfg, const LoadSpec* load, size_t load_cnt) {
	Sensor* sensor = malloc((size_t)cfg->num_sensors * sizeof(Sensor));
	if (sensor == NULL) {
		return ERR_FILE_ACCESS;
	}

	for (int i = 0; i < cfg->num_sensors; i++) {
		sensor[i].id = i + 1;
		sensor[i].load_index = rand() % (int)load_cnt;
		sensor[i].is_failed = false;
	}

	FILE* out = fopen(OUTPUT_FILENAME, "w");
	if (out == NULL) {
		free(sensor);
		return ERR_FILE_ACCESS;
	}

	fprintf(out, "id,time,power,load\n");

	time_t endtime = time(NULL);
	time_t starttime = endtime - (time_t)cfg->interval * 3600;
	char timebuf[32];

	for (time_t t = starttime; t <= endtime; t += cfg->sampling) {
		struct tm* local_time = localtime(&t);
		if (local_time == NULL) {
			fclose(out);
			free(sensor);
			return ERR_FILE_ACCESS;
		}
		strftime(timebuf, sizeof(timebuf), "%Y:%m:%d %H:%M:%S", local_time);

		// Vong for cam bien phai nam TRONG vong for thoi gian
		for (int i = 0; i < cfg->num_sensors; i++) {
			const LoadSpec* spec1 = &load[sensor[i].load_index];
			double power = 0.0;

			if (!sensor[i].is_failed) {
				if (random_value() < FAILURE_PROBABILITY) {
					power = random_range(spec1->failure_power + 0.1,
						spec1->failure_power * 1.2 + 0.1);
					sensor[i].is_failed = true;
				}
				else {
					power = random_range(0.0, spec1->max_power);
				}
			}

			power = round(power * 10.0) / 10.0;
			fprintf(out, "%d,%s,%.1f,%d\n", sensor[i].id, timebuf, power, spec1->code);
		}
	}

	fclose(out);
	free(sensor);
	return ERR_NONE;
}

int main(int argc, char* argv[]) {
	Config cfg;
	Task1Error err = parse_arg(argc, argv, &cfg);
	if (err != ERR_NONE) {
		log_error(err);
		return EXIT_FAILURE;
	}

	srand((unsigned int)time(NULL));

	LoadSpec* load = NULL;
	size_t load_cnt = 0;
	err = read_load_specs_csv(cfg.load_file, &load, &load_cnt);
	if (err != ERR_NONE) {
		log_error(err);
		return EXIT_FAILURE;
	}

	err = run_simulation(&cfg, load, load_cnt);
	free(load);

	if (err != ERR_NONE) {
		log_error(err);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}