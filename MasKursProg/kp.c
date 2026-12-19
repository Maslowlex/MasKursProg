#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <math.h>
#include <float.h>
#include <string.h>
#include "kp.h"

/**
 * Назначение: Чтение числа стандартной функцией fscanf с проверкой следующего символа-разделителя.
 * Параметры:
 *   stream - указатель на входной поток.
 *   x - указатель для записи считанного числа.
 *   line_end - указатель на признак конца строки или потока (1 — конец, 0 — не достигнут).
 * Возвращает: READ_OK, READ_EOF, READ_BAD_VALUE или READ_IO_ERROR.
 */
ReadStatus read_double(FILE* stream, double* x, int* line_end) {
    int converted;
    int c;

    if (!stream || !x || !line_end) return READ_IO_ERROR;
    *line_end = 0;
    converted = fscanf(stream, "%lf", x);
    if (ferror(stream)) return READ_IO_ERROR;
    if (converted == EOF) {
        *line_end = 1;
        return READ_EOF;
    }
    if (converted != 1) return READ_BAD_VALUE;

    /* fscanf может прочитать только числовой префикс, например 500abc.
     * Один символ проверяет границу записи, не разбирая само число. */
    c = fgetc(stream);
    *line_end = (c == '\n' || c == EOF);
    if (ferror(stream)) return READ_IO_ERROR;
    if (c == EOF || c == '\n' || c == '\r' || c == ' ' ||
        c == '\t' || c == '\v' || c == '\f') return READ_OK;
    return READ_BAD_VALUE;
}

/**
 * Назначение: Дочитывание текущей строки стандартного потока до перевода строки или EOF с проверкой
 *   лишнего текста.
 * Параметры: отсутствуют.
 * Возвращает: READ_OK, если остаток строки пуст или содержит только пробельные символы;
 *   READ_BAD_VALUE при лишнем тексте; READ_IO_ERROR при ошибке чтения.
 */
static ReadStatus flush_stdin_line(void) {
    int c;
    int extra = 0;

    while ((c = getchar()) != '\n' && c != EOF) {
        if (c != ' ' && c != '\t' && c != '\r' &&
            c != '\v' && c != '\f') extra = 1;
    }
    if (ferror(stdin)) return READ_IO_ERROR;
    return extra ? READ_BAD_VALUE : READ_OK;
}

/**
 * Назначение: Чтение одного числа из stdin с проверкой остатка текущей строки.
 * Параметры:
 *   x - указатель для записи считанного числа.
 * Возвращает: READ_OK, READ_EOF, READ_BAD_VALUE или READ_IO_ERROR.
 */
ReadStatus read_manual_line(double* x) {
    ReadStatus status;
    ReadStatus tail_status;
    int line_end;

    status = read_double(stdin, x, &line_end);
    if (status == READ_EOF || status == READ_IO_ERROR || line_end)
        return status;
    tail_status = flush_stdin_line();
    if (tail_status == READ_IO_ERROR) return READ_IO_ERROR;
    if (status != READ_OK || tail_status != READ_OK) return READ_BAD_VALUE;
    return READ_OK;
}

/**
 * Назначение: Проверка допустимости настроек контроля и верхней границы Q0, защищающей сумму
 *   отклонений от переполнения.
 * Параметры:
 *   cfg - настройки контроля (базовое Q0, допуск нормы и порог предупреждения).
 * Возвращает: 1 при допустимых настройках, иначе 0.
 */
int validate_config(system_config_t cfg) {
    return cfg.q0 > 0.0 && cfg.q0 <= DBL_MAX / (N_ANALYZE + 1)
        && cfg.tolerance_percent >= 0.0
        && cfg.warn_percent > cfg.tolerance_percent
        && cfg.warn_percent <= DBL_MAX;
}

/**
 * Назначение: Расчёт показателя качества по кусочно-заданной математической модели.
 * Параметры:
 *   x - предварительно проверенное значение скорости перемешивания (об/мин).
 * Возвращает: вычисленное значение Q(X).
 */
double calculate_q(double x) {
    if (x < 350.0) return 2.0 * (x - 350.0) + 5.0;
    if (x <= 650.0) return 0.5 * (x - 500.0) * (x - 500.0) + 45.0;
    return 2.0 * log(x - 650.0 + 2.0) + 60.0;
}

