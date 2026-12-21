#ifndef SAVE_H
#define SAVE_H

#include "Player.h"

#define SAVE_FILE "save.txt"

int save_exists(const char *path);
int save_game(const Player *player, const GameTime *time, const char *path);
int load_game(const char *path, Player **player, GameTime *time);

#endif
