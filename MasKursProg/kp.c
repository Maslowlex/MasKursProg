#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <math.h>
#include <ctype.h>
#include <string.h>
#include "kp.h"

/** Читает одно вещественное число из потока stream (файл или stdin).
 * Поддерживает точку и запятую, а также экспоненциальную запись.
 * stream — входной поток; x — адрес переменной для результата.
 * Возвращает READ_OK, READ_EOF, READ_BAD_VALUE или READ_IO_ERROR.
 * Число обрабатывается посимвольно, без массива и без зависимости от LC_NUMERIC. */
ReadStatus read_double(FILE* stream, double* x) {
    int c;
    int sign = 1;
    int has_digit = 0;
    int valid = 1;
    int exponent = 0;
    int exp_sign = 1;
    int exp_digits = 0;
    long double value = 0.0L;
    long double fraction = 0.1L;
    double result;

    if (!stream || !x) return READ_IO_ERROR;

    do {
        c = fgetc(stream);
    } while (c != EOF && isspace((unsigned char)c));
    if (c == EOF) return ferror(stream) ? READ_IO_ERROR : READ_EOF;

    if (c == '+' || c == '-') {
        if (c == '-') sign = -1;
        c = fgetc(stream);
    }

    while (c >= '0' && c <= '9') {
        value = value * 10.0L + (c - '0');
        has_digit = 1;
        c = fgetc(stream);
    }

    if (c == '.' || c == ',') {
        c = fgetc(stream);
        while (c >= '0' && c <= '9') {
            value += (c - '0') * fraction;
            fraction *= 0.1L;
            has_digit = 1;
            c = fgetc(stream);
        }
    }
    if (!has_digit) valid = 0;

    if (c == 'e' || c == 'E') {
        c = fgetc(stream);
        if (c == '+' || c == '-') {
            if (c == '-') exp_sign = -1;
            c = fgetc(stream);
        }
        while (c >= '0' && c <= '9') {
            if (exponent < 10000) {
                exponent = exponent * 10 + (c - '0');
                if (exponent > 10000) exponent = 10000;
            }
            exp_digits = 1;
            c = fgetc(stream);
        }
        if (!exp_digits) valid = 0;
    }

    while (c != EOF && !isspace((unsigned char)c)) {
        valid = 0;
        c = fgetc(stream);
    }
    if (ferror(stream)) return READ_IO_ERROR;
    if (c != EOF && ungetc(c, stream) == EOF) return READ_IO_ERROR;
    if (!valid || !isfinite(value)) return READ_BAD_VALUE;

    if (exponent != 0 && value != 0.0L)
        value *= powl(10.0L, (long double)(exp_sign * exponent));
    result = (double)(sign * value);
    if (!isfinite(result)) return READ_BAD_VALUE;

    *x = result;
    return READ_OK;
}

/** Считывает одно число с клавиатуры и очищает остаток строки.
 * x — адрес переменной для числа.
 * Возвращает статус чтения; лишние непробельные символы считаются ошибкой. */
ReadStatus read_manual(double* x) {
    ReadStatus status;
    int c;
    int bad_tail = 0;

    status = read_double(stdin, x);
    if (status == READ_EOF || status == READ_IO_ERROR) return status;

    while ((c = getchar()) != '\n' && c != EOF) {
        if (!isspace((unsigned char)c)) bad_tail = 1;
    }
    if (ferror(stdin)) return READ_IO_ERROR;
    if (status != READ_OK || bad_tail) return READ_BAD_VALUE;
    return READ_OK;
}

/** Проверяет допустимость скорости перемешивания.
 * x — скорость в об/мин. Возвращает 1 при допустимом x, иначе 0. */
int validate_x(double x) {
    return isfinite(x) && x >= X_MIN && x <= X_MAX;
}

/** Проверяет настройки до их применения.
 * cfg — адрес настроек. Возвращает 1 при Q0 > 0 и 0 <= допуск < порог,
 * если все значения конечны; иначе возвращает 0. */
int validate_config(const SystemConfig* cfg) {
    return cfg && isfinite(cfg->q0) && isfinite(cfg->tolerance_percent)
        && isfinite(cfg->warn_percent) && cfg->q0 > 0.0
        && cfg->tolerance_percent >= 0.0
        && cfg->warn_percent > cfg->tolerance_percent;
}

/** Реализует кусочно-заданную математическую модель.
 * x — предварительно проверенная скорость. Возвращает показатель Q(x). */
double calculate_q(double x) {
    if (x < 350.0) return 2.0 * (x - 350.0) + 5.0;
    else if (x <= 650.0) return 0.5 * (x - 500.0) * (x - 500.0) + 45.0;
    else return 2.0 * log(x - 650.0 + 2.0) + 60.0;
}

/** Определяет состояние процесса по отклонению Q от Q0.
 * q_val — показатель качества; cfg — адрес настроек.
 * Возвращает StateResult: состояние и процент абсолютного отклонения. */
