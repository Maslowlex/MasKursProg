#ifndef KP_H
#define KP_H

#include <stdio.h>
#include "statistics.h"

#define X_MIN 100.0
#define X_MAX 900.0
#define N_MEASUREMENTS 70
#define DATA_FILENAME "data.txt"

typedef enum {
    READ_OK, READ_EOF, READ_BAD_VALUE, READ_IO_ERROR
} ReadStatus;

typedef enum {
    STATE_NORMAL, STATE_WARNING, STATE_ALARM, STATE_SYS_ERR
} StateCode;

typedef enum {
    MENU_FILE = 1, MENU_MANUAL, MENU_CONFIG, MENU_EXIT, MENU_STDIN, MENU_STATISTICS
} MenuChoice;

typedef struct {
    double q0;
    double tolerance_percent;
    double warn_percent;
} system_config_t;

typedef struct {
    StateCode state;
    double deviation_percent;
} state_result_t;

typedef enum {
    MEASURE_OK, MEASURE_BAD_VALUE, MEASURE_OUT_OF_RANGE, MEASURE_IO_ERROR
} MeasurementStatus;

typedef struct {
    MeasurementStatus status;
    int number;
    double x;
    double q;
    state_result_t control;
} measurement_t;

typedef enum {
    MONITOR_OK, MONITOR_EMPTY, MONITOR_OPEN_ERROR, MONITOR_MEASUREMENT_ERROR
} MonitorStatus;

typedef struct {
    MonitorStatus status;
    int received;
    statistics_t stats;
    int ended_by_eof;
} monitor_result_t;

/* Документирующие комментарии к функциям расположены в kp.c. */
ReadStatus read_double(FILE* stream, double* x, int single_line, int* line_end);
ReadStatus read_menu_choice(MenuChoice* choice);
double calculate_q(double x);
state_result_t evaluate_state(double q_val, system_config_t cfg);
measurement_t process_measurement(double x, int number, system_config_t cfg, ReadStatus status);
ReadStatus run_manual(system_config_t cfg);
ReadStatus configure_system(system_config_t* cfg);
monitor_result_t monitor_stream(FILE* stream, system_config_t cfg,
    int verbose, int interactive, int with_statistics);
MonitorStatus monitor_source(const char* filename, system_config_t cfg,
    int verbose, int interactive, int with_statistics);
void show_measurement(measurement_t m);
void report_monitor_result(const monitor_result_t* result, const char* source,
    double q0, int with_statistics);

#endif
