#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <math.h>
#include <float.h>
#include <string.h>
#include "kp.h"

/**
 * Назначение: Дочитать остаток строки и проверить отсутствие лишнего текста.
 * Параметры:
 *   stream - входной поток.
 * Возвращает: статус чтения.
 */
static ReadStatus flush_line(FILE* stream) {
    int c;
    int extra = 0;

    while ((c = fgetc(stream)) != '\n' && c != EOF) {
        if (c != ' ' && c != '\t' && c != '\r' && c != '\v' && c != '\f')
            extra = 1;
    }
    if (ferror(stream)) return READ_IO_ERROR;
    return extra ? READ_BAD_VALUE : READ_OK;
}

/**
 * Назначение: Прочитать число через fscanf и проверить границу записи.
 * Параметры:
 *   stream - входной поток.
 *   x - адрес для записи числа.
 *   single_line - 1 для одного числа на строку, 0 для потокового ввода.
 *   line_end - адрес признака конца строки (NULL, если он не нужен).
 * Возвращает: READ_OK, READ_EOF, READ_BAD_VALUE или READ_IO_ERROR.
 */
ReadStatus read_double(FILE* stream, double* x, int single_line, int* line_end) {
    ReadStatus status = READ_OK;
    int end = 0;
    int converted = fscanf(stream, "%lf", x);
    int c;

    if (ferror(stream)) status = READ_IO_ERROR;
    else if (converted == EOF) {
        end = 1;
        status = READ_EOF;
    }
    else if (converted != 1) status = READ_BAD_VALUE;
    else {
        c = fgetc(stream);
        end = (c == '\n' || c == EOF);
        if (ferror(stream)) status = READ_IO_ERROR;
        else if (!end && c != ' ' && c != '\t' && c != '\r' && c != '\v' && c != '\f')
            status = READ_BAD_VALUE;
    }

    /* Меню, ручной режим и настройки допускают одно число на строку. */
    if (single_line && !end && status != READ_IO_ERROR) {
        ReadStatus tail = flush_line(stream);
        if (tail == READ_IO_ERROR) status = READ_IO_ERROR;
        else if (tail == READ_BAD_VALUE) status = READ_BAD_VALUE;
        end = 1;
    }
    if (line_end) *line_end = end;
    return status;
}

/**
 * Назначение: Прочитать целый номер пункта меню от 1 до 6.
 * Параметры:
 *   choice - адрес для записи выбранного пункта.
 * Возвращает: статус чтения.
 */
ReadStatus read_menu_choice(MenuChoice* choice) {
    double value;
    ReadStatus status = read_double(stdin, &value, 1, NULL);

    if (status != READ_OK) return status;
    if (!(value >= MENU_FILE && value <= MENU_STATISTICS) || value != (int)value)
        return READ_BAD_VALUE;
    *choice = (MenuChoice)(int)value;
    return READ_OK;
}

/**
 * Назначение: Рассчитать показатель качества.
 * Параметры:
 *   x - допустимая скорость перемешивания.
 * Возвращает: Q(X).
 */
double calculate_q(double x) {
    if (x < 350.0) return 2.0 * (x - 350.0) + 5.0;
    if (x <= 650.0) return 0.5 * (x - 500.0) * (x - 500.0) + 45.0;
    return 2.0 * log(x - 650.0 + 2.0) + 60.0;
}

/**
 * Назначение: Определить состояние по отклонению от Q0.
 * Параметры:
 *   q_val - показатель качества.
 *   cfg - настройки контроля.
 * Возвращает: состояние и относительное отклонение в процентах.
 */
state_result_t evaluate_state(double q_val, system_config_t cfg) {
    state_result_t result;
    double tolerance = cfg.q0 * (cfg.tolerance_percent / 100.0);
    double warning = cfg.q0 * (cfg.warn_percent / 100.0);

    result.deviation_percent = (fabs(q_val - cfg.q0) / cfg.q0) * 100.0;
    if (q_val >= cfg.q0 - tolerance && q_val <= cfg.q0 + tolerance)
        result.state = STATE_NORMAL;
    else if (q_val >= cfg.q0 - warning && q_val <= cfg.q0 + warning)
        result.state = STATE_WARNING;
    else
        result.state = STATE_ALARM;

    return result;
}

/**
 * Назначение: Проверить ввод и диапазон X, затем рассчитать Q и состояние.
 * Параметры:
 *   x - считанное значение.
 *   number - номер измерения (0 в ручном режиме).
 *   cfg - настройки контроля.
 *   status - статус чтения числа.
 * Возвращает: результат измерения или код ошибки.
 */
