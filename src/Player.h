#ifndef PLAYER_H
#define PLAYER_H

#include "utils.h"
#include <time.h>

#define NAME_SIZE 64
#define START_HP 100
#define START_STAMINA 50
#define HOUSE_PRICE 50

// ---------- статистика героя ----------
// значение рекорда скорости, пока ни один этаж не пройден
#define STATS_NO_RECORD (-1L)
#define SECONDS_IN_MINUTE 60

// личное дело героя
typedef struct Stats {
    long steps;               // шагов в походах
    long trees;               // добыто деревьев
    long rocks;               // добыто камней
    long heals;               // собрано аптечек (+)
    long monsters;            // побеждено монстров (M)
    long max_floor;           // рекорд глубины
    long max_damage_dealt;    // максимальный нанесённый урон за удар
    long max_damage_taken;    // максимальный полученный урон за удар
    long min_floor_seconds;   // рекорд скорости этажа (STATS_NO_RECORD, если нет)
    long play_seconds;        // время в игре за прошлые сессии
    time_t session_start;     // начало текущей сессии (в файл не пишется)
} Stats;

void stats_init(Stats *stats);
long stats_total_seconds(const Stats *stats);
void stats_register_floor_time(Stats *stats, long seconds);
void stats_print(const Stats *stats, const char *name);

typedef enum HouseLevel {
    TENT = 0,
    CABIN,
    HOUSE,
    MANSION
} HouseLevel;

typedef struct Farmhouse {
    HouseLevel level;
    int upgrade_cost;
    int comfort;
} Farmhouse;

typedef struct Player {
    char name[NAME_SIZE];
    int hp;
    int max_hp;
    int stamina;
    int max_stamina;
    int attack;
    int defense;
    int stunned;
    int bleed_turns;
    int bleed_damage;
    int gold;
    int x;
    int y;
    int inventory[INV_SIZE];
    int inventory_count[INV_SIZE];
    Farmhouse farmhouse;
    Stats stats;
} Player;

void farmhouse_set_level(Farmhouse *house, HouseLevel level);
Player *new_player(void);
void free_player(Player **player);
void show_card(const Player *player,
                       const char item_names[ITEMS_COUNT][ITEM_LEN],
                       const GameTime *time);
void rest(Player *player);
int upgrade_house(Player *player);
int inventory_add_item(Player* player, int item_id);
void show_inventory(const Player *player,
                            const char item_names[ITEMS_COUNT][ITEM_LEN]);
void put_item(Player *player,
                     const char item_names[ITEMS_COUNT][ITEM_LEN]);
void drop_item(Player *player,
                      const char item_names[ITEMS_COUNT][ITEM_LEN]);
void pack_inventory(Player *player,
                               const char item_names[ITEMS_COUNT][ITEM_LEN]);
void search_item(const Player *player,
                        char item_names[ITEMS_COUNT][ITEM_LEN]);

#endif
