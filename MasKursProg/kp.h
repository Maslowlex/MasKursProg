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

typedef void (*InputPrompt)(InputField field, double current);
typedef void (*MeasurementHandler)(measurement_t measurement);

/** Читает число из stream в *x; отмечает конец строки через *line_end; возвращает статус. */
ReadStatus read_double(FILE* stream, double* x, int* line_end);
/** Читает число в *x из stdin и проверяет остаток строки; возвращает статус. */
ReadStatus read_manual_line(double* x);
/** Читает пункт меню в *choice; возвращает статус проверки. */
ReadStatus read_menu_choice(MenuChoice* choice);
/** Проверяет cfg; возвращает 1 для допустимых настроек, иначе 0. */
int validate_config(system_config_t cfg);
/** Вычисляет Q для допустимого x и возвращает его. */
double calculate_q(double x);
/** Оценивает q_val по cfg; возвращает состояние и процент отклонения. */
state_result_t evaluate_state(double q_val, system_config_t cfg);
/** Обрабатывает x с номером number по cfg; возвращает замер. */
measurement_t process_measurement(double x, int number, system_config_t cfg);
/** Выполняет ручную проверку по cfg, prompt и handler; возвращает статус ввода. */
ReadStatus run_manual(system_config_t cfg, InputPrompt prompt,
    MeasurementHandler handler);
/** Изменяет *cfg после проверки ввода с prompt; возвращает статус настройки. */
ConfigStatus configure_system(system_config_t* cfg, InputPrompt prompt);
/** Обрабатывает stream по cfg с handler; verbose управляет выводом замеров,
 * interactive — очисткой строки stdin; with_statistics — расчётом статистики.
 * Возвращает итог, не закрывая поток. */
monitor_result_t monitor_stream(FILE* stream, system_config_t cfg,
    MeasurementHandler handler, int verbose, int interactive, int with_statistics);
/** Обрабатывает файл filename по cfg с handler; verbose управляет выводом замеров.
 * with_statistics включает расчёт статистики. Возвращает итог и закрывает файл. */
monitor_result_t monitor_file(const char* filename, system_config_t cfg,
    MeasurementHandler handler, int verbose, int with_statistics);
/** Выбирает filename или stdin; cfg, handler, verbose, interactive и with_statistics — параметры мониторинга.
 * Возвращает итог. */
monitor_result_t monitor_source(const char* filename, system_config_t cfg,
    MeasurementHandler handler, int verbose, int interactive, int with_statistics);

/** Выводит приглашение для field с текущим значением current; ничего не возвращает. */
void show_prompt(InputField field, double current);
/** Выводит замер measurement или ошибку в stderr; ничего не возвращает. */
void show_measurement(measurement_t measurement);
/** Выводит итог result для source в stderr; with_statistics включает вывод статистики относительно q0. */
void report_monitor_result(const monitor_result_t* result, const char* source, double q0, int with_statistics);
/** Выводит статистику stats относительно q0 в stderr. */
void show_statistics(statistics_t stats, double q0);
