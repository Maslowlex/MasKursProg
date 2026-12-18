#define N_ANALYZE 30

/** Массив только для статистического анализа первых N_ANALYZE значений Q. */
typedef struct {
    double q_values[N_ANALYZE];
    int count;
} statistics_sample_t;

/** Добавляет q в *sample, пока не набраны первые N_ANALYZE значений.
 * Ничего не возвращает. */
void collect_statistics(statistics_sample_t* sample, double q);

/** Результаты анализа выбранной части массива Q. */
typedef struct {
    int count_below;
    int analyzed;
    double avg_dev;
} statistics_t;

/** Возвращает число элементов q_values[0..count-1] строго ниже q0;
 * при пустом наборе возвращает 0. */
int count_below_q0(const double q_values[], int count, double q0);
/** Возвращает среднее абсолютное отклонение элементов q_values от q0;
 * count — число элементов; для пустого набора возвращает NAN. */
double average_absolute_deviation(const double q_values[], int count, double q0);
/** Вычисляет обе характеристики для заполненной части sample относительно q0.
 * Для пустого набора возвращает analyzed = 0, count_below = 0, avg_dev = NAN. */
statistics_t compute_statistics(const statistics_sample_t* sample, double q0);
