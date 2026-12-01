#include "map.h"

#include <stdlib.h>

// на будущее для роста параметров по этажам
static int scaled_value(int base, int floor) {
    double value = (double)base;
    for (int i = 1; i < floor; ++i) {
        value *= LEVEL_MULTIPLIER;
    }
    return (int)(value + 0.5);
}

// выбираем символ для карты
char entity_symbol(EntityType type) {
    switch (type) {
    case ENT_TREE: return 'T';
    case ENT_ROCK: return 'R';
    case ENT_HEAL: return '+';
    case ENT_MONSTER: return 'M';
    default: return '.';
    }
}

// добавляем объект на карту
int entity_add_to_map(Map *map, Entity entity) {
    if (map == NULL || map->cells == NULL || map->entities == NULL) return 0;
    if (map->entity_count >= map->entity_capacity) return 0;

    for (int attempt = 0; attempt < map->width * map->height * 3; ++attempt) {
        int x = random_num(1, map->width - 2);
        int y = random_num(1, map->height - 2);

        if (map->cells[y][x] == '.') {
            entity.x = x;
            entity.y = y;
            entity.alive = 1;
            map->entities[map->entity_count++] = entity;
            map->cells[y][x] = entity_symbol(entity.type);
            return 1;
        }
    }
    return 0;
}

// создаем объекты для этажа
void entity_generate_for_map(Map *map, int floor, int obstacle_percent) {
    int area;
    int resources;
    int heals;
    int monsters;

    if (map == NULL) return;

    area = (map->width - 2) * (map->height - 2);
    resources = area * obstacle_percent / 100;
    heals = area / 100;
    monsters = area / 130;

    if (heals < 1) heals = 1;
    if (monsters < 1) monsters = 1;

    for (int i = 0; i < resources; ++i) {
        Entity entity = { 0 };
        entity.type = (rand() % 2 == 0) ? ENT_TREE : ENT_ROCK;
        entity.max_hp = scaled_value(
            entity.type == ENT_TREE ? BASE_TREE_HP : BASE_ROCK_HP, floor);
        entity.hp = entity.max_hp;
        entity.drop_item_id = entity.type == ENT_TREE ? 1 : 2;
        entity_add_to_map(map, entity);
    }

    for (int i = 0; i < heals; ++i) {
        Entity entity = { 0 };
        entity.type = ENT_HEAL;
        entity_add_to_map(map, entity);
    }

    for (int i = 0; i < monsters; ++i) {
        Entity entity = { 0 };
        entity.type = ENT_MONSTER;
        entity.max_hp = scaled_value(BASE_MONSTER_HP, floor);
        entity.hp = entity.max_hp;
        entity.attack = scaled_value(BASE_MONSTER_ATTACK, floor);
        entity.defense = scaled_value(BASE_MONSTER_DEFENSE, floor);
        entity.gold_reward = 5 * floor;
        entity.drop_item_id = 8;
        entity_add_to_map(map, entity);
    }
}

// ищем объект по координатам
Entity *entity_find(Map *map, int x, int y) {
    if (map == NULL || map->entities == NULL) return NULL;

    for (int i = 0; i < map->entity_count; ++i) {
        Entity *entity = &map->entities[i];
        if (entity->alive && entity->x == x && entity->y == y) {
            return entity;
        }
    }
    return NULL;
}

// убираем объект с карты
void entity_remove_from_map(Map *map, Entity *entity) {
    if (map == NULL || entity == NULL || map->cells == NULL) return;
    if (entity->x < 0 || entity->x >= map->width ||
        entity->y < 0 || entity->y >= map->height) return;
// считаем урон с учетом защиты
int entity_calculate_damage(int attack, int defense) {
    int damage = attack - defense / 2;
    return damage < 1 ? 1 : damage;
}

// шанс на оглушение и кровотечение
AttackEffects entity_roll_effects(int base_attack) {
    AttackEffects effects = { 0, 0, 0 };

    if (rand() % 100 < STUN_CHANCE) {
        effects.stunned = 1;
    }
    if (rand() % 100 < BLEED_CHANCE) {
        effects.bleed_turns = 3;
        effects.bleed_damage = base_attack * 20 / 100;
        if (effects.bleed_damage < 1) effects.bleed_damage = 1;
    }
    return effects;
}

// уменьшаем хп от кровотечения
BleedTickResult entity_apply_bleeding(Map *map, Player *player,
                                      int *monsters_defeated) {
    BleedTickResult result = { 0, 0, 0, 0 };

    if (map == NULL || player == NULL) return result;

    if (player->bleed_turns > 0) {
        result.player_damage = player->bleed_damage;
        player->hp -= result.player_damage;
        --player->bleed_turns;
        if (player->hp <= 0) {
            result.player_died = 1;
            return result;
        }
    }

    for (int i = 0; i < map->entity_count; ++i) {
        Entity *entity = &map->entities[i];
        if (!entity->alive || entity->type != ENT_MONSTER ||
            entity->bleed_turns <= 0)
            continue;

        entity->hp -= entity->bleed_damage;
        --entity->bleed_turns;
        if (entity->hp <= 0) {
            result.gold_gained += entity->gold_reward;
            ++result.monsters_killed;
            ++(*monsters_defeated);
            entity_remove_from_map(map, entity);
        }
    }
    return result;
}
    map->cells[entity->y][entity->x] = '.';
    entity->alive = 0;
}
