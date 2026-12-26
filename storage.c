#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#include <unistd.h>
#else
#include <io.h>
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#endif
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "game.h"
#include "storage.h"
#include "accounts.h"
#define SCORES "highscores.txt"
#define LEGACY "save_game.txt"
static char slot[128], journal[128], backup[140], pending[140];
enum { TOP = 5 };
typedef struct { char name[NAME_SIZE]; int attempts; } Score;
const char *const levels[] = {"Easy", "Medium", "Hard", "Expert"};

/* Consume a whole record even on overflow. Return -1 for invalid data. */
int readLine(FILE *file, char line[LINE]) {
    int c, n = 0, valid = 1;
    while ((c = fgetc(file)) != EOF && c != '\n') {
        if (!c || n == LINE - 1) valid = 0;
        else line[n++] = (char)c;
    }
    if (c == EOF && !n && valid) return 0;
    if (n && line[n-1] == '\r') n--;
    line[n] = '\0';
    return valid && !ferror(file) ? 1 : -1;
}

int validName(const char *s) {
    size_t n = strlen(s);
    if (!n || n >= NAME_SIZE || *s == ' ' || s[n-1] == ' ') return 0;
    for (; *s; ++s)
        if ((unsigned char)*s < 32 || *s == 127) return 0;
    return 1;
}

int number(const char *s, int min, int max, int *out) {
    if (!s || *s < '0' || *s > '9') return 0;
    char *end;
    errno = 0;
    long value = strtol(s, &end, 10);
    if (errno || *end || value < min || value > max) return 0;
    *out = (int)value;
    return 1;
}

static int pair(FILE *file, int *a, int *b) {
    char line[LINE];
    return readLine(file, line) == 1 &&
        number(strtok(line, " \t"), 0, INT_MAX, a) &&
        number(strtok(NULL, " \t"), 0, INT_MAX, b) && !strtok(NULL, " \t");
}

static int readCode(FILE *file, int size, Code *code) {
    char line[LINE];
    if (readLine(file, line) != 1) return 0;
    char *token = strtok(line, " \t");
    for (int i = 0; i < size; ++i) {
        if (!token || token[1]) return 0;
        code->digits[i] = *token;
        token = strtok(NULL, " \t");
    }
    code->digits[size] = 0;
    return !token && validCode(code->digits, size);
}

static int parseSave(FILE *file, Game *game) {
    Code last = {{0}};
    int hits, nearHits;
    int first = fgetc(file);
    if (first == 'V') {
        int version;
        if (!pair(file, &version, &game->limit) || version != 2 ||
            (game->limit && game->limit != 10) ||
            !pair(file, &game->hints, &game->seconds)) return 0;
    } else if (ungetc(first, file) == EOF) return 0;
    if (!pair(file, &game->size, &game->attempts) ||
        game->size < 3 || game->size > MAX_DIGITS || game->attempts > INT_MAX-10 || game->hints >= game->size ||
        (game->limit && game->attempts >= game->limit) ||
        !readCode(file, game->size, &game->secret)) return 0;
    if (game->attempts) {
        if (!readCode(file, game->size, &last) || !pair(file, &hits, &nearHits)) return 0;
        Result r = evaluate(game->secret, last);
        if (hits == game->size || hits != r.hits || nearHits != r.nearHits) return 0;
    }
    /* Legacy saves end here. Extra lines hold earlier guesses, oldest first. */
    char line[LINE];
    int status;
    while ((status = readLine(file, line)) == 1) {
        if (game->count >= HISTORY - 1 || game->count + 1 >= game->attempts ||
            !validCode(line, game->size) || !strcmp(line, game->secret.digits)) return 0;
        Code previous = {{0}};
        strcpy(previous.digits, line);
        remember(game, previous);
    }
    if (game->attempts) remember(game, last);
    return status == 0 && !ferror(file);
}

static void writeCode(FILE *file, Code code) {
    for (int i = 0; code.digits[i]; ++i) fprintf(file, "%c ", code.digits[i]);
    fputc('\n', file);
}

