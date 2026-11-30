#define _CRT_SECURE_NO_WARNINGS
#include "map.h"

#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>

// очищаем и заполняем клетки карты
static void fill_map(Map *map) {
    for (int y = 0; y < map->height; ++y) {
        for (int x = 0; x < map->width; ++x) {
            if (x == 0 || y == 0 || x == map->width - 1 || y == map->height - 1)
                map->cells[y][x] = '#';
            else
                map->cells[y][x] = '.';
        }
    }
}

// ставим героя на свободную клетку
static void place_hero(Map *map, Player *player) {
    do {
        player->x = random_num(1, map->width - 2);
        player->y = random_num(1, map->height - 2);
    } while (map->cells[player->y][player->x] != '.');
}

// ставим верхнюю лестницу
static void place_stairs_up(Map *map, int x, int y, int *ux, int *uy) {
    *ux = x;
    *uy = y;

    if (map->cells[y - 1][x] == '.') --(*uy);
    else if (map->cells[y + 1][x] == '.') ++(*uy);
    else if (map->cells[y][x - 1] == '.') --(*ux);
    else if (map->cells[y][x + 1] == '.') ++(*ux);

    map->cells[*uy][*ux] = 'U';
}

// ставим лестницу на следующий этаж
static void place_stairs_down(Map *map, int x, int y, int ux, int uy) {
    int dx, dy;
    do {
        dx = random_num(1, map->width - 2);
        dy = random_num(1, map->height - 2);
    } while ((dx == x && dy == y) || (dx == ux && dy == uy) ||
             map->cells[dy][dx] != '.');

    map->cells[dy][dx] = 'D';
}

// выделяем место под карту и сущности
Map *map_create(int width, int height, int floor) {
    Map *map = (Map *)calloc(1, sizeof(Map));
    if (map == NULL) return NULL;

    map->width = width;
    map->height = height;
    map->floor = floor;
    map->entity_capacity = (width - 2) * (height - 2);

    map->cells = (char **)malloc((size_t)height * sizeof(char *));
    if (map->cells == NULL) {
        free(map);
        return NULL;
    }

    for (int y = 0; y < height; ++y) {
        map->cells[y] = (char *)malloc((size_t)width * sizeof(char));
        if (map->cells[y] == NULL) {
            for (int i = 0; i < y; ++i) free(map->cells[i]);
            free(map->cells);
            free(map);
            return NULL;
        }
    }

    map->entities = (Entity *)calloc((size_t)map->entity_capacity, sizeof(Entity));
    if (map->entities == NULL) {
        for (int y = 0; y < height; ++y) free(map->cells[y]);
        free(map->cells);
        free(map);
        return NULL;
    }

    return map;
}

// очищаем память карты и сущностей
void map_destroy(Map **map) {
    if (map == NULL || *map == NULL) return;

    for (int y = 0; y < (*map)->height; ++y) free((*map)->cells[y]);
    free((*map)->cells);
    free((*map)->entities);

    printf("Память карты и сущностей освобождена.\n");
    free(*map);
    *map = NULL;
}

// выводим карту и радиус обзора
void map_print(const Map *map, int hero_x, int hero_y) {
    if (map == NULL) return;

    putchar('\n');
    for (int y = 0; y < map->height; ++y) {
        for (int x = 0; x < map->width; ++x) {
            if (x == hero_x && y == hero_y) {
                putchar('@');
            } else {
                int dx = x - hero_x;
                int dy = y - hero_y;
                if (dx * dx + dy * dy <= VIEW_RADIUS * VIEW_RADIUS)
                    putchar(map->cells[y][x]);
                else
                    putchar('?');
            }
        }
        putchar('\n');
    }
}

// ищем свободный слот для предмета
static int add_inventory_item(Player *player, int item_id) {
    if (item_id <= 0 || item_id >= ITEMS_COUNT) return -1;
    for (int i = 0; i < INV_SIZE; ++i) {
        if (player->inventory[i] == 0) {
            player->inventory[i] = item_id;
            return i;
        }
    }
    return -1;
}

// считаем урон с учетом защиты
static int calculate_damage(int attack, int defense) {
    int damage = attack - defense / 2;
    return damage < 1 ? 1 : damage;
}