/**
 * Назначение: Определение состояния процесса по отклонению показателя качества от базового
 *   значения.
 * Параметры:
 *   q_val - рассчитанный показатель качества Q.
 *   cfg - настройки контроля (базовое Q0, допуск нормы и порог предупреждения).
 * Возвращает: структуру state_result_t с состоянием и процентом абсолютного отклонения; при
 *   некорректных данных — STATE_SYS_ERR с нулевым отклонением.
 */
state_result_t evaluate_state(double q_val, system_config_t cfg) {
    state_result_t result = { STATE_SYS_ERR, 0.0 };
    double tolerance;
    double warning;
    double diff;

    if (!validate_config(cfg) || !(q_val >= -DBL_MAX && q_val <= DBL_MAX)) return result;

    diff = fabs(q_val - cfg.q0);
    result.deviation_percent = (diff / cfg.q0) * 100.0;
    tolerance = cfg.q0 * (cfg.tolerance_percent / 100.0);
    warning = cfg.q0 * (cfg.warn_percent / 100.0);

    if (q_val >= cfg.q0 - tolerance && q_val <= cfg.q0 + tolerance)
        result.state = STATE_NORMAL;
    else if (q_val >= cfg.q0 - warning && q_val <= cfg.q0 + warning)
        result.state = STATE_WARNING;
    else
        result.state = STATE_ALARM;

    return result;
}

/**
 * Назначение: Чтение и проверка целочисленного номера пункта главного меню.
 * Параметры:
 *   choice - указатель для записи выбранного пункта меню.
 * Возвращает: READ_OK, READ_EOF, READ_BAD_VALUE или READ_IO_ERROR.
 */
ReadStatus read_menu_choice(MenuChoice* choice) {
    double value;
    ReadStatus status;

    if (!choice) return READ_IO_ERROR;
    status = read_manual_line(&value);
    if (status != READ_OK) return status;
    if (!(value >= MENU_FILE && value <= MENU_STATISTICS) || value != (int)value)
        return READ_BAD_VALUE;
    *choice = (MenuChoice)(int)value;
    return READ_OK;
}

/**
 * Назначение: Формирование результата ошибочного измерения без вычисления Q.
 * Параметры:
 *   status - код ошибки измерения.
 *   number - номер измерения (0 для ручного режима).
 * Возвращает: структуру measurement_t с заданным кодом, номером и состоянием STATE_SYS_ERR.
 */
static measurement_t make_error_measurement(MeasurementStatus status, int number) {
    measurement_t m = { status, number, 0.0, 0.0,{ STATE_SYS_ERR, 0.0 } };
    return m;
}

/**
 * Назначение: Проверка входных данных, вычисление Q и определение состояния процесса.
 * Параметры:
 *   x - значение скорости перемешивания (об/мин).
 *   number - номер измерения (0 для ручного режима).
 *   cfg - настройки контроля (базовое Q0, допуск нормы и порог предупреждения).
 * Возвращает: структуру measurement_t с результатом измерения или кодом ошибки.
 */
measurement_t process_measurement(double x, int number, system_config_t cfg) {
    measurement_t m = { MEASURE_OK, number, x, 0.0,{ STATE_SYS_ERR, 0.0 } };
    if (!validate_config(cfg)) m.status = MEASURE_INVALID_CONFIG;
    else if (!(x >= X_MIN && x <= X_MAX)) m.status = MEASURE_OUT_OF_RANGE;
    else {
        m.q = calculate_q(x);
        m.control = evaluate_state(m.q, cfg);
    }
    return m;
}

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
    MeasurementHandler handler) {
    measurement_t m;
    ReadStatus status;
    double x;

    while (1) {
        if (prompt) prompt(INPUT_X, 0.0);
        status = read_manual_line(&x);
        if (status == READ_EOF || status == READ_IO_ERROR) return status;
        if (status == READ_OK && x == 0.0) return READ_OK;
        if (status == READ_BAD_VALUE)
            m = make_error_measurement(MEASURE_BAD_VALUE, 0);
        else
            m = process_measurement(x, 0, cfg);
        if (handler) handler(m);
    }
}

/**
 * Назначение: Ввод новых параметров контроля и обновление настроек только после полной проверки.
 * Параметры:
 *   cfg - указатель на изменяемые настройки контроля.
 *   prompt - указатель на функцию вывода приглашений; NULL отключает вывод.
 * Возвращает: CONFIG_OK при успешном изменении, CONFIG_BAD_INPUT при ошибочном числе,
 *   CONFIG_INVALID при недопустимых настройках, CONFIG_EOF или CONFIG_IO_ERROR.
 */
