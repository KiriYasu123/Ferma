#define _CRT_SECURE_NO_WARNINGS
#include "player.h"
#include "map.h"
#include "utils.h"
#include "save.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#ifdef _WIN32
#include <windows.h>
#endif

typedef enum MenuChoice {
    MENU_EXIT = 0,
    MENU_CREATE_PLAYER = 1,
    MENU_PLAYER_CARD = 2,
    MENU_TIME = 3,
    MENU_INVENTORY = 4,
    MENU_PUT_ITEM = 5,
    MENU_DROP_ITEM = 6,
    MENU_COMPRESS = 7,
    MENU_SEARCH = 8,
    MENU_DIARY = 9,
    MENU_ADVENTURE = 10,
    MENU_RESOURCES = 11,
    MENU_UPGRADE_HOUSE = 12,
    // буквенные пункты (вводятся буквами S, L, P)
    MENU_SAVE = 13,
    MENU_LOAD = 14,
    MENU_STATS = 15
} MenuChoice;

static void show_main_menu(const Player *player) {
    printf("\n----------- МЕНЮ ----------\n");
    if (player != NULL) printf("Привет, %s!\n", player->name);
    else printf("Персонаж ещё не создан.\n");
    printf("[0] Выход\n"
           "[1] Создать / пересоздать персонажа\n"
           "[2] Карточка персонажа\n"
           "[3] Управление временем\n"
           "[4] Посмотреть инвентарь\n"
           "[5] Положить предмет в слот\n"
           "[6] Выбросить предмет\n"
           "[7] Сжатие инвентаря\n"
           "[8] Поиск предмета в рюкзаке\n"
           "[9] Записать в дневник\n"
           "[10] Отправиться в приключение\n"
           "[11] Расшифровать старые записи\n"
           "[12] Улучшить жильё\n"
           "[S] Сохранить персонажа\n"
           "[L] Загрузить персонажа\n"
           "[P] Показать статистику\n");
}

// читаем номер пункта или букву S/L/P
static int read_menu_choice(int *choice) {
    char line[INPUT_LEN];
    char *end = NULL;
    long parsed;

    for (;;) {
        if (!read_line("Введите номер или букву -> ", line, sizeof(line))) return 0;

        if (line[0] != '\0' && line[1] == '\0') {
            switch (toupper((unsigned char)line[0])) {
            case 'S': *choice = MENU_SAVE; return 1;
            case 'L': *choice = MENU_LOAD; return 1;
            case 'P': *choice = MENU_STATS; return 1;
            default: break;
            }
        }

        parsed = strtol(line, &end, 10);
        if (end == line || *end != '\0' || parsed < MENU_EXIT || parsed > MENU_UPGRADE_HOUSE) {
            printf("Ошибка ввода. Введите номер от %d до %d или букву S, L, P.\n",
                   MENU_EXIT, MENU_UPGRADE_HOUSE);
            continue;
        }
        *choice = (int)parsed;
        return 1;
    }
}

// [S] сохранение (если файл уже есть — спрашиваем, перезаписывать ли)
static void save_menu(const Player *player, const GameTime *time, const char *path) {
    if (save_exists(path) &&
        !confirm("Файл сохранения уже существует. Перезаписать? (да/нет): ")) {
        printf("Сохранение отменено.\n");
        return;
    }
    if (save_game(player, time, path))
        printf("Персонаж сохранён в %s.\n", path);
}


static int require_player(const Player *player) { //есть ли персонаж
    if (player == NULL) {
        printf("Сначала создайте персонажа в пункте [1].\n");
        return 0;
    }
    return 1;
}

static void create_or_replace_player(Player **player) {
    if (player == NULL) return;

    if (*player != NULL) {
        if (!confirm("Персонаж уже существует. Удалить его и создать нового? (да/нет): ")) {
            printf("Пересоздание отменено.\n");
            return;
        }
        free_player(player);
    }

    *player = new_player();
}

static void time_menu(Player *player, GameTime *time) {
    int choice;
    int hours;

    for (;;) {
        printf("\n--- УПРАВЛЕНИЕ ВРЕМЕНЕМ ---\n"
               "[1] Посмотреть на часы\n"
               "[2] Пропустить время (ждать)\n"
               "[3] Отдых (лечь спать)\n"
               "[0] Назад\n");

        if (!read_int("Выберите действие: ", 0, 3, &choice)) return;
        if (choice == 0) return;

        if (choice == 1) {
            print_time(time);
        } else if (choice == 2) {
            if (time->hour >= 2 && time->hour < 8) {
                printf("Сейчас ночь. Нужно лечь спать.\n");
                continue;
            }

            int hours_until_night = (time->hour < 2)
                ? 2 - time->hour
                : 26 - time->hour;

            if (hours_until_night <= 0) {
                printf("Сейчас уже 02:00 или позже. Пора спать.\n");
                continue;
            }

            if (!read_int("На сколько часов ждать?: ", 1, hours_until_night, &hours)) return;
            add_hours(time, hours);
            printf("Сейчас: ");
            print_time(time);
        } else if (choice == 3) {
            if (player == NULL) {
                printf("Персонаж не создан. Время перейдёт на утро, но восстанавливать нечего.\n");
            } else {
                rest(player);
            }

            ++time->day;
            time->hour = 8;
            printf("Наступило утро. ");
            print_time(time);
        }
    }
}