// шанс на оглушение и кровотечение
static void apply_random_effects(int *stunned, int *bleed_turns, int *bleed_damage,
                                 int base_attack, char *message, size_t message_size) {
    if (rand() % 100 < STUN_CHANCE) {
        size_t used = strlen(message);
        *stunned = 1;
        if (used < message_size)
            snprintf(message + used, message_size - used, "Оглушение!");
    }
    if (rand() % 100 < BLEED_CHANCE) {
        size_t used;
        *bleed_turns = 3;
        *bleed_damage = base_attack * 20 / 100;
        if (*bleed_damage < 1) *bleed_damage = 1;
        used = strlen(message);
        if (used < message_size)
            snprintf(message + used, message_size - used,
                     "%sКровотечение на 3 хода!", used > 0 ? " " : "");
    }
}

// экстренная эвакуация и потеря золота
static void rescue_player(Player *player, GameTime *time) {
    int lost = player->gold * RESCUE_GOLD_PERCENT / 100;
    player->gold -= lost;
    if (player->hp < 1) player->hp = 1;
    if (time != NULL) {
        if (time->hour >= 8) ++time->day;
        time->hour = 8;
    }
    player->stunned = 0;
    player->bleed_turns = 0;
    player->bleed_damage = 0;

    printf("\nГерой выбился из сил! Спасательная служба доставила его домой.\n");
    printf("За услуги удержано %d золота. Герой проснулся на следующее утро.\n", lost);
}

// записываем итог похода
static void write_diary(int day, int floor, int resources,
                        int monsters, int rescued) {
    FILE *file = fopen(DIARY_FILE, "a");
    if (file == NULL) {
        printf("Не удалось открыть %s для записи.\n", DIARY_FILE);
        return;
    }

    fprintf(file,
            "День %d | Этаж %d | Ресурсов добыто: %d | Монстров побеждено: %d | Итог: %s\n",
            day, floor, resources, monsters,
            rescued ? "экстренная эвакуация" : "возвращение домой");
    fclose(file);
}

// уменьшаем хп от кровотечения
static int apply_bleeding(Map *map, Player *player, int floor,
                          int *monsters_defeated, char *last_event, size_t event_size) {
    if (player->bleed_turns > 0) {
        int damage = player->bleed_damage;
        player->hp -= damage;
        --player->bleed_turns;
        snprintf(last_event, event_size, "Кровотечение: вы потеряли %d HP.", damage);
        if (player->hp <= 0) return 0;
    }

    for (int i = 0; i < map->entity_count; ++i) {
        Entity *entity = &map->entities[i];
        if (!entity->alive || entity->type != ENT_MONSTER || entity->bleed_turns <= 0)
            continue;

        entity->hp -= entity->bleed_damage;
        --entity->bleed_turns;
        if (entity->hp <= 0) {
            player->gold += entity->gold_reward;
            ++(*monsters_defeated);
            entity_remove_from_map(map, entity);
            snprintf(last_event, event_size,
                     "Монстр погиб от кровотечения. Получено %d золота.", entity->gold_reward);
        }
    }
    (void)floor;
    return 1;
}

// показываем хп и эффекты
static void show_hud(const Player *player, const GameTime *time, int floor) {
    printf("\nHP: %d/%d | Выносливость: %d/%d | Атака: %d | Защита: %d | Золото: %d | Этаж: %d | Время: %02d:00\n",
           player->hp, player->max_hp, player->stamina, player->max_stamina,
           player->attack, player->defense, player->gold, floor,
           time != NULL ? time->hour : 0);
    if (player->stunned) printf("Статус: Оглушение\n");
    if (player->bleed_turns > 0)
        printf("Статус: Кровотечение (%d ходов, -%d HP за ход)\n",
               player->bleed_turns, player->bleed_damage);
}

