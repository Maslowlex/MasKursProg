#ifndef STATISTICS_H
#define STATISTICS_H

#define N_ANALYZE 30

/* Массив только для статистического анализа. */
typedef struct {
    double q_values[N_ANALYZE];
    int count;
} statistics_sample_t;

typedef struct {
    int count_below;
    int analyzed;
    double avg_dev;
} statistics_t;

/* Документирующие комментарии расположены в statistics.c. */
void collect_statistics(statistics_sample_t* sample, double q);
int count_below_q0(const double q_values[], int count, double q0);
double average_absolute_deviation(const double q_values[], int count, double q0);
statistics_t compute_statistics(const statistics_sample_t* sample, double q0);

#endif
