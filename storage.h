#ifndef STORAGE_H
#define STORAGE_H
#include <stdio.h>
#include "game.h"
enum { LINE = 256, NAME_SIZE = 50 };
extern const char *const levels[];
int readLine(FILE *file, char line[LINE]);
int validName(const char *s);
int number(const char *s, int min, int max, int *out);
void selectPlayer(const char *name);
int slotStatus(void);
int save(const Game *game);
int load(Game *game);
void recordResult(const Game *game, const char *name, int won);
void profile(const char *name, int history);
void showScores(void);
void resetScores(void);
typedef struct { int best[4]; unsigned long long streak; } Stats;
int playerStats(Stats *stats);
void loadDisplay(int *colors, int *motion);
void saveDisplay(int colors, int motion);
#endif
