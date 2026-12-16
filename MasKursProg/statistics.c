#define _CRT_SECURE_NO_WARNINGS

#include <math.h>
#include "statistics.h"

/** Сохраняет q в *sample, если ещё не накоплены первые N_ANALYZE значений.
 * sample — изменяемая выборка для статистики, q — вычисленный показатель Q.
 * Возвращаемого значения нет. */
void collect_statistics(StatisticsSample* sample, double q) {
    if (sample && sample->count >= 0 && sample->count < N_ANALYZE) {
        sample->q_values[sample->count] = q;
        sample->count++;
    }
}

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

/** Объединяет две характеристики заполненной части выборки sample.
 * sample — массив и количество сохранённых Q; q0 — база сравнения.
 * Возвращает Statistics; для пустого набора среднее не определено (NAN). */
Statistics compute_statistics(const StatisticsSample* sample, double q0) {
    Statistics stats = { 0, 0, NAN };

    if (!sample || sample->count <= 0 || sample->count > N_ANALYZE) return stats;
    stats.analyzed = sample->count;
    stats.count_below = count_below_q0(sample->q_values, sample->count, q0);
    stats.avg_dev = average_absolute_deviation(sample->q_values, sample->count, q0);
    return stats;
}
