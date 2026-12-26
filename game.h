#ifndef GAME_H
#define GAME_H
enum { HISTORY = 10, MAX_CODES = 151200, MAX_DIGITS = 6 };
typedef struct { char digits[MAX_DIGITS+1]; } Code;
typedef struct { int hits, nearHits; } Result;
typedef struct {
    int size, attempts, count;
    int limit, hints, seconds;
    Code secret, guesses[HISTORY];
} Game;

int validCode(const char *s, int size);
Code generate(int size);
Result evaluate(Code secret, Code guess);
void remember(Game *game, Code guess);
int candidates(Code pool[], int size);
Code chooseGuess(const Code pool[], int count);
int narrow(Code pool[], int count, Code guess, Result feedback);
#endif