// Отчёт о каждом походе записывается автоматически в map.c. 
static void write_diary(const Player *player, const GameTime *time,
                        const char item_names[ITEMS_COUNT][ITEM_LEN]) {
    FILE *diary;

    if (player == NULL) return;

    diary = fopen(DIARY_FILE, "a");
    if (diary == NULL) {
        printf("Не удалось открыть %s.\n", DIARY_FILE);
        return;
    }

    fprintf(diary, "Фермер: %s\n", player->name);
    fprintf(diary, "День %d, %02d:00\n", time->day, time->hour);
    fprintf(diary, "Здоровье: %d/%d, выносливость: %d/%d, золото: %d\n",
            player->hp, player->max_hp, player->stamina,
            player->max_stamina, player->gold);
    fprintf(diary, "Инвентарь:\n");

    for (int i = 0; i < INV_SIZE; ++i) {
        int id = player->inventory[i];
        if (id < 0 || id >= ITEMS_COUNT) id = 0;
        fprintf(diary, "Слот %d: %s\n", i, item_names[id]);
    }

    fprintf(diary, "\n");
    fclose(diary);
    printf("Запись добавлена в %s.\n", DIARY_FILE);
}

int main(int argc, char *argv[]) {
#ifdef _WIN32
    SetConsoleOutputCP(65001);
    SetConsoleCP(65001);
#endif
    srand((unsigned int)time(NULL));

    Player *player = NULL;
    GameTime game_time = { 1, 8 };
    char item_names[ITEMS_COUNT][ITEM_LEN];
    const char *save_path = SAVE_FILE;
    int choice;

    load_items(item_names);

    // быстрая загрузка: ./game save.txt
    if (argc > 1) {
        printf("Загружаем профиль из файла: %s\n", argv[1]);
        if (load_game(argv[1], &player, &game_time)) save_path = argv[1];
        else printf("Игра запускается в обычном режиме.\n");
    }

    for (;;) {
        show_main_menu(player);
        if (!read_menu_choice(&choice)) {
            break;
        }

        switch ((MenuChoice)choice) {
        case MENU_EXIT:
            printf("До свидания!\n");
            free_player(&player);
            return 0;

        case MENU_CREATE_PLAYER:
            create_or_replace_player(&player);
            break;

        case MENU_PLAYER_CARD:
            if (require_player(player))
                show_card(player, (const char (*)[ITEM_LEN])item_names, &game_time);
            break;

        case MENU_TIME:
            time_menu(player, &game_time);
            break;

        case MENU_INVENTORY:
            if (require_player(player))
                show_inventory(player, (const char (*)[ITEM_LEN])item_names);
            break;

        case MENU_PUT_ITEM:
            if (require_player(player))
                put_item(player, (const char (*)[ITEM_LEN])item_names);
            break;

        case MENU_DROP_ITEM:
            if (require_player(player))
                drop_item(player, (const char (*)[ITEM_LEN])item_names);
            break;

        case MENU_COMPRESS:
            if (require_player(player))
                pack_inventory(player, (const char (*)[ITEM_LEN])item_names);
            break;

        case MENU_SEARCH:
            if (require_player(player)) search_item(player, item_names);
            break;

        case MENU_DIARY:
            if (require_player(player))
                write_diary(player, &game_time, (const char (*)[ITEM_LEN])item_names);
            break;

        case MENU_ADVENTURE:
            if (require_player(player)) play_adventure(player, &game_time);
            break;

        case MENU_RESOURCES:
            count_resources();
            break;

        case MENU_UPGRADE_HOUSE:
            if (require_player(player)) upgrade_house(player);
            break;

        case MENU_SAVE:
            if (require_player(player)) save_menu(player, &game_time, save_path);
            break;

        case MENU_LOAD:
            load_game(save_path, &player, &game_time);
            break;

        case MENU_STATS:
            if (require_player(player)) stats_print(&player->stats, player->name);
            break;

        default:
            printf("Нет такого пункта меню.\n");
            break;
        }
    }

    free_player(&player);
    return 0;
}
