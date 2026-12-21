#ifndef FLOORLOG_H
#define FLOORLOG_H

#include <stdio.h>
#include <time.h>

#define LOGS_DIR "logs"

// лог одного этажа: logs/ВремяСтарта_ИмяГероя_ЭтажN.txt
typedef struct FloorLog {
    FILE *file;      // NULL, если лог не удалось открыть (тогда запись пропускается)
    time_t start;    // время входа на этаж
} FloorLog;

int floorlog_open(FloorLog *log, const char *hero_name, int floor, int x, int y);
void floorlog_printf(FloorLog *log, const char *format, ...);
long floorlog_elapsed(const FloorLog *log);
void floorlog_close(FloorLog *log);

#endif
