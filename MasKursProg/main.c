#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <locale.h>
#include <stdlib.h>
#include "kp.h"

/**
 * Назначение: Управление программой: настройка локали, обработка аргументов запуска и выбор режима
 *   в главном меню.
 * Параметры:
 *   argc - количество аргументов командной строки.
 *   argv - массив строк аргументов командной строки.
 * Возвращает: EXIT_SUCCESS при штатном завершении, EXIT_FAILURE при ошибке запуска или стандартного
 *   потока; при запуске с аргументом — код успеха или ошибки мониторинга.
 */
int main(int argc, char** argv) {
    system_config_t config = { 45.0, 8.0, 20.0 };
    MenuChoice choice;
    ReadStatus status;

    setlocale(LC_ALL, "Russian");
    setlocale(LC_NUMERIC, "C");

    if (argc > 2) {
        fprintf(stderr, "Использование: %s [имя_файла | -]\n", argv[0]);
        return EXIT_FAILURE;
    }
    if (argc == 2) {
        return monitor_source(argv[1], config, 1, 0, 1) == MONITOR_OK
            ? EXIT_SUCCESS : EXIT_FAILURE;
    }

    printf("Добро пожаловать в систему мониторинга скорости перемешивания\n"
        "химического реактора. Программа считывает измерения X (об/мин),\n"
        "вычисляет показатель качества Q(X) и контролирует состояние процесса.\n");

    while (1) {
        printf("\n==========================================================\n");
        printf("             ПУЛЬТ УПРАВЛЕНИЯ МОНИТОРИНГОМ\n");
        printf("==========================================================\n");
        printf("Текущие настройки:\n");
        printf("  Q0 (базовое) = %.1f\n", config.q0);
        printf("  Допуск нормы = %.1f%%\n", config.tolerance_percent);
        printf("  Порог предупр = %.1f%%\n", config.warn_percent);
        printf("==========================================================\n");
        printf("1. Запустить мониторинг \n");
        printf("2. Ручной ввод (проверка одного значения)\n");
        printf("3. Настроить пороги\n");
        printf("4. Выход\n");
        printf("5. Мониторинг из стандартного потока (stdin)\n");
        printf("6. Рассчитать статистику\n");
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
            fprintf(stderr, "\n--- ЗАПУСК МОНИТОРИНГА---\n");
            monitor_source(DATA_FILENAME, config, 1, 0, 0);
            break;
        case MENU_MANUAL:
            printf("\n--- ПРОВЕРКА ОДНОГО ЗНАЧЕНИЯ ---\n");
            status = run_manual(config);
            break;
        case MENU_CONFIG:
            printf("\n--- НАСТРОЙКА ПОРОГОВ ---\n");
            status = configure_system(&config);
            break;
        case MENU_STDIN:
            printf("\nВведите до %d чисел через пробел или перевод строки.\n", N_MEASUREMENTS);
            printf("Для окончания раньше лимита: Ctrl+Z и Enter.\n");
            printf("Ошибочное значение завершает текущий сеанс мониторинга.\n");
            fflush(stdout);
            monitor_source("-", config, 1, 1, 1);
            if (ferror(stdin)) status = READ_IO_ERROR;
            else if (feof(stdin)) status = READ_EOF;
            else status = READ_OK;
            break;
        case MENU_STATISTICS:
            fprintf(stderr, "\n--- ЧТЕНИЕ ДАННЫХ ДЛЯ СТАТИСТИКИ ---\n");
            monitor_source(DATA_FILENAME, config, 0, 0, 1);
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
    fprintf(stderr, "Завершение работы.\n");
    return EXIT_SUCCESS;
}
