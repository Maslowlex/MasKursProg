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
    STATE_NORMAL = 0, STATE_WARNING, STATE_ALARM, STATE_SYS_ERR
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
    MEASURE_OK, MEASURE_BAD_VALUE, MEASURE_OUT_OF_RANGE, MEASURE_IO_ERROR,
    MEASURE_INVALID_CONFIG
} MeasurementStatus;

typedef struct {
    MeasurementStatus status;
    int number;
    double x;
    double q;
    state_result_t control;
} measurement_t;

typedef enum {
    MONITOR_OK, MONITOR_EMPTY, MONITOR_OPEN_ERROR, MONITOR_CLOSE_ERROR,
    MONITOR_MEASUREMENT_ERROR, MONITOR_INVALID_CONFIG
} MonitorStatus;

typedef struct {
    MonitorStatus status;
    int received;
    statistics_t stats;
    int ended_by_eof;
} monitor_result_t;

typedef enum {
    INPUT_X, INPUT_Q0, INPUT_TOLERANCE, INPUT_WARNING
} InputField;

typedef enum {
    CONFIG_OK, CONFIG_BAD_INPUT, CONFIG_INVALID, CONFIG_EOF, CONFIG_IO_ERROR
} ConfigStatus;

/* Тип функции вывода приглашения для ввода. */
typedef void (*InputPrompt)(InputField field, double current);
/* Тип функции обработки результата измерения. */
typedef void (*MeasurementHandler)(measurement_t measurement);

/**
 * Назначение: Чтение числа стандартной функцией fscanf с проверкой следующего символа-разделителя.
 * Параметры:
 *   stream - указатель на входной поток.
 *   x - указатель для записи считанного числа.
 *   line_end - указатель на признак конца строки или потока (1 — конец, 0 — не достигнут).
 * Возвращает: READ_OK, READ_EOF, READ_BAD_VALUE или READ_IO_ERROR.
 */
ReadStatus read_double(FILE* stream, double* x, int* line_end);

/**
 * Назначение: Чтение одного числа из stdin с проверкой остатка текущей строки.
 * Параметры:
 *   x - указатель для записи считанного числа.
 * Возвращает: READ_OK, READ_EOF, READ_BAD_VALUE или READ_IO_ERROR.
 */
ReadStatus read_manual_line(double* x);

/**
 * Назначение: Чтение и проверка целочисленного номера пункта главного меню.
 * Параметры:
 *   choice - указатель для записи выбранного пункта меню.
 * Возвращает: READ_OK, READ_EOF, READ_BAD_VALUE или READ_IO_ERROR.
 */
ReadStatus read_menu_choice(MenuChoice* choice);

/**
 * Назначение: Проверка допустимости настроек контроля и верхней границы Q0, защищающей сумму
 *   отклонений от переполнения.
 * Параметры:
 *   cfg - настройки контроля (базовое Q0, допуск нормы и порог предупреждения).
 * Возвращает: 1 при допустимых настройках, иначе 0.
 */
int validate_config(system_config_t cfg);

/**
 * Назначение: Расчёт показателя качества по кусочно-заданной математической модели.
 * Параметры:
 *   x - предварительно проверенное значение скорости перемешивания (об/мин).
 * Возвращает: вычисленное значение Q(X).
 */
double calculate_q(double x);

/**
 * Назначение: Определение состояния процесса по отклонению показателя качества от базового
 *   значения.
 * Параметры:
 *   q_val - рассчитанный показатель качества Q.
 *   cfg - настройки контроля (базовое Q0, допуск нормы и порог предупреждения).
 * Возвращает: структуру state_result_t с состоянием и процентом абсолютного отклонения; при
 *   некорректных данных — STATE_SYS_ERR с нулевым отклонением.
 */
state_result_t evaluate_state(double q_val, system_config_t cfg);

/**
 * Назначение: Проверка входных данных, вычисление Q и определение состояния процесса.
 * Параметры:
 *   x - значение скорости перемешивания (об/мин).
 *   number - номер измерения (0 для ручного режима).
 *   cfg - настройки контроля (базовое Q0, допуск нормы и порог предупреждения).
 * Возвращает: структуру measurement_t с результатом измерения или кодом ошибки.
 */
measurement_t process_measurement(double x, int number, system_config_t cfg);

/**
 * Назначение: Последовательная ручная проверка вводимых пользователем значений до ввода 0 или
 *   завершения потока.
 * Параметры:
 *   cfg - настройки контроля (базовое Q0, допуск нормы и порог предупреждения).
 *   prompt - указатель на функцию вывода приглашений; NULL отключает вывод.
 *   handler - указатель на функцию обработки результата измерения; NULL отключает её вызов.
 * Возвращает: READ_OK при вводе 0, READ_EOF при конце потока или READ_IO_ERROR при ошибке ввода.
 */