static int replaceFile(const char *temp, const char *target) {
#ifdef _WIN32
    return MoveFileExA(temp, target, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    return rename(temp, target) == 0;
#endif
}

static void serialize(FILE *file, const Game *game) {
    fprintf(file, "V2 %d\n%d %d\n", game->limit, game->hints, game->seconds);
    fprintf(file, "%d %d\n", game->size, game->attempts);
    writeCode(file, game->secret);
    if (game->count) {
        Code last = game->guesses[game->count - 1];
        writeCode(file, last);
        Result r = evaluate(game->secret, last);
        fprintf(file, "%d %d\n", r.hits, r.nearHits);
        for (int i = 0; i < game->count - 1; ++i)
            fprintf(file, "%s\n", game->guesses[i].digits);
    }
}

static int writeSnapshot(const Game *game, const char *temp, const char *target) {
    FILE *file = fopen(temp, "wx");
    if (!file) return 0;
    serialize(file, game);
    int ok = !ferror(file) && fflush(file) == 0;
#ifdef _WIN32
    if (ok) ok = _commit(_fileno(file)) == 0;
#else
    if (ok) ok = fsync(fileno(file)) == 0;
#endif
    if (fclose(file)) ok = 0;
    if (ok && replaceFile(temp, target)) return 1;
    remove(temp);
    return 0;
}

int save(const Game *game) {
    if (online()) {
        FILE *file = cloudRead(-1);
        if (!file) return 0;
        serialize(file, game);
        int ok = cloudWrite(file, 0);
        fclose(file);
        if (!ok) puts("Cloud sync failed. Check your connection or sign in again.");
        return ok;
    }
    if (!writeSnapshot(game, pending, slot)) return 0;
    char temp[150];
    snprintf(temp, sizeof temp, "%s.tmp", backup);
    /* The primary is durable now. A stale backup staging file is redundant. */
    if (remove(temp) && errno != ENOENT) {
        puts("Primary save updated, backup staging file inaccessible.");
        return 1;
    }
    if (!writeSnapshot(game, temp, backup))
        puts("Primary save updated, backup unavailable.");
    return 1;
}

static void recordScore(int level, const char *name, int attempts) {
    FILE *file = fopen(SCORES, "a");
    if (!file) {
        perror(SCORES);
        return;
    }
    int written = fprintf(file, "%d %s %d\n", level, name, attempts);
    if (fclose(file) || written < 0) puts("Could not record score.");
}

void showScores(void) {
    Score best[4][TOP] = {0};
    FILE *file = fopen(SCORES, "r");
    if (!file) {
        if (errno == ENOENT) puts("No scores yet.");
        else perror(SCORES);
        return;
    }
    char line[LINE];
    int status;
    while ((status = readLine(file, line)) != 0) {
        if (status < 0 || line[0] < '1' || line[0] > '4' || line[1] != ' ') continue;
        char *name = line + 2;
        char *end = strrchr(name, ' ');
        if (!end) continue;
        *end++ = 0;
        int attempts;
        if (!validName(name) || !number(end, 1, INT_MAX, &attempts)) continue;
        Score *row = best[line[0] - '1'];
        for (int i = 0; i < TOP; ++i) {
            if (row[i].attempts && row[i].attempts <= attempts) continue;
            for (int j = TOP - 1; j > i; --j) row[j] = row[j-1];
            row[i].attempts = attempts;
            strcpy(row[i].name, name);
            break;
        }
    }
    if (ferror(file)) puts("Warning: incomplete scores.");
    fclose(file);
    puts("\nHIGH SCORES  /  Lowest score wins (+2 per hint)");
    for (int i = 0; i < 4; ++i) {
        printf("\n%s  /  %d digits\n", levels[i], i+3);
        if (!best[i][0].attempts) puts("  No scores yet.");
        for (int j = 0; j < TOP && best[i][j].attempts; ++j)
            printf("  %d. %4d  %s\n", j+1, best[i][j].attempts, best[i][j].name);
    }
}

/* Encode the exact name so punctuation and case cannot collide on Windows. */
void selectPlayer(const char *name) {
    char key[NAME_SIZE * 2] = {0};
    for (size_t i = 0; name[i]; ++i)
        snprintf(key + 2*i, 3, "%02x", (unsigned)(unsigned char)name[i]);
    snprintf(slot, sizeof slot, "player_%s.sav", key);
    snprintf(backup, sizeof backup, "%s.bak", slot);
    snprintf(pending, sizeof pending, "%s.tmp", slot);
    snprintf(journal, sizeof journal, "player_%s.log", key);
}

static int readStats(const char *name, int history, Stats *stats) {
    int quiet = stats != NULL;
    if (quiet) memset(stats, 0, sizeof *stats);
    if (!quiet) printf("\nPLAYER  /  %s\n", name);
    FILE *file = online() ? cloudRead(1) : fopen(journal, "r");
    if (!file) {
        if (quiet) return errno == ENOENT;
        if (errno == ENOENT) puts("Finish a solo game to earn your first result.");
        else perror(journal);
        return 0;
    }
    char line[LINE];
    int best[4] = {0}, clean = 0, challenge = 0, status;
    unsigned long long streak = 0, longest = 0;
    if (history) puts("  Level   | Mode      | Result | Guesses | Hints | Time  | Code");
    double wins = 0, losses = 0, total = 0;
    while ((status = readLine(file, line))) {
        int size, attempts, hints, limit, won;
        if (status < 0 || !number(strtok(line, " "), 3, MAX_DIGITS, &size) ||
            !number(strtok(NULL, " "), 1, INT_MAX-10, &attempts) ||
            !number(strtok(NULL, " "), 0, size-1, &hints) ||
            !number(strtok(NULL, " "), 0, 10, &limit) ||
            !number(strtok(NULL, " "), 0, 1, &won)) continue;
        if ((limit && limit != 10) || (limit && attempts > limit) ||
            (!won && (!limit || attempts != limit))) continue;
        /* Earlier logs have five fields and no time or solution. */
        char *extra = strtok(NULL, " ");
        int seconds = 0;
        char duration[32] = "--";
        const char *code = "--";
        if (extra) {
            if (!number(extra, 0, INT_MAX, &seconds)) continue;
            code = strtok(NULL, " ");
            if (!code || !validCode(code, size) || strtok(NULL, " ")) continue;
            snprintf(duration, sizeof duration, "%d:%02d", seconds/60, seconds%60);
        }
        if (history)
            printf("  %-7s | %-9s | %-6s | %7d | %5d | %-5s | %s\n",
                   levels[size-3], limit ? "Challenge" : "Classic", won ? "Win" : "Loss",
                   attempts, hints, duration, code);
        if (limit) {
            streak = won ? streak+1 : 0;
            if (streak > longest) longest = streak;
        }
        if (!won) { losses++; continue; }
        wins++;
        total += attempts;
        int score = attempts + hints*2;
        int *record = best + size-3;
        if (!*record || score < *record) *record = score;
        if (!hints) clean = 1;
        if (limit) challenge = 1;
    }
    int complete = !ferror(file);
    fclose(file);
    if (quiet) {
        memcpy(stats->best, best, sizeof best);
        stats->streak = streak;
        return complete;
    }
    if (!complete) puts("Warning: incomplete profile.");
    printf("Challenge streak: %llu  Best streak: %llu\n", streak, longest);
    printf("Wins: %.0f  Losses: %.0f  Average guesses per win: %.2f\n",
           wins, losses, wins ? total/wins : 0);
    for (int i = 0; i < 4; i++)
        if (best[i]) printf("%s personal best: %d\n", levels[i], best[i]);
    puts("Achievements");
    if (wins) puts("  First crack");
    if (clean) puts("  No hints needed");
    if (challenge) puts("  Under pressure");
    if (best[3]) puts("  Expert decoder");
    if (best[2]) puts("  Five-digit master");
    return complete;
}

void profile(const char *name, int history) {
    readStats(name, history, NULL);
}

int playerStats(Stats *stats) {
    return readStats(NULL, 0, stats);
}

void recordResult(const Game *g, const char *name, int won) {
    if (won) recordScore(g->size-2, name, g->attempts + 2*g->hints);
    FILE *file = online() ? cloudRead(-1) : fopen(journal, "a");
    if (file) {
        int ok = fprintf(file, "%d %d %d %d %d %d %s\n", g->size, g->attempts,
                         g->hints, g->limit, won, g->seconds, g->secret.digits);
        if (online()) {
            if (ok < 0 || !cloudWrite(file, 1)) puts("Result not synced. Sign in again to check your save.");
            fclose(file);
            return;
        }
        if (fclose(file) || ok < 0) puts("Could not update profile.");
    } else perror(journal);
    if (online()) return;
    if (remove(backup) && errno != ENOENT) perror(backup);
    if (remove(slot) && errno != ENOENT) perror(slot);
}

void resetScores(void) {
    if (!remove(SCORES)) puts("Scores reset.");
    else if (errno == ENOENT) puts("No scores yet.");
    else perror(SCORES);
}

/* A fully written pending snapshot can survive a crash before rename. */
static int readSnapshot(const char *path, Game *out) {
    FILE *file = fopen(path, "r");
    if (!file) return errno == ENOENT ? 0 : -1;
    Game g = {0};
    int ok = parseSave(file, &g);
    fclose(file);
    if (!ok) return -1;
    *out = g;
    return 1;
}

static int recoverPending(void) {
    Game g;
    int status = readSnapshot(pending, &g);
    if (status == 1) {
        if (!replaceFile(pending, slot)) return 0;
        puts("Recovered interrupted save.");
    } else if (status < 0) {
        /* Keep unrecognized files intact. Quarantine our truncated output. */
        FILE *file = fopen(pending, "r");
        if (!file) return 0;
        int ours = fgetc(file) == 'V';
        fclose(file);
        if (ours) {
            char broken[150];
            snprintf(broken, sizeof broken, "%s.partial", slot);
            if (!replaceFile(pending, broken)) return 0;
        }
    }
    return 1;
}

int slotStatus(void) {
    if (online()) return cloudHasSave();
    if (!recoverPending()) { perror("Recovery"); return -1; }
    Game g;
    return readSnapshot(slot, &g) != 0 || readSnapshot(backup, &g) != 0;
}

int load(Game *game) {
    if (online()) {
        if (!cloudHasSave()) { puts("No saved game found."); return 0; }
        FILE *file = cloudRead(0);
        if (!file) return 0;
        Game g = {0};
        int ok = parseSave(file, &g);
        fclose(file);
        if (ok) *game = g;
        else puts("Invalid cloud save.");
        return ok;
    }
    if (!recoverPending()) { perror("Recovery"); return 0; }
    int primary = readSnapshot(slot, game);
    if (primary == 1) return 1;
    int spare = readSnapshot(backup, game);
    if (spare == 1) {
        if (!writeSnapshot(game, pending, slot)) { puts("Could not restore backup."); return 0; }
        puts("Recovered from backup.");
        return 1;
    }
    int legacy = primary || spare ? -1 : readSnapshot(LEGACY, game);
    if (legacy != 1) {
        puts(legacy ? "Invalid or incomplete save. File left unchanged." : "No saved game found.");
        return 0;
    }
    if (!save(game)) { puts("Migration failed. Original preserved."); return 0; }
    if (remove(LEGACY)) perror(LEGACY);
    return 1;
}

#define SETTINGS "display.cfg"
void loadDisplay(int *colors, int *motion) {
    FILE *file = fopen(SETTINGS, "r");
    if (!file) return;
    int c, m;
    if (pair(file, &c, &m) && c <= 1 && m <= 1) {
        *colors = c;
        *motion = m;
    }
    fclose(file);
}

void saveDisplay(int colors, int motion) {
    FILE *file = fopen(SETTINGS ".tmp", "w");
    if (!file) { perror(SETTINGS); return; }
    int ok = fprintf(file, "%d %d\n", colors, motion) > 0;
    if (fclose(file) || !ok || !replaceFile(SETTINGS ".tmp", SETTINGS))
        puts("Display choices apply to this session only.");
}
