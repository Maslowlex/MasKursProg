#ifndef STATISTICS_H
#define STATISTICS_H

/** Результаты анализа выбранной части массива Q. */
typedef struct {
    int count_below;
    int analyzed;
    double avg_dev;
} Statistics;

/** Возвращает число элементов q_values[0..count-1] строго ниже q0;
 * при пустом наборе возвращает 0. */
int count_below_q0(const double q_values[], int count, double q0);
/** Возвращает среднее абсолютное отклонение элементов q_values от q0;
 * count — число элементов; для пустого набора возвращает NAN. */
double average_absolute_deviation(const double q_values[], int count, double q0);
/** Вычисляет обе характеристики для count элементов q_values относительно q0.
 * Для пустого набора возвращает analyzed = 0, count_below = 0, avg_dev = NAN. */
Statistics compute_statistics(const double q_values[], int count, double q0);

#endif