ConfigStatus configure_system(system_config_t* cfg, InputPrompt prompt) {
    system_config_t pending;
    ReadStatus status;
    InputField field;
    double* target;

    if (!cfg) return CONFIG_INVALID;
    pending = *cfg;
    for (field = INPUT_Q0; field <= INPUT_WARNING; field++) {
        switch (field) {
        case INPUT_Q0: target = &pending.q0; break;
        case INPUT_TOLERANCE: target = &pending.tolerance_percent; break;
        default: target = &pending.warn_percent; break;
        }
        if (prompt) prompt(field, *target);
        status = read_manual_line(target);
        if (status == READ_EOF) return CONFIG_EOF;
        if (status == READ_IO_ERROR) return CONFIG_IO_ERROR;
        if (status != READ_OK) return CONFIG_BAD_INPUT;
    }
    if (!validate_config(pending)) return CONFIG_INVALID;
    *cfg = pending;
    return CONFIG_OK;
}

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
    MeasurementHandler handler, int verbose, int interactive, int with_statistics) {
    monitor_result_t result = { MONITOR_OK, 0,{ 0, 0, 0.0 }, 0 };
    statistics_sample_t sample = { { 0.0 }, 0 };
    measurement_t m;
    ReadStatus status;
    double x;
    int line_end = 1;

    if (!stream || !validate_config(cfg)) {
        result.status = MONITOR_INVALID_CONFIG;
        return result;
    }

    while (result.received < N_MEASUREMENTS) {
        status = read_double(stream, &x, &line_end);
        if (status == READ_EOF) {
            result.ended_by_eof = 1;
            if (result.received == 0) result.status = MONITOR_EMPTY;
            break;
        }

        if (status == READ_OK)
            m = process_measurement(x, result.received + 1, cfg);
        else
            m = make_error_measurement(
                status == READ_BAD_VALUE ? MEASURE_BAD_VALUE : MEASURE_IO_ERROR,
                result.received + 1);

        if (handler && (verbose || m.status != MEASURE_OK)) handler(m);
        if (m.status != MEASURE_OK) {
            result.status = MONITOR_MEASUREMENT_ERROR;
            break;
        }

        if (with_statistics)
            collect_statistics(&sample, m.q);
        result.received++;
    }

    /* Обработка строки нужна только при интерактивном возвращении в меню.
     * Для файла и аргумента '-' лишние данные не считываются. */
    if (interactive && stream == stdin && !line_end &&
        !ferror(stdin) && !feof(stdin)) {
        if (flush_stdin_line() == READ_IO_ERROR)
            result.status = MONITOR_MEASUREMENT_ERROR;
    }
    if (with_statistics && result.status == MONITOR_OK)
        result.stats = compute_statistics(&sample, cfg.q0);
    return result;
}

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
    MeasurementHandler handler, int verbose, int with_statistics) {
    monitor_result_t result = { MONITOR_OPEN_ERROR, 0,{ 0, 0, 0.0 }, 0 };
    FILE* file;

    if (!filename) return result;
    file = fopen(filename, "r");
    if (!file) return result;
    result = monitor_stream(file, cfg, handler, verbose, 0, with_statistics);
    if (fclose(file) != 0) {
        result.status = MONITOR_CLOSE_ERROR;
        if (with_statistics)
            result.stats = compute_statistics(NULL, cfg.q0);
    }
    return result;
}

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
    MeasurementHandler handler, int verbose, int interactive, int with_statistics) {
    if (filename && strcmp(filename, "-") == 0)
        return monitor_stream(stdin, cfg, handler, verbose, interactive, with_statistics);
    return monitor_file(filename, cfg, handler, verbose, with_statistics);
}

/* Вспомогательные функции консольного вывода. */
/**
 * Назначение: Преобразование кода состояния процесса в русское текстовое обозначение.
 * Параметры:
 *   state - код состояния процесса.
 * Возвращает: указатель на строку с названием состояния.
 */
static const char* state_text(StateCode state) {
    switch (state) {
    case STATE_NORMAL: return "НОРМА";
    case STATE_WARNING: return "ПРЕДУПРЕЖДЕНИЕ";
    case STATE_ALARM: return "АВАРИЯ";
    default: return "НЕТ СИГНАЛА";
    }
}

/**
 * Назначение: Вывод приглашения для ввода измерения или параметра настройки.
 * Параметры:
 *   field - код поля, для которого требуется ввод.
 *   current - текущее значение настройки (для INPUT_X не используется).
 * Возвращает: ничего (void).
 */
