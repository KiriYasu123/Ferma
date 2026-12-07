#ifndef MAP_H
#define MAP_H

#include "Player.h"
#include "entity.h"

#define BASE_MAP_REWARD 10
#define RESCUE_GOLD_PERCENT 50
#define STAIR_STEP_STAMINA_COST 5
#define NORMAL_STEP_STAMINA_COST 1
#define ACTION_STAMINA_COST 2

typedef struct Map {
    char **cells;
    int width;
    int height;
    int floor;
    Entity *entities;
    int entity_count;
    int entity_capacity;
} Map;

Map *map_create(int width, int height, int floor);
void map_destroy(Map **map);
void map_print(const Map *map, int hero_x, int hero_y);
void play_adventure(Player *player, GameTime *time);

#endif
