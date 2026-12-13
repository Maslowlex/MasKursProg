#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif

#include <math.h>
#include "statistics.h"

/** Подсчитывает число значений строго меньше базового Q0.
 * q_values — массив Q, count — количество анализируемых элементов,
 * q0 — базовое значение. Возвращает количество; для пустого набора — 0. */
int count_below_q0(const double q_values[], int count, double q0) {
    int i;
    int below = 0;

    if (!q_values || count <= 0) return 0;
    for (i = 0; i < count; i++) {
        if (q_values[i] < q0) below++;
    }
    return below;
}

/** Вычисляет среднее абсолютное отклонение от Q0 в единицах Q.
 * q_values — массив Q, count — количество элементов, q0 — базовое значение.
 * Возвращает сумму |Q[i] - Q0| / count; при пустом наборе — NAN. */
double average_absolute_deviation(const double q_values[], int count, double q0) {
    int i;
    double sum_dev = 0.0;

    if (!q_values || count <= 0) return NAN;
    for (i = 0; i < count; i++) {
        sum_dev += fabs(q_values[i] - q0);
    }
    return sum_dev / count;
}

/** Объединяет две статистические характеристики в структуру Statistics.
 * q_values — массив Q, count — число выбранных элементов, q0 — база сравнения.
 * Возвращает количество проанализированных значений, число Q < Q0 и среднее.
 * Для пустого набора среднее не определено (NAN). */
Statistics compute_statistics(const double q_values[], int count, double q0) {
    Statistics stats = { 0, 0, NAN };

    if (!q_values || count <= 0) return stats;
    stats.analyzed = count;
    stats.count_below = count_below_q0(q_values, count, q0);
    stats.avg_dev = average_absolute_deviation(q_values, count, q0);
    return stats;
}