measurement_t process_measurement(double x, int number, system_config_t cfg, ReadStatus status) {
    measurement_t m = { MEASURE_OK, number, x, 0.0, { STATE_SYS_ERR, 0.0 } };

    if (status == READ_BAD_VALUE) m.status = MEASURE_BAD_VALUE;
    else if (status != READ_OK) m.status = MEASURE_IO_ERROR;
    else if (!(x >= X_MIN && x <= X_MAX)) m.status = MEASURE_OUT_OF_RANGE;
    else {
        m.q = calculate_q(x);
        m.control = evaluate_state(m.q, cfg);
    }

    return m;
}

/**
 * Назначение: Проверять вводимые вручную значения до ввода 0.
 * Параметры:
 *   cfg - настройки контроля.
 * Возвращает: READ_OK при выходе, READ_EOF или READ_IO_ERROR.
 */
ReadStatus run_manual(system_config_t cfg) {
    ReadStatus status;
    double x = 0.0;

    while (1) {
        printf("Введите X (от %.0f до %.0f), 0 для выхода: ", X_MIN, X_MAX);
        fflush(stdout);
        status = read_double(stdin, &x, 1, NULL);

        if (status == READ_EOF || status == READ_IO_ERROR) return status;
        if (status == READ_OK && x == 0.0) return READ_OK;
        show_measurement(process_measurement(x, 0, cfg, status));
    }
}

/**
 * Назначение: Ввести и проверить новые настройки; при ошибке сохранить старые.
 * Параметры:
 *   cfg - адрес изменяемых настроек.
 * Возвращает: статус чтения или READ_BAD_VALUE при недопустимых настройках.
 */
ReadStatus configure_system(system_config_t* cfg) {
    system_config_t pending = *cfg;
    ReadStatus status;
    double* target;
    int i;

    for (i = 0; i < 3; i++) {
        if (i == 0) {
            target = &pending.q0;
            printf("Введите новое базовое Q0 (текущее %.1f): ", *target);
        }
        else if (i == 1) {
            target = &pending.tolerance_percent;
            printf("Введите новый допуск нормы %% (текущее %.1f): ", *target);
        }
        else {
            target = &pending.warn_percent;
            printf("Введите новый порог предупреждения %% (текущее %.1f): ", *target);
        }
        fflush(stdout);
        status = read_double(stdin, target, 1, NULL);

        if (status != READ_OK) {
            if (status == READ_BAD_VALUE)
                fprintf(stderr, "Некорректное число. Настройки не изменены.\n");
            return status;
        }
    }

    if (!(pending.q0 > 0.0 && pending.q0 <= DBL_MAX &&
        pending.tolerance_percent >= 0.0 &&
        pending.warn_percent > pending.tolerance_percent &&
        pending.warn_percent <= DBL_MAX)) {
        fprintf(stderr, "Требуется Q0 > 0 и 0 <= допуск < порог предупреждения.\n"
            "Настройки не изменены.\n");
        return READ_BAD_VALUE;
    }

    *cfg = pending;
    fprintf(stderr, "Настройки обновлены!\n");
    return READ_OK;
}

/**
 * Назначение: Последовательно обработать до 70 измерений.
 * Параметры:
 *   stream - открытый поток.
 *   cfg - настройки контроля.
 *   verbose - 1 для вывода всех корректных замеров, 0 для вывода только ошибок.
 *   interactive - 1 для интерактивного stdin, 0 в остальных случаях.
 *   with_statistics - 1 для накопления и расчёта статистики, 0 без неё.
 * Возвращает: итог мониторинга, не закрывая поток.
 */
monitor_result_t monitor_stream(FILE* stream, system_config_t cfg,
    int verbose, int interactive, int with_statistics) {
    monitor_result_t result = { MONITOR_OK, 0, { 0, 0, 0.0 }, 0 };
    statistics_sample_t sample = { { 0.0 }, 0 };
    measurement_t m;
    ReadStatus status;
    double x = 0.0;
    int line_end = 1;

    while (result.received < N_MEASUREMENTS) {
        status = read_double(stream, &x, 0, &line_end);
        if (status == READ_EOF) {
            result.ended_by_eof = 1;
            if (result.received == 0) result.status = MONITOR_EMPTY;
            break;
        }

        m = process_measurement(x, result.received + 1, cfg, status);
        if (verbose || m.status != MEASURE_OK) show_measurement(m);
        if (m.status != MEASURE_OK) {
            result.status = MONITOR_MEASUREMENT_ERROR;
            break;
        }

        if (with_statistics) collect_statistics(&sample, m.q);
        result.received++;
    }

    if (interactive && !line_end && !ferror(stream)) {
        if (flush_line(stream) == READ_IO_ERROR)
            result.status = MONITOR_MEASUREMENT_ERROR;
    }

    if (with_statistics && result.status == MONITOR_OK)
        result.stats = compute_statistics(&sample, cfg.q0);

    return result;
}