void show_prompt(InputField field, double current) {
    switch (field) {
    case INPUT_X:
        printf("Введите X (от %.0f до %.0f), 0 для выхода: ", X_MIN, X_MAX);
        break;
    case INPUT_Q0:
        printf("Введите новое базовое Q0 (текущее %.1f): ", current);
        break;
    case INPUT_TOLERANCE:
        printf("Введите новый допуск нормы %% (текущее %.1f): ", current);
        break;
    case INPUT_WARNING:
        printf("Введите новый порог предупреждения %% (текущее %.1f): ", current);
        break;
    }
    fflush(stdout);
}

/**
 * Назначение: Вывод результата отдельного измерения или сообщения об ошибке в stderr.
 * Параметры:
 *   m - структура measurement_t с данными замера или кодом ошибки.
 * Возвращает: ничего (void).
 */
void show_measurement(measurement_t m) {
    if (m.number > 0) fprintf(stderr, "[Замер %2d] ", m.number);
    switch (m.status) {
    case MEASURE_BAD_VALUE:
        fprintf(stderr, "Некорректное число."); break;
    case MEASURE_OUT_OF_RANGE:
        fprintf(stderr, "X = %.2f вне диапазона датчика.", m.x); break;
    case MEASURE_IO_ERROR:
        fprintf(stderr, "Ошибка чтения потока."); break;
    case MEASURE_INVALID_CONFIG:
        fprintf(stderr, "Некорректные настройки."); break;
    case MEASURE_OK:
        fprintf(stderr, "X=%.2f -> Q=%.2f | Отклонение: %.2f%% | Статус: %s\n",
            m.x, m.q, m.control.deviation_percent, state_text(m.control.state));
        return;
    }
    if (m.number > 0) fprintf(stderr, " Состояние: %s", state_text(STATE_SYS_ERR));
    fprintf(stderr, "\n");
}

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
void report_monitor_result(const monitor_result_t* result, const char* source, double q0, int with_statistics) {
    switch (result->status) {
    case MONITOR_OK:
        if (result->ended_by_eof)
            fprintf(stderr, "[СИСТЕМА] Конец потока. Получено %d из %d замеров.\n",
                result->received, N_MEASUREMENTS);
        fprintf(stderr, "----------------------------------------------------------\n");
        fprintf(stderr, "Итог: Получено %d измерений.\n", result->received);
        if (with_statistics) show_statistics(result->stats, q0);
        return;
    case MONITOR_EMPTY:
        fprintf(stderr, "[СИСТЕМА] %s не содержит данных.\n",
            strcmp(source, "-") == 0 ? "Стандартный поток" : "Файл");
        break;
    case MONITOR_OPEN_ERROR:
        fprintf(stderr, "[СИСТЕМА] ОШИБКА: Не удалось открыть файл %s.\n", source);
        break;
    case MONITOR_CLOSE_ERROR:
        fprintf(stderr, "[СИСТЕМА] Ошибка закрытия файла %s.\n", source);
        break;
    case MONITOR_INVALID_CONFIG:
        fprintf(stderr, "[СИСТЕМА] Некорректный поток или настройки.\n");
        break;
    case MONITOR_MEASUREMENT_ERROR:
        /* Сообщение о некорректном замере уже выведено обработчиком. */
        break;
    }
    if (result->status != MONITOR_MEASUREMENT_ERROR)
        fprintf(stderr, "Состояние: %s\n", state_text(STATE_SYS_ERR));
    if (with_statistics) show_statistics(result->stats, q0);
}

/**
 * Назначение: Вывод статистических характеристик или сообщения об отсутствии данных.
 * Параметры:
 *   stats - структура statistics_t с результатами анализа.
 *   q0 - базовое значение показателя качества Q0.
 * Возвращает: ничего (void).
 */
void show_statistics(statistics_t stats, double q0) {
    fprintf(stderr, "\n--- СТАТИСТИЧЕСКИЙ АНАЛИЗ ---\n");
    if (stats.analyzed == 0) {
        fprintf(stderr, "Нет данных для статистического анализа.\n");
        return;
    }
    fprintf(stderr, "Проанализировано %d значений.\n", stats.analyzed);
    fprintf(stderr, "Значений ниже Q0(%.1f): %d\n", q0, stats.count_below);
    fprintf(stderr, "Среднее абсолютное отклонение: %.2f\n", stats.avg_dev);
}
