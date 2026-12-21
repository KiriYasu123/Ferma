#ifndef ENTITY_H
#define ENTITY_H

#include "Player.h"
#include "floorlog.h"

#define EVENT_LEN 256
#define TEXT_LEN 128

// рост параметров с каждым этажом
#define LEVEL_MULTIPLIER 1.20

// базовые параметры объектов (на первом этаже)
#define BASE_TREE_HP 10
#define BASE_ROCK_HP 15
#define BASE_MONSTER_HP 25
#define BASE_MONSTER_ATTACK 5
#define BASE_MONSTER_DEFENSE 2
#define MONSTER_GOLD_PER_FLOOR 5

// коды предметов из items.txt
#define ITEM_TREE 1
#define ITEM_ROCK 2
#define ITEM_MEAT 8

// сколько объектов ставим на карту
#define HEAL_AREA_DIV 100
#define MONSTER_AREA_DIV 130

// ягоды
#define HEAL_HP 20
#define HEAL_STAMINA 10

// бой и эффекты (шансы в процентах)
#define STUN_CHANCE 15
#define BLEED_CHANCE 25
#define BLEED_TURNS 3
#define BLEED_PERCENT 20
#define TROPHY_CHANCE 30

typedef enum EntityType {
    ENT_TREE,
    ENT_ROCK,
    ENT_HEAL,
    ENT_MONSTER
} EntityType;

typedef struct Entity {
    EntityType type;
    int x;
    int y;
    int hp;
    int max_hp;
    int attack;
    int defense;
    int drop_item_id;
    int gold_reward;
    int alive;
    int stunned;
    int bleed_turns;
    int bleed_damage;
} Entity;

// данные текущего похода (чтобы не плодить кучу переменных)
typedef struct Trip {
    int floor;
    int day;
    int resources;
    int monsters;
    char last_event[EVENT_LEN];
    FloorLog floor_log;
} Trip;

struct Map;

char entity_symbol(EntityType type);
int entity_add_to_map(struct Map *map, Entity entity);
void entity_generate_for_map(struct Map *map, int floor, int obstacle_percent);
Entity *entity_find(struct Map *map, int x, int y);
void entity_remove_from_map(struct Map *map, Entity *entity);

void add_event(Trip *trip, const char *text);
void entity_interact(struct Map *map, Player *player, Entity *entity, Trip *trip,
                     const char item_names[ITEMS_COUNT][ITEM_LEN]);
void entity_bleed_tick(struct Map *map, Player *player, Trip *trip);

#endif