StateResult get_state_code(double q_val, const SystemConfig* cfg) {
    StateResult result = { STATE_SYS_ERR, 0.0 };
    double tolerance;
    double warning;
    double diff;

    if (!validate_config(cfg) || !isfinite(q_val)) return result;

    diff = fabs(q_val - cfg->q0);
    result.deviation_percent = (diff / cfg->q0) * 100.0;
    tolerance = cfg->q0 * (cfg->tolerance_percent / 100.0);
    warning = cfg->q0 * (cfg->warn_percent / 100.0);

    if (q_val >= cfg->q0 - tolerance && q_val <= cfg->q0 + tolerance)
        result.state = STATE_NORMAL;
    else if (q_val >= cfg->q0 - warning && q_val <= cfg->q0 + warning)
        result.state = STATE_WARNING;
    else
        result.state = STATE_ALARM;

    return result;
}

/** Накапливает статистику по одному новому значению без массива.
 * stats — предыдущий накопитель; q_val — новый Q; q0 — базовое Q0.
 * Возвращает обновленную структуру Statistics. */
Statistics compute_statistics(Statistics stats, double q_val, double q0) {
    if (q_val < q0) stats.count_below++;
    stats.sum_dev += fabs(q_val - q0);
    stats.analyzed++;
    return stats;
}

/** Читает пункт меню из stdin и проверяет его целочисленность и диапазон.
 * choice — адрес результата. Возвращает статус чтения и проверки. */
ReadStatus read_menu_choice(MenuChoice* choice) {
    double value;
    ReadStatus status;

    if (!choice) return READ_IO_ERROR;
    status = read_manual(&value);
    if (status != READ_OK) return status;
    if (value < MENU_FILE || value > MENU_STDIN || value != (int)value)
        return READ_BAD_VALUE;
    *choice = (MenuChoice)(int)value;
    return READ_OK;
}

/** Проверяет x, вычисляет Q и определяет состояние по cfg.
 * number — номер замера (0 для ручного режима). Возвращает готовый замер. */
Measurement process_measurement(double x, int number, const SystemConfig* cfg) {
    Measurement m = { MEASURE_OK, 0, 0.0, 0.0,{ STATE_SYS_ERR, 0.0 } };

    m.number = number;
    m.x = x;
    if (!validate_config(cfg)) m.status = MEASURE_INVALID_CONFIG;
    else if (!validate_x(x)) m.status = MEASURE_OUT_OF_RANGE;
    else {
        m.q = calculate_q(x);
        m.control = get_state_code(m.q, cfg);
    }
    return m;
}

/** Выполняет цикл ручной проверки по cfg, используя функции интерфейса.
 * prompt выводит приглашение, handler получает результат или ошибку.
 * Возвращает READ_OK при вводе 0, READ_EOF или READ_IO_ERROR. */
ReadStatus run_manual(const SystemConfig* cfg, InputPrompt prompt,
    MeasurementHandler handler) {
    Measurement m = { MEASURE_BAD_VALUE, 0, 0.0, 0.0,{ STATE_SYS_ERR, 0.0 } };
    ReadStatus status;
    double x;

    while (1) {
        if (prompt) prompt(INPUT_X, 0.0);
        status = read_manual(&x);
        if (status == READ_EOF || status == READ_IO_ERROR) return status;
        if (status == READ_OK && x == 0.0) return READ_OK;
        if (status == READ_BAD_VALUE) {
            m.status = MEASURE_BAD_VALUE;
            m.x = 0.0;
            m.q = 0.0;
            m.control.state = STATE_SYS_ERR;
            m.control.deviation_percent = 0.0;
        }
        else {
            m = process_measurement(x, 0, cfg);
        }
        if (handler) handler(&m);
    }
}

/** Получает три новых параметра; применяет их только после полной проверки.
 * cfg — изменяемые настройки; prompt — вывод приглашений.
 * Возвращает CONFIG_OK или конкретный статус ошибки/конца ввода. */
ConfigStatus configure_system(SystemConfig* cfg, InputPrompt prompt) {
    SystemConfig pending;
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
        status = read_manual(target);
        if (status == READ_EOF) return CONFIG_EOF;
        if (status == READ_IO_ERROR) return CONFIG_IO_ERROR;
        if (status != READ_OK) return CONFIG_BAD_INPUT;
    }
    if (!validate_config(&pending)) return CONFIG_INVALID;
    *cfg = pending;
    return CONFIG_OK;
}

/** Обрабатывает поток по cfg; handler получает каждый результат измерения.
 * Хранит только текущий замер и накопитель. Возвращает результат сеанса.
 * Не закрывает поток и не выводит текст. */
