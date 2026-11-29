#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <locale.h>
#include "kp.h"

SystemConfig config = { 45.0, 8.0, 20.0 };

void print_header() {
    printf("\n==========================================================\n");
    printf("             ПУЛЬТ УПРАВЛЕНИЯ МОНИТОРИНГОМ\n");
    printf("==========================================================\n");
    printf("Текущие настройки:\n");
    printf("  Q0 (базовое) = %.1f\n", config.q0);
    printf("  Допуск нормы = %.1f%%\n", config.tolerance_percent);
    printf("  Порог предупр = %.1f%%\n", config.warn_percent);
    printf("==========================================================\n");
    printf("1. Запустить мониторинг (имитация датчика из файла)\n");
    printf("2. Ручной ввод (проверка одного значения)\n");
    printf("3. Настроить пороги\n");
    printf("4. Выход\n");
    printf("Ваш выбор: ");
}

int main()
{
    setlocale(LC_ALL, "Russian");

    while (1) {
        print_header();
        int choice = 0;
        if (scanf("%d", &choice) != 1) {
            while (getchar() != '\n');
            continue;
        }
        while (getchar() != '\n');

        if (choice == 4) {
            printf("Завершение работы пульта.\n");
            break;
        }
        else if (choice == 3) {
            printf("\n--- НАСТРОЙКА ПОРОГОВ ---\n");
            printf("Введите новое базовое Q0 (текущее %.1f): ", config.q0);
            if (scanf("%lf", &config.q0) != 1) { while (getchar() != '\n'); continue; }

            printf("Введите новый допуск нормы %% (текущее %.1f): ", config.tolerance_percent);
            if (scanf("%lf", &config.tolerance_percent) != 1) { while (getchar() != '\n'); continue; }

            printf("Введите новый порог предупреждения %% (текущее %.1f): ", config.warn_percent);
            if (scanf("%lf", &config.warn_percent) != 1) { while (getchar() != '\n'); continue; }

            printf("Настройки обновлены!\n");
            while (getchar() != '\n');
        }
        else if (choice == 2) {
            printf("\n--- ПРОВЕРКА ОДНОГО ЗНАЧЕНИЯ ---\n");
            printf("Введите X (от %.0f до %.0f), 0 для выхода: ", X_MIN, X_MAX);

            double x = 0.0;
            while (1) {
                ReadStatus status = read_manual(&x);
                if (status != READ_OK) { printf("Ошибка. Введите число: "); continue; }
                if (x == 0) break;
                if (!validate_x(x)) { printf("Вне диапазона. Введите X: "); continue; }

                double q_val = calculate_q(x);
                double dev_percent = 0.0;
                int state = get_state_code(q_val, &config, &dev_percent);

                printf("Результат: Q = %.2f | Отклонение = %.1f%% | Состояние: ", q_val, dev_percent);
                print_state(state);
                printf("\n\nВведите X (0 для выхода): ");
            }
            while (getchar() != '\n');
        }
        else if (choice == 1) {
            printf("\n--- ЗАПУСК МОНИТОРИНГА ---\n");
            FILE* file = fopen(DATA_FILENAME, "r");
            if (!file) {
                printf("[СИСТЕМА] ОШИБКА: Датчик не отвечает (файл %s не найден).\n", DATA_FILENAME);
                printf("Состояние: "); print_state(STATE_SYS_ERR); printf("\n");
                continue;
            }

            double q_array[N_MEASUREMENTS];
            double x = 0.0;
            int i = 0;
            int error_flag = 0;

            while (i < N_MEASUREMENTS) {
                ReadStatus status = read_double(file, &x);

                if (status == READ_EOF) {
                    printf("[СИСТЕМА] Конец файла. Сбор данных завершен.\n");
                    break;
                }
                if (status == READ_BAD_VALUE) {
                    printf("[Замер %d] Состояние: ", i + 1);
                    print_state(STATE_SYS_ERR);
                    printf(" (Датчик передал мусор)\n");
                    error_flag = 1;
                    break;
                }

                if (!validate_x(x)) {
                    printf("[Замер %d] X = %.2f вне диапазона датчика.\n", i + 1, x);
                    printf("Состояние: "); print_state(STATE_SYS_ERR); printf("\n");
                    error_flag = 1;
                    break;
                }

                double q_val = calculate_q(x);
                q_array[i] = q_val;

                double dev_percent = 0.0;
                int state = get_state_code(q_val, &config, &dev_percent);

                printf("[Замер %2d] ", i + 1);

#ifdef DEBUG
                printf("X=%.1f -> Q=%.2f | ", x, q_val);
#endif

                printf("Статус: ");
                print_state(state);
                printf("\n");

                i++;
            }

            fclose(file);

            if (!error_flag && i > 0) {
                printf("----------------------------------------------------------\n");
                int analyze_count = (i < N_ANALYZE) ? i : N_ANALYZE;
                Statistics s = compute_statistics(q_array, analyze_count, config.q0);
                printf("Итог: Проанализировано %d значений.\n", analyze_count);
                printf("Значений ниже Q0(%.1f): %d\n", config.q0, s.count_below);
                printf("Среднее отклонение: %.2f\n", s.avg_dev);
            }
        }
        else {
            printf("Неверный пункт меню.\n");
        }
    }
    return 0;
}