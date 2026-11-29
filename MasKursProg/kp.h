#ifndef KP_H
#define KP_H

#include <stdio.h>

#define X_MIN 100.0
#define X_MAX 900.0
#define N_MEASUREMENTS 70
#define N_ANALYZE 30
#define DATA_FILENAME "data.txt"

#define STATE_NORMAL   0 
#define STATE_WARNING  1 
#define STATE_ALARM    2 
#define STATE_SYS_ERR  3 

typedef enum {
    READ_OK,
    READ_EOF,
    READ_BAD_VALUE
} ReadStatus;

typedef struct {
    double q0;                 
    double tolerance_percent;  
    double warn_percent;       
} SystemConfig;

typedef struct {
    int    count_below;
    double avg_dev;
} Statistics;

ReadStatus read_double(FILE* file, double* x);
ReadStatus read_manual(double* x);
int  validate_x(double x);
double calculate_q(double x);

int get_state_code(double q_val, const SystemConfig* cfg, double* deviation_percent_out);

Statistics compute_statistics(const double q_values[], int count, double q0);
void print_state(int state_code);

#endif