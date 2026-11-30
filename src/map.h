#ifndef MAP_H
#define MAP_H

#include "player.h"
#include "entity.h"

#define BASE_MAP_REWARD 10
#define RESCUE_GOLD_PERCENT 50
#define STAIR_STEP_STAMINA_COST 5
#define NORMAL_STEP_STAMINA_COST 1
#define ACTION_STAMINA_COST 2
#define LEVEL_MULTIPLIER 1.20
#define BASE_TREE_HP 10
#define BASE_ROCK_HP 15
#define BASE_MONSTER_HP 25
#define BASE_MONSTER_ATTACK 5
#define BASE_MONSTER_DEFENSE 2
#define HEAL_HP 20
#define HEAL_STAMINA 10
#define STUN_CHANCE 15
#define BLEED_CHANCE 25
#define TROPHY_CHANCE 30

#define MAP_MIN_SIZE MAP_MIN
#define MAP_MAX_SIZE MAP_MAX
#define MIN_OBSTACLE_PERCENT OBST_MIN
#define MAX_OBSTACLE_PERCENT OBST_MAX
#define VIEW_RADIUS VIEW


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