ReadStatus run_manual(system_config_t cfg, InputPrompt prompt,
    MeasurementHandler handler);

/**
 * Назначение: Ввод новых параметров контроля и обновление настроек только после полной проверки.
 * Параметры:
 *   cfg - указатель на изменяемые настройки контроля.
 *   prompt - указатель на функцию вывода приглашений; NULL отключает вывод.
 * Возвращает: CONFIG_OK при успешном изменении, CONFIG_BAD_INPUT при ошибочном числе,
 *   CONFIG_INVALID при недопустимых настройках, CONFIG_EOF или CONFIG_IO_ERROR.
 */
ConfigStatus configure_system(system_config_t* cfg, InputPrompt prompt);

/**
 * Назначение: Потоковая обработка до 70 измерений без закрытия входного потока; при необходимости —
 *   расчёт статистики.
 * Параметры:
 *   stream - указатель на входной поток.
 *   cfg - настройки контроля (базовое Q0, допуск нормы и порог предупреждения).
 *   handler - указатель на функцию обработки результата измерения; NULL отключает её вызов.
 *   verbose - признак вывода корректных замеров (1); при 0 передаются только ошибки.
 *   interactive - признак дочитывания текущей строки stdin перед возвратом в меню.
 *   with_statistics - признак накопления первых 30 Q и расчёта статистики (1 — включить, 0 —
 *   отключить).
 * Возвращает: структуру monitor_result_t со статусом, количеством принятых замеров, статистикой
 *   (если включена) и признаком EOF.
 */
monitor_result_t monitor_stream(FILE* stream, system_config_t cfg,
    MeasurementHandler handler, int verbose, int interactive, int with_statistics);

/**
 * Назначение: Открытие файла, обработка измерений через monitor_stream и закрытие файла.
 * Параметры:
 *   filename - имя входного файла.
 *   cfg - настройки контроля (базовое Q0, допуск нормы и порог предупреждения).
 *   handler - указатель на функцию обработки результата измерения; NULL отключает её вызов.
 *   verbose - признак вывода корректных замеров (1); при 0 передаются только ошибки.
 *   with_statistics - признак накопления первых 30 Q и расчёта статистики (1 — включить, 0 —
 *   отключить).
 * Возвращает: структуру monitor_result_t, включая возможную ошибку открытия или закрытия файла.
 */
monitor_result_t monitor_file(const char* filename, system_config_t cfg,
    MeasurementHandler handler, int verbose, int with_statistics);

/**
 * Назначение: Выбор источника данных: файл или стандартный поток ввода.
 * Параметры:
 *   filename - имя файла либо строка "-" для использования stdin.
 *   cfg - настройки контроля (базовое Q0, допуск нормы и порог предупреждения).
 *   handler - указатель на функцию обработки результата измерения; NULL отключает её вызов.
 *   verbose - признак вывода корректных замеров (1); при 0 передаются только ошибки.
 *   interactive - признак дочитывания текущей строки stdin перед возвратом в меню.
 *   with_statistics - признак накопления первых 30 Q и расчёта статистики (1 — включить, 0 —
 *   отключить).
 * Возвращает: структуру monitor_result_t с итогом обработки выбранного источника.
 */
monitor_result_t monitor_source(const char* filename, system_config_t cfg,
    MeasurementHandler handler, int verbose, int interactive, int with_statistics);

/**
 * Назначение: Вывод приглашения для ввода измерения или параметра настройки.
 * Параметры:
 *   field - код поля, для которого требуется ввод.
 *   current - текущее значение настройки (для INPUT_X не используется).
 * Возвращает: ничего (void).
 */
void show_prompt(InputField field, double current);

/**
 * Назначение: Вывод результата отдельного измерения или сообщения об ошибке в stderr.
 * Параметры:
 *   m - структура measurement_t с данными замера или кодом ошибки.
 * Возвращает: ничего (void).
 */
void show_measurement(measurement_t m);

/**
 * Назначение: Вывод итогов мониторинга или сообщения об ошибке; при включённом анализе — вывод
 *   статистики.
 * Параметры:
 *   result - указатель на результат мониторинга.
 *   source - имя файла или строка "-" для stdin.
 *   q0 - базовое значение показателя качества Q0.
 *   with_statistics - признак вывода статистики (1 — вывести, 0 — не выводить).
 * Возвращает: ничего (void).
 */
void report_monitor_result(const monitor_result_t* result, const char* source, double q0, int with_statistics);

/**
 * Назначение: Вывод статистических характеристик или сообщения об отсутствии данных.
 * Параметры:
 *   stats - структура statistics_t с результатами анализа.
 *   q0 - базовое значение показателя качества Q0.
 * Возвращает: ничего (void).
 */
void show_statistics(statistics_t stats, double q0);

#endif /* KP_H */
