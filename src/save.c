#define _CRT_SECURE_NO_WARNINGS
#include "save.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* Проверяем, есть ли файл сохранения. */
int save_exists(const char *path) {
    FILE *file = fopen(path, "r");
    if (file == NULL) return 0;
    fclose(file);
    return 1;
}

/* Записываем персонажа в обычный текстовый файл. */
int save_game(const Player *p, const GameTime *game_time, const char *path) {
    FILE *file;
    int i;

    if (p == NULL || game_time == NULL) return 0;

    file = fopen(path, "w");
    if (file == NULL) {
        printf("Не удалось открыть файл для сохранения.\n");
        return 0;
    }

    fprintf(file, "FERMA_SAVE\n");
    fprintf(file, "%s\n", p->name);
    fprintf(file, "%d %d\n", game_time->day, game_time->hour);
    fprintf(file, "%d %d %d %d\n", p->hp, p->max_hp, p->stamina, p->max_stamina);
    fprintf(file, "%d %d %d\n", p->attack, p->defense, p->gold);
    fprintf(file, "%d %d %d\n", p->x, p->y, (int)p->farmhouse.level);

    for (i = 0; i < INV_SIZE; i++)
        fprintf(file, "%d %d\n", p->inventory[i], p->inventory_count[i]);

    fprintf(file, "%ld %ld %ld %ld %ld\n", p->stats.steps, p->stats.trees,
            p->stats.rocks, p->stats.heals, p->stats.monsters);
    fprintf(file, "%ld %ld %ld\n", p->stats.max_floor,
            p->stats.max_damage_dealt, p->stats.max_damage_taken);
    fprintf(file, "%ld %ld\n", p->stats.min_floor_seconds,
            stats_total_seconds(&p->stats));

    fclose(file);
    printf("Персонаж сохранён.\n");
    return 1;
}

/* Читаем данные из файла и создаём нового персонажа. */
int load_game(const char *path, Player **player, GameTime *game_time) {
    FILE *file;
    Player loaded = { 0 };
    GameTime loaded_time;
    int house;
    int i;
    char header[32];
    Player *new_player_memory;

    if (player == NULL || game_time == NULL) return 0;

    file = fopen(path, "r");
    if (file == NULL) {
        printf("Файл сохранения не найден.\n");
        return 0;
    }

    /* Каждая строка читается в том же порядке, в котором записывалась. */
    if (fscanf(file, "%31s\n", header) != 1 || strcmp(header, "FERMA_SAVE") != 0 ||
        fscanf(file, "%63[^\n]\n", loaded.name) != 1 ||
        fscanf(file, "%d %d", &loaded_time.day, &loaded_time.hour) != 2 ||
        fscanf(file, "%d %d %d %d", &loaded.hp, &loaded.max_hp,
               &loaded.stamina, &loaded.max_stamina) != 4 ||
        fscanf(file, "%d %d %d", &loaded.attack, &loaded.defense, &loaded.gold) != 3 ||
        fscanf(file, "%d %d %d", &loaded.x, &loaded.y, &house) != 3) {
        fclose(file);
        printf("Файл сохранения повреждён.\n");
        return 0;
    }

    for (i = 0; i < INV_SIZE; i++) {
        if (fscanf(file, "%d %d", &loaded.inventory[i],
                   &loaded.inventory_count[i]) != 2) {
            fclose(file);
            printf("Файл сохранения повреждён.\n");
            return 0;
        }
    }

    if (fscanf(file, "%ld %ld %ld %ld %ld", &loaded.stats.steps,
               &loaded.stats.trees, &loaded.stats.rocks, &loaded.stats.heals,
               &loaded.stats.monsters) != 5 ||
        fscanf(file, "%ld %ld %ld", &loaded.stats.max_floor,
               &loaded.stats.max_damage_dealt, &loaded.stats.max_damage_taken) != 3 ||
        fscanf(file, "%ld %ld", &loaded.stats.min_floor_seconds,
               &loaded.stats.play_seconds) != 2) {
        fclose(file);
        printf("Файл сохранения повреждён.\n");
        return 0;
    }

    fclose(file);

    if (loaded_time.day < 1 || loaded_time.hour < 0 || loaded_time.hour >= HOURS_IN_DAY ||
        house < TENT || house > MANSION) {
        printf("В файле сохранения неправильные значения.\n");
        return 0;
    }

    new_player_memory = malloc(sizeof(Player));
    if (new_player_memory == NULL) {
        printf("Не удалось выделить память.\n");
        return 0;
    }

    farmhouse_set_level(&loaded.farmhouse, (HouseLevel)house);
    loaded.stunned = 0;
    loaded.bleed_turns = 0;
    loaded.bleed_damage = 0;
    loaded.stats.session_start = time(NULL);
    *new_player_memory = loaded;

    free_player(player);
    *player = new_player_memory;
    *game_time = loaded_time;

    printf("Персонаж загружен.\n");
    return 1;
}
