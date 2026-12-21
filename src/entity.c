#define _CRT_SECURE_NO_WARNINGS
#include "map.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// рост параметров по этажам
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

// делаем дерево или камень
static Entity make_resource(int floor) {
    Entity entity = { 0 };
    entity.type = (rand() % 2 == 0) ? ENT_TREE : ENT_ROCK;
    entity.max_hp = scaled_value(
        entity.type == ENT_TREE ? BASE_TREE_HP : BASE_ROCK_HP, floor);
    entity.hp = entity.max_hp;
    entity.drop_item_id = entity.type == ENT_TREE ? ITEM_TREE : ITEM_ROCK;
    return entity;
}

// делаем монстра
static Entity make_monster(int floor) {
    Entity entity = { 0 };
    entity.type = ENT_MONSTER;
    entity.max_hp = scaled_value(BASE_MONSTER_HP, floor);
    entity.hp = entity.max_hp;
    entity.attack = scaled_value(BASE_MONSTER_ATTACK, floor);
    entity.defense = scaled_value(BASE_MONSTER_DEFENSE, floor);
    entity.gold_reward = MONSTER_GOLD_PER_FLOOR * floor;
    entity.drop_item_id = ITEM_MEAT;
    return entity;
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
    heals = area / HEAL_AREA_DIV;
    monsters = area / MONSTER_AREA_DIV;

    if (heals < 1) heals = 1;
    if (monsters < 1) monsters = 1;

    for (int i = 0; i < resources; ++i) {
        entity_add_to_map(map, make_resource(floor));
    }

    for (int i = 0; i < heals; ++i) {
        Entity heal = { 0 };
        heal.type = ENT_HEAL;
        entity_add_to_map(map, heal);
    }

    for (int i = 0; i < monsters; ++i) {
        entity_add_to_map(map, make_monster(floor));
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

    map->cells[entity->y][entity->x] = '.';
    entity->alive = 0;
}

// дописываем текст в журнал событий (last_event)
void add_event(Trip *trip, const char *text) {
    size_t used = strlen(trip->last_event);

    // между сообщениями ставим пробел
    if (used > 0 && used < EVENT_LEN - 1) {
        trip->last_event[used] = ' ';
        ++used;
        trip->last_event[used] = '\0';
    }

    // дописываем в конец, но не больше, чем влезает
    strncat(trip->last_event, text, EVENT_LEN - used - 1);
}

// считаем урон с учетом защиты
static int calculate_damage(int attack, int defense) {
    int damage = attack - defense / 2;
    return damage < 1 ? 1 : damage;
}

// шанс на оглушение и кровотечение (is_player = 1, если цель - герой)
static void try_effects(int *stunned, int *bleed_turns, int *bleed_damage,
                        int base_attack, int is_player, Trip *trip) {
    char text[TEXT_LEN];

    if (rand() % 100 < STUN_CHANCE) {
        *stunned = 1;
        add_event(trip, is_player ? "Вы оглушены!" : "Монстр оглушен!");
    }
    if (rand() % 100 < BLEED_CHANCE) {
        *bleed_turns = BLEED_TURNS;
        *bleed_damage = base_attack * BLEED_PERCENT / 100;
        if (*bleed_damage < 1) *bleed_damage = 1;

        if (is_player) {
            snprintf(text, sizeof(text), "Кровотечение на %d хода!", BLEED_TURNS);
            add_event(trip, text);
        } else {
            add_event(trip, "Монстр истекает кровью!");
        }
    }
}

// добыча дерева и камня
static void gather_resource(Map *map, Player *player, Entity *entity, Trip *trip,
                            const char item_names[ITEMS_COUNT][ITEM_LEN]) {
    char text[TEXT_LEN];

    entity->hp -= player->attack;
    snprintf(text, sizeof(text), "Вы нанесли %d урона объекту. Прочность: %d/%d.",
             player->attack, entity->hp > 0 ? entity->hp : 0, entity->max_hp);
    add_event(trip, text);

    if (entity->hp > 0) return;

    entity_remove_from_map(map, entity);
    ++trip->resources;
    if (entity->type == ENT_TREE) ++player->stats.trees;
    else ++player->stats.rocks;
    floorlog_printf(&trip->floor_log, "Добыт ресурс: %s", item_names[entity->drop_item_id]);

    int slot = inventory_add_item(player, entity->drop_item_id);
    if (slot >= 0) {
        snprintf(text, sizeof(text), "Вы разрубили объект и получили: %s (слот %d)!",
                 item_names[entity->drop_item_id], slot);
        add_event(trip, text);
    } else {
        add_event(trip, "Рюкзак полон! Ресурс пропал.");
    }
}

// сбор ягод, герой встает на их клетку
static void pick_heal(Map *map, Player *player, Entity *entity, Trip *trip) {
    char text[TEXT_LEN];

    player->x = entity->x;
    player->y = entity->y;

    player->hp += HEAL_HP;
    player->stamina += HEAL_STAMINA;
    if (player->hp > player->max_hp) player->hp = player->max_hp;
    if (player->stamina > player->max_stamina) player->stamina = player->max_stamina;

    entity_remove_from_map(map, entity);
    ++player->stats.heals;
    floorlog_printf(&trip->floor_log, "Собраны целебные ягоды (+%d HP)", HEAL_HP);
    snprintf(text, sizeof(text), "Вы собрали целебные ягоды: +%d HP и +%d выносливости.",
             HEAL_HP, HEAL_STAMINA);
    add_event(trip, text);
}

// удар героя по монстру
static void player_hits(Player *player, Entity *monster, Trip *trip) {
    char text[TEXT_LEN];

    if (player->stunned) {
        player->stunned = 0;
        add_event(trip, "Вы оглушены и пропускаете удар.");
        return;
    }

    int damage = calculate_damage(player->attack, monster->defense);
    monster->hp -= damage;
    if (damage > player->stats.max_damage_dealt) player->stats.max_damage_dealt = damage;
    floorlog_printf(&trip->floor_log, "Удар по монстру: %d урона", damage);
    snprintf(text, sizeof(text), "Вы нанесли монстру %d урона.", damage);
    add_event(trip, text);

    if (monster->hp > 0) {
        try_effects(&monster->stunned, &monster->bleed_turns, &monster->bleed_damage,
                    player->attack, 0, trip);
    }
}

// ответный удар монстра
static void monster_hits(Player *player, Entity *monster, Trip *trip) {
    char text[TEXT_LEN];

    if (monster->stunned) {
        monster->stunned = 0;
        add_event(trip, "Монстр оглушен и пропускает ответный удар.");
        return;
    }

    int damage = calculate_damage(monster->attack, player->defense);
    player->hp -= damage;
    if (damage > player->stats.max_damage_taken) player->stats.max_damage_taken = damage;
    floorlog_printf(&trip->floor_log, "Монстр ударил героя: %d урона", damage);
    snprintf(text, sizeof(text), "Монстр нанес вам %d урона.", damage);
    add_event(trip, text);

    if (player->hp > 0) {
        try_effects(&player->stunned, &player->bleed_turns, &player->bleed_damage,
                    monster->attack, 1, trip);
    }
}

// награда за победу над монстром
static void monster_defeated(Map *map, Player *player, Entity *monster, Trip *trip,
                             const char item_names[ITEMS_COUNT][ITEM_LEN]) {
    char text[TEXT_LEN];

    player->gold += monster->gold_reward;
    ++trip->monsters;
    ++player->stats.monsters;
    floorlog_printf(&trip->floor_log, "Побеждён монстр, получено %d золота",
                    monster->gold_reward);
    entity_remove_from_map(map, monster);
    snprintf(text, sizeof(text), "Монстр побежден! Получено %d золота.", monster->gold_reward);
    add_event(trip, text);

    if (rand() % 100 < TROPHY_CHANCE) {
        int slot = inventory_add_item(player, monster->drop_item_id);
        if (slot >= 0) {
            snprintf(text, sizeof(text), "Трофей: %s (слот %d).",
                     item_names[monster->drop_item_id], slot);
            add_event(trip, text);
        } else {
            add_event(trip, "Рюкзак полон!");
        }
    }
}

// один обмен ударами
static void fight_monster(Map *map, Player *player, Entity *monster, Trip *trip,
                          const char item_names[ITEMS_COUNT][ITEM_LEN]) {
    player_hits(player, monster, trip);

    if (monster->hp <= 0) {
        monster_defeated(map, player, monster, trip, item_names);
        return;
    }
    monster_hits(player, monster, trip);
}

// что делаем с объектом, в который уперлись
void entity_interact(Map *map, Player *player, Entity *entity, Trip *trip,
                     const char item_names[ITEMS_COUNT][ITEM_LEN]) {
    switch (entity->type) {
    case ENT_TREE:
    case ENT_ROCK:
        gather_resource(map, player, entity, trip, item_names);
        break;
    case ENT_HEAL:
        pick_heal(map, player, entity, trip);
        break;
    case ENT_MONSTER:
        fight_monster(map, player, entity, trip, item_names);
        break;
    }
}

// кровотечение у героя и у монстров 
void entity_bleed_tick(Map *map, Player *player, Trip *trip) {
    char text[TEXT_LEN];

    if (player->bleed_turns > 0) {
        player->hp -= player->bleed_damage;
        --player->bleed_turns;
        snprintf(text, sizeof(text), "Кровотечение: вы потеряли %d HP.", player->bleed_damage);
        add_event(trip, text);
        if (player->hp <= 0) return;
    }

    for (int i = 0; i < map->entity_count; ++i) {
        Entity *entity = &map->entities[i];
        if (!entity->alive || entity->type != ENT_MONSTER || entity->bleed_turns <= 0)
            continue;

        entity->hp -= entity->bleed_damage;
        --entity->bleed_turns;
        if (entity->hp <= 0) {
            player->gold += entity->gold_reward;
            ++trip->monsters;
            ++player->stats.monsters;
            floorlog_printf(&trip->floor_log,
                            "Монстр погиб от кровотечения, получено %d золота",
                            entity->gold_reward);
            entity_remove_from_map(map, entity);
            snprintf(text, sizeof(text), "Монстр погиб от кровотечения. Получено %d золота.",
                     entity->gold_reward);
            add_event(trip, text);
        }
    }
}