/**
 * Назначение: Выбрать поток, выполнить мониторинг и вывести итог.
 * Параметры:
 *   filename - имя файла или "-" для stdin.
 *   cfg - настройки контроля.
 *   verbose - признак вывода замеров.
 *   interactive - признак интерактивного stdin.
 *   with_statistics - признак расчёта и вывода статистики.
 * Возвращает: статус завершения сеанса.
 */
MonitorStatus monitor_source(const char* filename, system_config_t cfg,
    int verbose, int interactive, int with_statistics) {
    monitor_result_t result = { MONITOR_OPEN_ERROR, 0, { 0, 0, 0.0 }, 0 };
    FILE* stream;

    if (strcmp(filename, "-") == 0) stream = stdin;
    else stream = fopen(filename, "r");

    if (stream) {
        result = monitor_stream(stream, cfg, verbose,
            interactive && stream == stdin, with_statistics);
        if (stream != stdin) fclose(stream);
    }

    report_monitor_result(&result, filename, cfg.q0, with_statistics);
    return result.status;
}

/**
 * Назначение: Показать результат измерения и причину состояния.
 * Параметры:
 *   m - результат замера.
 * Возвращает: ничего (void).
 */
void show_measurement(measurement_t m) {
    const char* state;
    const char* reason;

    if (m.number > 0) fprintf(stderr, "[Замер %2d] ", m.number);
    if (m.status != MEASURE_OK) {
        switch (m.status) {
        case MEASURE_BAD_VALUE:
            fprintf(stderr, "Некорректное число."); break;
        case MEASURE_OUT_OF_RANGE:
            fprintf(stderr, "X = %.2f вне диапазона датчика.", m.x); break;
        default:
            fprintf(stderr, "Ошибка чтения потока."); break;
        }
        fprintf(stderr, " Состояние: НЕТ СИГНАЛА\n");
        return;
    }

    switch (m.control.state) {
    case STATE_NORMAL:
        state = "НОРМА";
        reason = "отклонение в пределах нормы";
        break;
    case STATE_WARNING:
        state = "ПРЕДУПРЕЖДЕНИЕ";
        reason = "превышен допуск нормы";
        break;
    case STATE_ALARM:
        state = "АВАРИЯ";
        reason = "превышен порог предупреждения";
        break;
    default:
        state = "НЕТ СИГНАЛА";
        reason = "некорректные данные";
        break;
    }

    fprintf(stderr, "X=%.2f -> Q=%.2f | Отклонение: %.2f%% | Статус: %s\n",
        m.x, m.q, m.control.deviation_percent, state);
    fprintf(stderr, "Причина: %s.\n", reason);
}

/**
 * Назначение: Вывести итог сеанса и готовые статистические характеристики.
 * Параметры:
 *   result - адрес результата мониторинга.
 *   source - имя файла или "-" для stdin.
 *   q0 - базовое значение Q0.
 *   with_statistics - признак вывода статистики.
 * Возвращает: ничего (void).
 */
void report_monitor_result(const monitor_result_t* result, const char* source,
    double q0, int with_statistics) {
    switch (result->status) {
    case MONITOR_OK:
        if (result->ended_by_eof)
            fprintf(stderr, "[СИСТЕМА] Конец потока. Получено %d из %d замеров.\n",
                result->received, N_MEASUREMENTS);
        fprintf(stderr, "----------------------------------------------------------\n");
        fprintf(stderr, "Итог: Получено %d измерений.\n", result->received);
        break;
    case MONITOR_EMPTY:
        fprintf(stderr, "[СИСТЕМА] %s не содержит данных.\n",
            strcmp(source, "-") == 0 ? "Стандартный поток" : "Файл");
        fprintf(stderr, "Состояние: НЕТ СИГНАЛА\n");
        break;
    case MONITOR_OPEN_ERROR:
        fprintf(stderr, "[СИСТЕМА] ОШИБКА: Не удалось открыть файл %s.\n", source);
        fprintf(stderr, "Состояние: НЕТ СИГНАЛА\n");
        break;
    case MONITOR_MEASUREMENT_ERROR:
        break;
    }

    if (with_statistics) {
        fprintf(stderr, "\n--- СТАТИСТИЧЕСКИЙ АНАЛИЗ ---\n");
        if (result->stats.analyzed == 0)
            fprintf(stderr, "Нет данных для статистического анализа.\n");
        else {
            fprintf(stderr, "Проанализировано %d значений.\n", result->stats.analyzed);
            fprintf(stderr, "Значений ниже Q0(%.1f): %d\n", q0, result->stats.count_below);
            fprintf(stderr, "Среднее абсолютное отклонение: %.2f\n", result->stats.avg_dev);
        }
    }
}