// запускаем приключение и бой
void play_adventure(Player *player, GameTime *time) {
    int adventure_active = 1;
    int rescued = 0;
    int resources_gathered = 0;
    int monsters_defeated = 0;
    int floor = 1;
    int trip_day;
    int diary_written = 0;
    char item_names[ITEMS_COUNT][ITEM_LEN];
    char last_event[256] = "Вы отправились в приключение.";

    if (player == NULL || time == NULL) {
        printf("Сначала создайте персонажа.\n");
        return;
    }
    trip_day = time->day;
    if (player->stamina <= 0) {
        printf("Недостаточно выносливости для похода.\n");
        return;
    }
    if (time->hour >= 2 && time->hour < 8) {
        printf("Ночью отправляться в приключение нельзя. Сначала отдохните.\n");
        return;
    }

    load_items(item_names);

    while (adventure_active) {
        int size = random_num(MAP_MIN_SIZE, MAP_MAX_SIZE);
        int obstacle_percent = random_num(MIN_OBSTACLE_PERCENT, MAX_OBSTACLE_PERCENT);
        int ux, uy;
        Map *map = map_create(size, size, floor);

        if (map == NULL) {
            printf("Не удалось создать карту.\n");
            break;
        }

        fill_map(map);
        place_hero(map, player);
        place_stairs_up(map, player->x, player->y, &ux, &uy);
        place_stairs_down(map, player->x, player->y, ux, uy);
        entity_generate_for_map(map, floor, obstacle_percent);

        int on_floor = 1;
        while (on_floor && adventure_active) {
            char command_line[16];
            char command;
            int new_x = player->x;
            int new_y = player->y;

            show_hud(player, time, floor);
            map_print(map, player->x, player->y);
            printf("Последнее событие: %s\n", last_event);
            printf("W — вверх, A — влево, S — вниз, D — вправо, Q — домой с U\n");

            if (!read_line("Введите команду -> ", command_line, sizeof(command_line))) {
                adventure_active = 0;
                break;
            }
            command = (char)toupper((unsigned char)command_line[0]);

            if (command == 'Q') {
                if (map->cells[player->y][player->x] == 'U') {
                    printf("Вы вернулись домой. Золото сохранено.\n");
                    adventure_active = 0;
                    on_floor = 0;
                    trip_day = time->day;
                    write_diary(trip_day, floor, resources_gathered, monsters_defeated, 0);
                    diary_written = 1;
                } else {
                    printf("Домой можно уйти только с лестницы U!\n");
                }
                continue;
            }

            switch (command) {
            case 'W': --new_y; break;
            case 'S': ++new_y; break;
            case 'A': --new_x; break;
            case 'D': ++new_x; break;
            default:
                printf("Неизвестная команда.\n");
                continue;
            }

            if (new_x < 0 || new_x >= map->width || new_y < 0 || new_y >= map->height ||
                map->cells[new_y][new_x] == '#' || map->cells[new_y][new_x] == '?') {
                snprintf(last_event, sizeof(last_event), "Туда не пройти!");
                continue;
            }

            player->stamina -= (map->cells[new_y][new_x] == '.' ||
                                map->cells[new_y][new_x] == 'U' ||
                                map->cells[new_y][new_x] == 'D')
                                   ? NORMAL_STEP_STAMINA_COST : ACTION_STAMINA_COST;
            if (player->stamina <= 0) {
                player->stamina = 0;
                rescue_player(player, time);
                rescued = 1;
                adventure_active = 0;
                on_floor = 0;
                snprintf(last_event, sizeof(last_event), "Выносливость закончилась. Экстренная эвакуация.");
                break;
            }

            if (!apply_bleeding(map, player, floor, &monsters_defeated,
                                last_event, sizeof(last_event))) {
                rescue_player(player, time);
                rescued = 1;
                adventure_active = 0;
                on_floor = 0;
                break;
            }

            Entity *entity = entity_find(map, new_x, new_y);
            if (player->stunned && (entity == NULL || entity->type != ENT_MONSTER))
                player->stunned = 0;
            if (entity != NULL) {
                if (entity->type == ENT_TREE || entity->type == ENT_ROCK) {
                    int damage = player->attack;
                    entity->hp -= damage;
                    snprintf(last_event, sizeof(last_event),
                             "Вы нанесли %d урона объекту. Прочность: %d/%d.",
                             damage, entity->hp > 0 ? entity->hp : 0, entity->max_hp);

                    if (entity->hp <= 0) {
                        int item_id = entity->drop_item_id;
                        int slot;
                        entity_remove_from_map(map, entity);
                        ++resources_gathered;
                        slot = add_inventory_item(player, item_id);
                        if (slot >= 0) {
                            snprintf(last_event, sizeof(last_event),
                                     "Вы добыли ресурс и получили: %s (слот %d)!",
                                     item_names[item_id], slot);
                        } else {
                            snprintf(last_event, sizeof(last_event),
                                     "Ресурс уничтожен, но рюкзак полон!");
                        }
                    }
                } else if (entity->type == ENT_HEAL) {
                    player->x = new_x;
                    player->y = new_y;
                    player->hp += HEAL_HP;
                    player->stamina += HEAL_STAMINA;
                    if (player->hp > player->max_hp) player->hp = player->max_hp;
                    if (player->stamina > player->max_stamina) player->stamina = player->max_stamina;
                    entity_remove_from_map(map, entity);
                    snprintf(last_event, sizeof(last_event),
                             "Вы собрали целебные ягоды: +%d HP и +%d выносливости.",
                             HEAL_HP, HEAL_STAMINA);
                } else if (entity->type == ENT_MONSTER) {
                    int player_damage;
                    int monster_damage;
                    char effect_message[128] = "";

                    if (player->stunned) {
                        player->stunned = 0;
                        snprintf(last_event, sizeof(last_event), "Вы оглушены и пропускаете удар.");
                    } else {
                        player_damage = calculate_damage(player->attack, entity->defense);
                        entity->hp -= player_damage;
                        snprintf(last_event, sizeof(last_event), "Вы нанесли монстру %d урона.", player_damage);
                        if (entity->hp > 0) {
                            apply_random_effects(&entity->stunned, &entity->bleed_turns,
                                                 &entity->bleed_damage, player->attack,
                                                 effect_message, sizeof(effect_message));
                            if (effect_message[0] != '\0') {
                                size_t used = strlen(last_event);
                                snprintf(last_event + used, sizeof(last_event) - used,
                                         " %s", effect_message);
                            }
                        }
                    }

                    if (entity->hp <= 0) {
                        int reward = entity->gold_reward;
                        int trophy_id = entity->drop_item_id;
                        int slot = -1;
                        player->gold += reward;
                        ++monsters_defeated;
                        entity_remove_from_map(map, entity);
                        snprintf(last_event, sizeof(last_event),
                                 "Монстр побежден! Получено %d золота.", reward);
                        if (rand() % 100 < TROPHY_CHANCE) {
                            slot = add_inventory_item(player, trophy_id);
                            if (slot >= 0) {
                                size_t used = strlen(last_event);
                                snprintf(last_event + used, sizeof(last_event) - used,
                                         " Трофей: %s (слот %d).", item_names[trophy_id], slot);
                            } else {
                                size_t used = strlen(last_event);
                                snprintf(last_event + used, sizeof(last_event) - used,
                                         " Рюкзак полон!");
                            }
                        }
                    } else if (entity->stunned) {
                        entity->stunned = 0;
                        snprintf(last_event + strlen(last_event),
                                 sizeof(last_event) - strlen(last_event),
                                 " Монстр оглушен и пропускает ответный удар.");
                    } else {
                        monster_damage = calculate_damage(entity->attack, player->defense);
                        player->hp -= monster_damage;
                        {
                            size_t used = strlen(last_event);
                            snprintf(last_event + used, sizeof(last_event) - used,
                                     " Монстр нанес вам %d урона.", monster_damage);
                        }
                        effect_message[0] = '\0';
                        apply_random_effects(&player->stunned, &player->bleed_turns,
                                             &player->bleed_damage, entity->attack,
                                             effect_message, sizeof(effect_message));
                        if (effect_message[0] != '\0') {
                            size_t used = strlen(last_event);
                            snprintf(last_event + used, sizeof(last_event) - used,
                                     " %s", effect_message);
                        }
                        if (player->hp <= 0) {
                            rescue_player(player, time);
                            rescued = 1;
                            adventure_active = 0;
                            on_floor = 0;
                        }
                    }
                }
            } else {
                player->x = new_x;
                player->y = new_y;
                snprintf(last_event, sizeof(last_event), "Вы переместились.");
            }

            if (adventure_active && map->cells[player->y][player->x] == 'D') {
                player->stamina -= STAIR_STEP_STAMINA_COST;
                add_hours(time, 1);
                trip_day = time->day;
                ++floor;
                player->gold += BASE_MAP_REWARD * floor;
                snprintf(last_event, sizeof(last_event),
                         "Вы перешли на этаж %d и получили %d золота.",
                         floor, BASE_MAP_REWARD * floor);

                if (player->stamina <= 0 || time->hour == 2) {
                    if (player->stamina <= 0) player->stamina = 0;
                    rescue_player(player, time);
                    rescued = 1;
                    adventure_active = 0;
                }
                on_floor = 0;
            }

            if (player->hp <= 0 && adventure_active) {
                rescue_player(player, time);
                rescued = 1;
                adventure_active = 0;
                on_floor = 0;
            }
        }

        map_destroy(&map);
    }

    if (rescued) {
        printf("Приключение завершено экстренной эвакуацией.\n");
        if (!diary_written) {
            write_diary(trip_day, floor, resources_gathered, monsters_defeated, 1);
            diary_written = 1;
        }
    }
}
