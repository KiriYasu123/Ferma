#ifndef ENTITY_H
#define ENTITY_H

#include "player.h"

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

typedef struct AttackEffects {
    int stunned;
    int bleed_turns;
    int bleed_damage;
} AttackEffects;

typedef struct BleedTickResult {
    int player_damage;
    int player_died;
    int monsters_killed;
    int gold_gained;
} BleedTickResult;

struct Map;

char entity_symbol(EntityType type);
int entity_add_to_map(struct Map *map, Entity entity);
void entity_generate_for_map(struct Map *map, int floor, int obstacle_percent);
Entity *entity_find(struct Map *map, int x, int y);
void entity_remove_from_map(struct Map *map, Entity *entity);

int entity_calculate_damage(int attack, int defense);
AttackEffects entity_roll_effects(int base_attack);
BleedTickResult entity_apply_bleeding(struct Map *map, Player *player, int *monsters_defeated);

#endif
