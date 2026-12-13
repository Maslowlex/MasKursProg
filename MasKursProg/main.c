#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif

#include <stdio.h>
#include <locale.h>
#include <stdlib.h>
#include "kp.h"

/** Точка входа: вывод интерфейса и выбор функций обработки.*/
int main(int argc, char** argv) {
    SystemConfig config = { 45.0, 8.0, 20.0 };
    MenuChoice choice;
    ReadStatus status;
    ConfigStatus config_status;
    MonitorResult result = { MONITOR_EMPTY, 0, { 0.0 }, 0 };

    setlocale(LC_ALL, "Russian");
    setlocale(LC_NUMERIC, "C");

    if (argc > 2) {
        fprintf(stderr, "Использование: %s [имя_файла | -]\n", argv[0]);
        return EXIT_FAILURE;
    }
    if (argc == 2) {
        result = monitor_source(argv[1], config, show_measurement);
        show_monitor_result(&result, argv[1]);
        if (result.status == MONITOR_OK)
            show_statistics(analyze_monitor(&result, config.q0), config.q0);
        return result.status == MONITOR_OK ? EXIT_SUCCESS : EXIT_FAILURE;
    }

    printf("Добро пожаловать в систему мониторинга скорости перемешивания\n");
    printf("химического реактора. Программа считывает измерения X (об/мин),\n");
    printf("вычисляет показатель качества Q(X) и контролирует состояние процесса.\n");

    while (1) {
        printf("\n==========================================================\n");
        printf("             ПУЛЬТ УПРАВЛЕНИЯ МОНИТОРИНГОМ\n");
        printf("==========================================================\n");
        printf("Текущие настройки:\n");
        printf("  Q0 (базовое) = %.1f\n", config.q0);
        printf("  Допуск нормы = %.1f%%\n", config.tolerance_percent);
        printf("  Порог предупр = %.1f%%\n", config.warn_percent);
        printf("==========================================================\n");
        printf("1. Запустить мониторинг из файла %s\n", DATA_FILENAME);
        printf("2. Ручной ввод (проверка одного значения)\n");
        printf("3. Настроить пороги\n");
        printf("4. Выход\n");
        printf("5. Мониторинг из стандартного потока (stdin)\n");
        printf("6. Рассчитать статистику из файла %s\n", DATA_FILENAME);
        printf("Ваш выбор: ");
        fflush(stdout);

        status = read_menu_choice(&choice);
        if (status == READ_EOF) break;
        if (status == READ_IO_ERROR) {
            fprintf(stderr, "[СИСТЕМА] Ошибка стандартного потока ввода.\n");
            return EXIT_FAILURE;
        }
        if (status != READ_OK) {
            fprintf(stderr, "Неверный пункт меню.\n");
            continue;
        }
        if (choice == MENU_EXIT) break;

        switch (choice) {
        case MENU_FILE:
            fprintf(stderr, "\n--- ЗАПУСК МОНИТОРИНГА ИЗ ФАЙЛА ---\n");
            result = monitor_file(DATA_FILENAME, config, show_measurement);
            show_monitor_result(&result, DATA_FILENAME);
            if (result.status == MONITOR_OK)
                show_statistics(analyze_monitor(&result, config.q0), config.q0);
            break;
        case MENU_MANUAL:
            printf("\n--- ПРОВЕРКА ОДНОГО ЗНАЧЕНИЯ ---\n");
            status = run_manual(config, show_prompt, show_measurement);
            break;
        case MENU_CONFIG:
            printf("\n--- НАСТРОЙКА ПОРОГОВ ---\n");
            config_status = configure_system(&config, show_prompt);
            if (config_status == CONFIG_OK)
                fprintf(stderr, "Настройки обновлены!\n");
            else if (config_status == CONFIG_BAD_INPUT)
                fprintf(stderr, "Некорректное число. Настройки не изменены.\n");
            else if (config_status == CONFIG_INVALID)
                fprintf(stderr, "Требуется Q0 > 0 и 0 <= допуск < порог предупреждения.\nНастройки не изменены.\n");
            else if (config_status == CONFIG_EOF) status = READ_EOF;
            else if (config_status == CONFIG_IO_ERROR) status = READ_IO_ERROR;
            break;
        case MENU_STDIN:
            printf("\nВведите до %d чисел через пробел или перевод строки.\n", N_MEASUREMENTS);
            printf("Для окончания раньше лимита: Ctrl+Z и Enter (Windows).\n");
            printf("Ошибочное значение завершает текущий сеанс мониторинга.\n");
            fflush(stdout);
            result = monitor_source("-", config, show_measurement);
            show_monitor_result(&result, "-");
            if (result.status == MONITOR_OK)
                show_statistics(analyze_monitor(&result, config.q0), config.q0);
            if (!ferror(stdin) && !feof(stdin))
                (void)flush_stdin_line();
            if (ferror(stdin)) status = READ_IO_ERROR;
            else if (feof(stdin)) status = READ_EOF;
            else status = READ_OK;
            break;
        case MENU_STATISTICS:
            fprintf(stderr, "\n--- ЧТЕНИЕ ДАННЫХ ДЛЯ СТАТИСТИКИ ИЗ %s ---\n", DATA_FILENAME);
            result = monitor_file(DATA_FILENAME, config, show_measurement_error);
            show_monitor_result(&result, DATA_FILENAME);
            show_statistics(analyze_monitor(&result, config.q0), config.q0);
            break;
        default:
            break;
        }
        if (status == READ_IO_ERROR) {
            fprintf(stderr, "[СИСТЕМА] Ошибка стандартного потока ввода.\n");
            return EXIT_FAILURE;
        }
        if (status == READ_EOF) break;
    }
    fprintf(stderr, "Завершение работы пульта.\n");
    return EXIT_SUCCESS;
}