MonitorResult monitor_stream(FILE* stream, const SystemConfig* cfg,
    MeasurementHandler handler) {
    MonitorResult result = { MONITOR_OK, 0,{ 0, 0, 0.0 }, 0.0, 0 };
    Measurement m;
    ReadStatus status;
    double x;

    if (!stream || !validate_config(cfg)) {
        result.status = MONITOR_INVALID_CONFIG;
        return result;
    }
    while (result.received < N_MEASUREMENTS) {
        x = 0.0;
        status = read_double(stream, &x);
        if (status == READ_EOF) {
            result.ended_by_eof = 1;
            if (result.received == 0) result.status = MONITOR_EMPTY;
            break;
        }
        if (status == READ_OK) {
            m = process_measurement(x, result.received + 1, cfg);
        }
        else {
            m.status = status == READ_BAD_VALUE ? MEASURE_BAD_VALUE : MEASURE_IO_ERROR;
            m.number = result.received + 1;
            m.x = 0.0;
            m.q = 0.0;
            m.control.state = STATE_SYS_ERR;
            m.control.deviation_percent = 0.0;
        }
        if (handler) handler(&m);
        if (m.status != MEASURE_OK) {
            result.status = MONITOR_MEASUREMENT_ERROR;
            return result;
        }
        if (result.received < N_ANALYZE)
            result.stats = compute_statistics(result.stats, m.q, cfg->q0);
        result.received++;
    }
    if (result.stats.analyzed > 0)
        result.avg_dev = result.stats.sum_dev / result.stats.analyzed;
    return result;
}

/** Открывает filename и запускает мониторинг по cfg с обработчиком handler.
 * Закрывает файл после чтения. Возвращает итог, включая ошибки файла. */
MonitorResult monitor_file(const char* filename, const SystemConfig* cfg,
    MeasurementHandler handler) {
    MonitorResult result = { MONITOR_OPEN_ERROR, 0,{ 0, 0, 0.0 }, 0.0, 0 };
    FILE* file;

    if (!filename) return result;
    file = fopen(filename, "r");
    if (!file) return result;
    result = monitor_stream(file, cfg, handler);
    if (fclose(file) != 0) result.status = MONITOR_CLOSE_ERROR;
    return result;
}

/** Направляет filename в файловый мониторинг или stdin для аргумента "-".
 * interactive включает очистку остатка строки; cfg — настройки,
 * handler — обработчик измерений. Возвращает итог мониторинга. */
MonitorResult monitor_source(const char* filename, const SystemConfig* cfg,
    int interactive, MeasurementHandler handler) {
    MonitorResult result;
    int c;

    if (!filename || strcmp(filename, "-") != 0)
        return monitor_file(filename, cfg, handler);
    result = monitor_stream(stdin, cfg, handler);
    if (interactive && stdin_status() == READ_OK) {
        while ((c = getchar()) != '\n' && c != EOF) {}
        if (ferror(stdin)) {
            result.status = MONITOR_MEASUREMENT_ERROR;
        }
    }
    return result;
}

/** Проверяет индикаторы ошибок и конца стандартного потока.
 * Параметров нет. Возвращает READ_IO_ERROR, READ_EOF или READ_OK. */
ReadStatus stdin_status(void) {
    if (ferror(stdin)) return READ_IO_ERROR;
    if (feof(stdin)) return READ_EOF;
    return READ_OK;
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
void show_measurement(const Measurement* m) {
    if (m->number > 0) fprintf(stderr, "[Замер %2d] ", m->number);
    switch (m->status) {
    case MEASURE_BAD_VALUE:
        fprintf(stderr, "Некорректное число."); break;
    case MEASURE_OUT_OF_RANGE:
        fprintf(stderr, "X = %.2f вне диапазона датчика.", m->x); break;
    case MEASURE_IO_ERROR:
        fprintf(stderr, "Ошибка чтения потока."); break;
    case MEASURE_INVALID_CONFIG:
        fprintf(stderr, "Некорректные настройки."); break;
    case MEASURE_OK:
        if (m->number == 0)
            fprintf(stderr, "Результат: Q = %.2f | ", m->q);
#ifdef DEBUG
        else
            fprintf(stderr, "X=%.2f -> Q=%.2f | ", m->x, m->q);
#endif
        fprintf(stderr, "Отклонение: %.2f%% | Статус: %s\n",
            m->control.deviation_percent, state_text(m->control.state));
        return;
    }
    if (m->number > 0) fprintf(stderr, " Состояние: %s", state_text(STATE_SYS_ERR));
    fprintf(stderr, "\n");
}

/** Выводит итог result и диагностику источника source по настройкам cfg.
 * Не вычисляет статистику. Возвращаемого значения нет. */
void show_monitor_result(MonitorResult result, const char* source,
    const SystemConfig* cfg) {
    switch (result.status) {
    case MONITOR_OK:
        if (result.ended_by_eof)
            fprintf(stderr, "[СИСТЕМА] Конец потока. Получено %d из %d замеров.\n",
                result.received, N_MEASUREMENTS);
        fprintf(stderr, "----------------------------------------------------------\n");
        fprintf(stderr, "Итог: Получено %d измерений.\n", result.received);
        fprintf(stderr, "Проанализировано %d значений.\n", result.stats.analyzed);
        fprintf(stderr, "Значений ниже Q0(%.1f): %d\n", cfg->q0, result.stats.count_below);
        fprintf(stderr, "Среднее абсолютное отклонение: %.2f\n", result.avg_dev);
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
        return;
    }
    fprintf(stderr, "Состояние: %s\n", state_text(STATE_SYS_ERR));
}
