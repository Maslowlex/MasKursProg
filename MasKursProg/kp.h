#ifndef KP_H
#define KP_H

#include <stdio.h>

#define X_MIN 100.0
#define X_MAX 900.0
#define N_MEASUREMENTS 70
#define N_ANALYZE 30
#define DATA_FILENAME "data.txt"

typedef enum {
    READ_OK, READ_EOF, READ_BAD_VALUE, READ_IO_ERROR
} ReadStatus;

typedef enum {
    STATE_NORMAL = 0, STATE_WARNING, STATE_ALARM, STATE_SYS_ERR
} StateCode;

typedef enum {
    MENU_FILE = 1, MENU_MANUAL, MENU_CONFIG, MENU_EXIT, MENU_STDIN
} MenuChoice;

typedef struct {
    double q0;
    double tolerance_percent;
    double warn_percent;
} SystemConfig;

typedef struct {
    StateCode state;
    double deviation_percent;
} StateResult;

typedef struct {
    int count_below;
    int analyzed;
    double sum_dev;
} Statistics;

typedef enum {
    MEASURE_OK, MEASURE_BAD_VALUE, MEASURE_OUT_OF_RANGE, MEASURE_IO_ERROR,
    MEASURE_INVALID_CONFIG
} MeasurementStatus;

typedef struct {
    MeasurementStatus status;
    int number; 
    double x;
    double q;
    StateResult control;
} Measurement;

typedef enum {
    MONITOR_OK, MONITOR_EMPTY, MONITOR_OPEN_ERROR, MONITOR_CLOSE_ERROR,
    MONITOR_MEASUREMENT_ERROR, MONITOR_INVALID_CONFIG
} MonitorStatus;

typedef struct {
    MonitorStatus status;
    int received;
    Statistics stats;
    double avg_dev;
    int ended_by_eof;
} MonitorResult;

typedef enum {
    INPUT_X, INPUT_Q0, INPUT_TOLERANCE, INPUT_WARNING
} InputField;

typedef enum {
    CONFIG_OK, CONFIG_BAD_INPUT, CONFIG_INVALID, CONFIG_EOF, CONFIG_IO_ERROR
} ConfigStatus;

typedef void (*InputPrompt)(InputField field, double current);
typedef void (*MeasurementHandler)(const Measurement* measurement);

ReadStatus read_double(FILE* stream, double* x);
ReadStatus read_manual(double* x);
ReadStatus read_menu_choice(MenuChoice* choice);
int validate_x(double x);
int validate_config(const SystemConfig* cfg);
double calculate_q(double x);
StateResult get_state_code(double q_val, const SystemConfig* cfg);
Statistics compute_statistics(Statistics stats, double q_val, double q0);
Measurement process_measurement(double x, int number, const SystemConfig* cfg);
ReadStatus run_manual(const SystemConfig* cfg, InputPrompt prompt,
    MeasurementHandler handler);
ConfigStatus configure_system(SystemConfig* cfg, InputPrompt prompt);
MonitorResult monitor_stream(FILE* stream, const SystemConfig* cfg,
    MeasurementHandler handler);
MonitorResult monitor_file(const char* filename, const SystemConfig* cfg,
    MeasurementHandler handler);
MonitorResult monitor_source(const char* filename, const SystemConfig* cfg,
    int interactive, MeasurementHandler handler);
ReadStatus stdin_status(void);

void show_prompt(InputField field, double current);
void show_measurement(const Measurement* measurement);
void show_monitor_result(MonitorResult result, const char* source,
    const SystemConfig* cfg);

#endif
