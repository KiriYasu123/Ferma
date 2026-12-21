#include "floorlog.h"
#include <stdio.h>
#include <stdarg.h>

#ifdef _WIN32
#include <direct.h>
#else
#include <sys/stat.h>
#endif

// Открываем файл лога этажа. Папка logs должна уже существовать.
int floorlog_open(FloorLog *log, const char *hero_name, int floor, int x, int y) {
    char filename[200];
    time_t now;
    struct tm *date;

    if (log == NULL) return 0;

    log->file = NULL;
    log->start = time(NULL);

    // создаём папку logs (если она уже есть — ничего страшного)
#ifdef _WIN32
    _mkdir(LOGS_DIR);
#else
    mkdir(LOGS_DIR, 0755);
#endif

    now = log->start;
    date = localtime(&now);
    if (date == NULL) return 0;

    sprintf(filename, "%s/%04d-%02d-%02d_%02d-%02d-%02d_%s_Этаж%d.txt",
            LOGS_DIR,
            date->tm_year + 1900, date->tm_mon + 1, date->tm_mday,
            date->tm_hour, date->tm_min, date->tm_sec,
            hero_name, floor);

    log->file = fopen(filename, "w");
    if (log->file == NULL) {
        printf("Не удалось создать файл лога.\n");
        return 0;
    }

    floorlog_printf(log, "Появились на клетке (%d, %d)", x, y);
    return 1;
}

/* Сколько секунд прошло с начала этажа. */
long floorlog_elapsed(const FloorLog *log) {
    if (log == NULL) return 0;
    return (long)difftime(time(NULL), log->start);
}

/* Записываем время и событие в файл. */
void floorlog_printf(FloorLog *log, const char *format, ...) {
    va_list args;
    long seconds;

    if (log == NULL || log->file == NULL) return;

    seconds = floorlog_elapsed(log);
    fprintf(log->file, "%02ld:%02ld ", seconds / 60, seconds % 60);

    va_start(args, format);
    vfprintf(log->file, format, args);
    va_end(args);

    fprintf(log->file, "\n");
}

/* Закрываем файл лога. */
void floorlog_close(FloorLog *log) {
    if (log == NULL || log->file == NULL) return;

    fclose(log->file);
    log->file = NULL;
}
