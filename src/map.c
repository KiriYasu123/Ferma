#define _CRT_SECURE_NO_WARNINGS
#include "map.h"

#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>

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

    printf("Память массива сущностей по адресу %p освобождена\n", (void *)(*map)->entities);
    free((*map)->entities);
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
                if (dx * dx + dy * dy <= VIEW * VIEW)
                    putchar(map->cells[y][x]);
                else
                    putchar('?');
            }
        }
        putchar('\n');
    }
}


// результат одного хода (и всего этажа)
typedef enum TurnResult {
    TURN_CONTINUE,
    TURN_NEXT_FLOOR,
    TURN_HOME,
    TURN_RESCUED,
    TURN_QUIT
} TurnResult;

// клавиши управления
#define KEY_UP 'W'
#define KEY_DOWN 'S'
#define KEY_LEFT 'A'
#define KEY_RIGHT 'D'
#define KEY_HOME 'Q'
#define COMMAND_LEN 16

// экстренная эвакуация и потеря золота
static void rescue_player(Player *player, GameTime *time) {
    int lost = player->gold * RESCUE_GOLD_PERCENT / 100;
    player->gold -= lost;
    if (player->hp < 1) player->hp = 1;
    if (time->hour >= MORNING_HOUR) ++time->day;
    time->hour = MORNING_HOUR;
    player->stunned = 0;
    player->bleed_turns = 0;
    player->bleed_damage = 0;

    printf("\nГерой выбился из сил! Спасательная служба доставила его домой.\n");
    printf("За услуги удержано %d золота. Герой проснулся на следующее утро.\n", lost);
}

// показываем хп и эффекты
static void show_hud(const Player *player, const GameTime *time, int floor) {
    printf("\nHP: %d/%d | Выносливость: %d/%d | Атака: %d | Защита: %d | Золото: %d | Этаж: %d | Время: %02d:00\n",
           player->hp, player->max_hp, player->stamina, player->max_stamina,
           player->attack, player->defense, player->gold, floor, time->hour);
    if (player->stunned) printf("Статус: Оглушение\n");
    if (player->bleed_turns > 0)
        printf("Статус: Кровотечение (%d ходов, -%d HP за ход)\n",
               player->bleed_turns, player->bleed_damage);
}

// рисуем весь экран хода
static void show_screen(const Map *map, const Player *player, const GameTime *time,
                        const Trip *trip) {
    show_hud(player, time, trip->floor);
    map_print(map, player->x, player->y);
    printf("Последнее событие: %s\n", trip->last_event);
    printf("W — вверх, A — влево, S — вниз, D — вправо, Q — домой с U\n");
}

// можно ли начинать поход
static int can_start_adventure(const Player *player, const GameTime *time) {
    if (player->stamina <= 0) {
        printf("Недостаточно выносливости для похода.\n");
        return 0;
    }
    if (time->hour >= NIGHT_START_HOUR && time->hour < MORNING_HOUR) {
        printf("Ночью отправляться в приключение нельзя. Сначала отдохните.\n");
        return 0;
    }
    return 1;
}

// создаем новый этаж: карта, герой, лестницы и сущности
static Map *create_floor(Player *player, int floor) {
    int size = random_num(MAP_MIN, MAP_MAX);
    int obstacle_percent = random_num(OBST_MIN, OBST_MAX);
    int ux, uy;
    Map *map = map_create(size, size, floor);

    if (map == NULL) return NULL;

    fill_map(map);
    place_hero(map, player);
    place_stairs_up(map, player->x, player->y, &ux, &uy);
    place_stairs_down(map, player->x, player->y, ux, uy);
    entity_generate_for_map(map, floor, obstacle_percent);
    return map;
}

// читаем клавишу
static int read_command(char *command) {
    char line[COMMAND_LEN];

    if (!read_line("Введите команду -> ", line, sizeof(line))) return 0;
    *command = (char)toupper((unsigned char)line[0]);
    return 1;
}

// считаем клетку, куда хочет пойти герой
static int get_target(char command, const Player *player, int *new_x, int *new_y) {
    *new_x = player->x;
    *new_y = player->y;

    switch (command) {
    case KEY_UP: --(*new_y); break;
    case KEY_DOWN: ++(*new_y); break;
    case KEY_LEFT: --(*new_x); break;
    case KEY_RIGHT: ++(*new_x); break;
    default: return 0;
    }
    return 1;
}

// стена или край карты
static int is_blocked(const Map *map, int x, int y) {
    return x < 0 || x >= map->width || y < 0 || y >= map->height ||
           map->cells[y][x] == '#' || map->cells[y][x] == '?';
}

// уходим домой, только если стоим на лестнице U
static TurnResult try_go_home(const Map *map, const Player *player) {
    if (map->cells[player->y][player->x] == 'U') {
        printf("Вы вернулись домой. Золото сохранено.\n");
        return TURN_HOME;
    }
    printf("Домой можно уйти только с лестницы U!\n");
    return TURN_CONTINUE;
}

// тратим выносливость, возвращаем 0 если она закончилась
static int spend_stamina(Player *player, char target_cell) {
    if (target_cell == '.' || target_cell == 'U' || target_cell == 'D')
        player->stamina -= NORMAL_STEP_STAMINA_COST;
    else
        player->stamina -= ACTION_STAMINA_COST;

    if (player->stamina <= 0) {
        player->stamina = 0;
        return 0;
    }
    return 1;
}

