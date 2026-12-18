#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <math.h>
#include <float.h>
#include <string.h>
#include "kp.h"

/** Читает число штатной функцией fscanf; проверяет только разделитель.
 * stream — поток, x — результат, line_end — достигнута ли граница строки.
 * Возвращает READ_OK, READ_EOF, READ_BAD_VALUE или READ_IO_ERROR. */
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

/** Дочитывает текущую строку stdin; возвращает статус, отмечая лишний текст.
 * Внутренняя функция модуля; число не преобразует. */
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

/** Читает одно число из stdin и проверяет остаток текущей строки.
 * x — выходной параметр; возвращает статус чтения и проверки. */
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

/** Проверяет cfg обычными сравнениями, включая исключение NaN и Inf.
 * Верхняя граница Q0 защищает сумму 30 отклонений от переполнения.
 * Возвращает 1 при допустимых настройках, иначе 0. */
int validate_config(system_config_t cfg) {
    return cfg.q0 > 0.0 && cfg.q0 <= DBL_MAX / (N_ANALYZE + 1)
        && cfg.tolerance_percent >= 0.0
        && cfg.warn_percent > cfg.tolerance_percent
        && cfg.warn_percent <= DBL_MAX;
}

/** Реализует кусочно-заданную математическую модель.
 * x — предварительно проверенная скорость. Возвращает показатель Q(x). */
double calculate_q(double x) {
    if (x < 350.0) return 2.0 * (x - 350.0) + 5.0;
    else if (x <= 650.0) return 0.5 * (x - 500.0) * (x - 500.0) + 45.0;
    else return 2.0 * log(x - 650.0 + 2.0) + 60.0;
}

/** Определяет состояние процесса по отклонению Q от Q0.
 * q_val — показатель качества; cfg — настройки, передаваемые по значению.
 * Возвращает state_result_t: состояние и процент абсолютного отклонения. */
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

/** Читает пункт меню из stdin и проверяет его целочисленность и диапазон.
 * choice — адрес результата. Возвращает статус чтения и проверки. */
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

/** Формирует замер с заданным статусом и номером, без вычисленного Q.
 * Используется при ошибках чтения в ручном и потоковом режимах. */
static measurement_t make_error_measurement(MeasurementStatus status, int number) {
    measurement_t m = { MEASURE_OK, 0, 0.0, 0.0,{ STATE_SYS_ERR, 0.0 } };
    m.status = status;
    m.number = number;
    return m;
}

/** Проверяет x, вычисляет Q и определяет состояние по cfg.
 * number — номер замера (0 для ручного режима). Возвращает готовый замер. */
measurement_t process_measurement(double x, int number, system_config_t cfg) {
    measurement_t m = { MEASURE_OK, 0, 0.0, 0.0,{ STATE_SYS_ERR, 0.0 } };

    m.number = number;
    m.x = x;
    if (!validate_config(cfg)) m.status = MEASURE_INVALID_CONFIG;
    else if (!(x >= X_MIN && x <= X_MAX)) m.status = MEASURE_OUT_OF_RANGE;
    else {
        m.q = calculate_q(x);
        m.control = evaluate_state(m.q, cfg);
    }
    return m;
}

/** Выполняет цикл ручной проверки по cfg, используя функции интерфейса.
 * prompt выводит приглашение, handler получает результат или ошибку.
 * Возвращает READ_OK при вводе 0, READ_EOF или READ_IO_ERROR. */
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

/** Получает три новых параметра; применяет их только после полной проверки.
 * cfg — изменяемые настройки; prompt — вывод приглашений.
 * Возвращает CONFIG_OK или конкретный статус ошибки/конца ввода. */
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

/** Последовательно обрабатывает stream (не более 70 измерений) по cfg.
 * handler выводит замер; verbose = 0 подавляет корректные замеры.
 * with_statistics управляет накоплением и расчётом статистики.
 * interactive = 1 позволяет дочитать строку stdin при выходе в меню.
 * При включённой статистике передаёт первые 30 Q в статистический модуль; возвращает итог. */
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

/** Открывает filename в режиме чтения, вызывает monitor_stream и закрывает файл.
 * cfg — настройки; handler — обработчик; verbose — вывод замеров.
 * with_statistics управляет расчётом статистики.
 * Возвращает результат, включая ошибки открытия и закрытия. */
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

/** Выбирает stdin для "-" или файл filename; возвращает итог мониторинга.
 * cfg, handler, verbose, interactive и with_statistics передаются потоковому модулю. */
monitor_result_t monitor_source(const char* filename, system_config_t cfg,
    MeasurementHandler handler, int verbose, int interactive, int with_statistics) {
    if (filename && strcmp(filename, "-") == 0)
        return monitor_stream(stdin, cfg, handler, verbose, interactive, with_statistics);
    return monitor_file(filename, cfg, handler, verbose, with_statistics);
}

/* Вспомогательные функции консольного вывода. */
/** Возвращает русское обозначение состояния state для вывода; возвращает указатель на строку. */
static const char* state_text(StateCode state) {
    switch (state) {
    case STATE_NORMAL: return "НОРМА";
    case STATE_WARNING: return "ПРЕДУПРЕЖДЕНИЕ";
    case STATE_ALARM: return "АВАРИЯ";
    default: return "НЕТ СИГНАЛА";
    }
}

/** Выводит приглашение для поля field; current — прежняя настройка.
 * Возвращаемого значения нет. Вызывается из kp.c перед чтением. */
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

/** Выводит готовый замер m или сообщение об ошибке в stderr.
 * Вызывается после каждого измерения в обоих режимах. Возвращаемого значения нет. */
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
        fprintf(stderr, "X=%.2f -> Q=%.2f | ", m.x, m.q);
        fprintf(stderr, "Отклонение: %.2f%% | Статус: %s\n",
            m.control.deviation_percent, state_text(m.control.state));
        return;
    }
    if (m.number > 0) fprintf(stderr, " Состояние: %s", state_text(STATE_SYS_ERR));
    fprintf(stderr, "\n");
}

/** Выводит итог result и диагностику источника source.
 * with_statistics включает вывод статистики по q0; при ошибке сообщает об отсутствии данных.
 * Возвращаемого значения нет. */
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

/** Выводит рассчитанную статистику stats относительно базового q0.
 * Для пустого набора сообщает об отсутствии данных. Ничего не возвращает. */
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
