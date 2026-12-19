#define _CRT_SECURE_NO_WARNINGS

#include <math.h>
#include "statistics.h"

/**
 * Назначение: Сохранение очередного значения Q в статистическом массиве до достижения N_ANALYZE.
 * Параметры:
 *   sample - указатель на изменяемую статистическую выборку.
 *   q - очередное рассчитанное значение Q.
 * Возвращает: ничего (void).
 */
void collect_statistics(statistics_sample_t* sample, double q) {
    if (sample && sample->count >= 0 && sample->count < N_ANALYZE) {
        sample->q_values[sample->count] = q;
        sample->count++;
    }
}

/**
 * Назначение: Подсчёт количества элементов массива Q, строго меньших базового значения Q0.
 * Параметры:
 *   q_values - массив значений показателя качества Q.
 *   count - количество анализируемых элементов массива.
 *   q0 - базовое значение показателя качества Q0.
 * Возвращает: количество значений ниже Q0; при пустом наборе или NULL — 0.
 */
int count_below_q0(const double q_values[], int count, double q0) {
    int i;
    int below = 0;

    if (!q_values || count <= 0) return 0;
    for (i = 0; i < count; i++) {
        if (q_values[i] < q0) below++;
    }
    return below;
}

/**
 * Назначение: Расчёт среднего абсолютного отклонения значений Q от Q0 в единицах показателя
 *   качества.
 * Параметры:
 *   q_values - массив значений показателя качества Q.
 *   count - количество анализируемых элементов массива.
 *   q0 - базовое значение показателя качества Q0.
 * Возвращает: сумму абсолютных отклонений, делённую на количество элементов; при пустом наборе или
 *   NULL — NAN.
 */
double average_absolute_deviation(const double q_values[], int count, double q0) {
    int i;
    double sum_dev = 0.0;

    if (!q_values || count <= 0) return NAN;
    for (i = 0; i < count; i++) {
        sum_dev += fabs(q_values[i] - q0);
    }
    return sum_dev / count;
}

/**
 * Назначение: Расчёт количества значений ниже Q0 и среднего абсолютного отклонения по заполненной
 *   части статистической выборки.
 * Параметры:
 *   sample - указатель на статистическую выборку с массивом Q и числом сохранённых элементов.
 *   q0 - базовое значение показателя качества Q0.
 * Возвращает: структуру statistics_t с результатами анализа; при пустой или недопустимой выборке —
 *   analyzed = 0, count_below = 0, avg_dev = NAN.
 */
statistics_t compute_statistics(const statistics_sample_t* sample, double q0) {
    statistics_t stats = { 0, 0, NAN };

    if (!sample || sample->count <= 0 || sample->count > N_ANALYZE) return stats;
    stats.analyzed = sample->count;
    stats.count_below = count_below_q0(sample->q_values, sample->count, q0);
    stats.avg_dev = average_absolute_deviation(sample->q_values, sample->count, q0);
    return stats;
}