// либо шаг, либо взаимодействие с объектом на клетке
static void act_on_cell(Map *map, Player *player, Trip *trip,
                        const char item_names[ITEMS_COUNT][ITEM_LEN],
                        int new_x, int new_y) {
    Entity *entity = entity_find(map, new_x, new_y);

    // оглушение живет только до следующей драки с монстром
    if (player->stunned && (entity == NULL || entity->type != ENT_MONSTER))
        player->stunned = 0;

    if (entity != NULL) {
        entity_interact(map, player, entity, trip, item_names);
    } else {
        player->x = new_x;
        player->y = new_y;
        add_event(trip, "Вы переместились.");
    }
}

// спускаемся на следующий этаж
static TurnResult go_downstairs(Player *player, GameTime *time, Trip *trip) {
    char text[TEXT_LEN];

    player->stamina -= STAIR_STEP_STAMINA_COST;
    add_hours(time, 1);
    trip->day = time->day;
    stats_register_floor_time(&player->stats, floorlog_elapsed(&trip->floor_log));
    floorlog_printf(&trip->floor_log, "Переход на следующий уровень");
    ++trip->floor;
    player->gold += BASE_MAP_REWARD * trip->floor;
    snprintf(text, sizeof(text), "Вы перешли на этаж %d и получили %d золота.",
             trip->floor, BASE_MAP_REWARD * trip->floor);
    add_event(trip, text);

    if (player->stamina <= 0 || time->hour == NIGHT_START_HOUR) {
        if (player->stamina < 0) player->stamina = 0;
        return TURN_RESCUED;
    }
    return TURN_NEXT_FLOOR;
}

// сторона света для лога
static const char *direction_name(int dx, int dy) {
    if (dy < 0) return "север";
    if (dy > 0) return "юг";
    if (dx < 0) return "запад";
    return "восток";
}

// один ход героя в сторону клетки (new_x, new_y)
static TurnResult make_move(Map *map, Player *player, GameTime *time, Trip *trip,
                            const char item_names[ITEMS_COUNT][ITEM_LEN],
                            int new_x, int new_y) {
    Entity *target;

    trip->last_event[0] = '\0';

    if (!spend_stamina(player, map->cells[new_y][new_x])) return TURN_RESCUED;

    entity_bleed_tick(map, player, trip);
    if (player->hp <= 0) return TURN_RESCUED;

    // шаг — это перемещение на пустую клетку или на ягоды
    target = entity_find(map, new_x, new_y);
    if (target == NULL || target->type == ENT_HEAL) {
        ++player->stats.steps;
        floorlog_printf(&trip->floor_log, "Шаг на %s",
                        direction_name(new_x - player->x, new_y - player->y));
    }

    act_on_cell(map, player, trip, item_names, new_x, new_y);
    if (player->hp <= 0) return TURN_RESCUED;

    if (map->cells[player->y][player->x] == 'D') return go_downstairs(player, time, trip);
    return TURN_CONTINUE;
}

// ввод команды и ход
static TurnResult play_turn(Map *map, Player *player, GameTime *time, Trip *trip,
                            const char item_names[ITEMS_COUNT][ITEM_LEN]) {
    char command;
    int new_x, new_y;

    if (!read_command(&command)) return TURN_QUIT;
    if (command == KEY_HOME) return try_go_home(map, player);

    if (!get_target(command, player, &new_x, &new_y)) {
        printf("Неизвестная команда.\n");
        return TURN_CONTINUE;
    }
    if (is_blocked(map, new_x, new_y)) {
        snprintf(trip->last_event, EVENT_LEN, "Туда не пройти!");
        return TURN_CONTINUE;
    }
    return make_move(map, player, time, trip, item_names, new_x, new_y);
}

// один этаж от создания карты до ухода с него
static TurnResult play_floor(Player *player, GameTime *time, Trip *trip,
                             const char item_names[ITEMS_COUNT][ITEM_LEN]) {
    TurnResult result = TURN_CONTINUE;
    Map *map = create_floor(player, trip->floor);

    if (map == NULL) {
        printf("Не удалось создать карту.\n");
        return TURN_QUIT;
    }

    if (trip->floor > player->stats.max_floor) player->stats.max_floor = trip->floor;
    floorlog_open(&trip->floor_log, player->name, trip->floor, player->x, player->y);

    while (result == TURN_CONTINUE) {
        show_screen(map, player, time, trip);
        result = play_turn(map, player, time, trip, item_names);
    }

    if (result == TURN_RESCUED) floorlog_printf(&trip->floor_log, "Экстренная эвакуация");
    else if (result == TURN_HOME) floorlog_printf(&trip->floor_log, "Возвращение домой по лестнице");
    else if (result == TURN_QUIT) floorlog_printf(&trip->floor_log, "Поход прерван");
    floorlog_close(&trip->floor_log);

    map_destroy(&map);
    return result;
}

// итог похода: эвакуация и запись в дневник
static void finish_trip(Player *player, GameTime *time, const Trip *trip, TurnResult result) {
    int rescued = (result == TURN_RESCUED);

    if (rescued) {
        rescue_player(player, time);
        printf("Приключение завершено экстренной эвакуацией.\n");
    }
    if (rescued || result == TURN_HOME) {
        write_trip_diary(trip->day, trip->floor, trip->resources, trip->monsters, rescued);
    }
}

// запускаем приключение
void play_adventure(Player *player, GameTime *time) {
    Trip trip = { 0 };
    char item_names[ITEMS_COUNT][ITEM_LEN];
    TurnResult result;

    if (player == NULL || time == NULL) {
        printf("Сначала создайте персонажа.\n");
        return;
    }
    if (!can_start_adventure(player, time)) return;

    trip.floor = 1;
    trip.day = time->day;
    snprintf(trip.last_event, EVENT_LEN, "Вы отправились в приключение.");
    load_items(item_names);

    do {
        result = play_floor(player, time, &trip, (const char (*)[ITEM_LEN])item_names);
    } while (result == TURN_NEXT_FLOOR);

    finish_trip(player, time, &trip, result);
}
