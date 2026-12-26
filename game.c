#include "game.h"
#include <stdlib.h>
#include <string.h>

int validCode(const char *s, int size) {
    if (size < 3 || size > MAX_DIGITS || strlen(s) != (size_t)size) return 0;
    for (; *s; ++s)
        if (*s < '0' || *s > '9' || strchr(s + 1, *s)) return 0;
    return 1;
}

Code generate(int size) {
    char pool[] = "0123456789";
    Code code = {{0}};
    if (size < 3 || size > MAX_DIGITS) return code;
    for (int i = 0; i < size; ++i) {
        int index = rand() % (10 - i);
        code.digits[i] = pool[index];
        pool[index] = pool[9 - i];
    }
    return code;
}

/* Both codes contain unique digits. */
Result evaluate(Code secret, Code guess) {
    Result r = {0, 0};
    for (int i = 0; guess.digits[i]; ++i) {
        if (secret.digits[i] == guess.digits[i]) r.hits++;
        else if (strchr(secret.digits, guess.digits[i])) r.nearHits++;
    }
    return r;
}

void remember(Game *game, Code guess) {
    if (game->count == HISTORY) {
        memmove(game->guesses, game->guesses + 1, (HISTORY - 1) * sizeof(Code));
        game->count--;
    }
    game->guesses[game->count++] = guess;
}

/* Generate permutations in order, including codes starting with zero. */
static int expand(Code pool[], Code prefix, int depth, int size) {
    if (depth == size) {
        pool[0] = prefix;
        return 1;
    }
    int count = 0;
    for (char digit = '0'; digit <= '9'; digit++) {
        if (strchr(prefix.digits, digit)) continue;
        prefix.digits[depth] = digit;
        count += expand(pool + count, prefix, depth + 1, size);
        prefix.digits[depth] = 0;
    }
    return count;
}

int candidates(Code pool[], int size) {
    if (size < 3 || size > MAX_DIGITS) return 0;
    Code empty = {{0}};
    return expand(pool, empty, 0, size);
}

/* Keep exactly the secrets that would produce the reported feedback.
   No matches leaves the original pool untouched for a corrected answer. */
int narrow(Code pool[], int count, Code guess, Result feedback) {
    int kept = 0;
    for (int i = 0; i < count; i++) {
        Result r = evaluate(pool[i], guess);
        if (r.hits == feedback.hits && r.nearHits == feedback.nearHits)
            pool[kept++] = pool[i];
    }
    return kept;
}

/* Minimize expected survivors. A feedback bucket of size n occurs with
   probability n/N and leaves n choices. Sample both axes for large pools. */
Code chooseGuess(const Code pool[], int count) {
    int probes = count < 64 ? count : 64;
    int sample = count < 1024 ? count : 1024;
    int best = 0, cost = sample*sample + 1;
    for (int i = 0; i < probes; i++) {
        int index = i*count/probes;
        int buckets[7][7] = {{0}};
        int sum = 0;
        for (int j = 0; j < sample && sum < cost; j++) {
            Result r = evaluate(pool[j*count/sample], pool[index]);
            int *n = &buckets[r.hits][r.nearHits];
            sum += 2*(*n) + 1;
            (*n)++;
        }
        if (sum < cost) {
            cost = sum;
            best = index;
        }
    }
    return pool[best];
}
