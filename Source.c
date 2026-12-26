#ifdef _WIN32
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#endif
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "game.h"
#include "console.h"
#include "storage.h"
#include "accounts.h"
static int prompt(const char *label, char line[LINE]) {
    for (;;) {
        fputs(label, stdout);
        fflush(stdout);
        int status = readLine(stdin, line);
        if (status >= 0) return status;
        puts("Invalid or too long input.");
    }
}

static int menu(const char *options, char max) {
    char line[LINE];
    puts(options);
    while (prompt("Choose > ", line)) {
        if (line[0] >= '1' && line[0] <= max && !line[1])
            return line[0] - '0';
        printf("Choose an option from 1 to %c.\n", max);
    }
    return 0;
}

static int welcome(void) {
    char line[LINE];
    tone(CYAN);
    puts("\n  +------------------------------------------+"
         "\n  |                  .----.                  |"
         "\n  |                 /      \\                 |"
         "\n  |                _|______|_                |"
         "\n  |               |    ()    |               |"
         "\n  |               |____||____|               |"
         "\n  |                                          |");
    tone(GOLD);
    animate("  |         WELCOME TO CODE BREAKER          |");
    tone(CYAN);
    puts("  |                                          |"
         "\n  +------------------------------------------+\n");
    tone(GREEN);
    puts("          Press ENTER to start playing");
    tone(NORMAL);
    while (prompt("  > ", line)) {
        if (!line[0]) return 1;
        puts("  Press ENTER without typing anything.");
    }
    return 0;
}

static int mainMenu(const char *name) {
    static const char *const labels[] = {
        "My Profile", "Classic", "Resume", "High Scores", "Reset Scores",
        "Sign Out", "Rules", "Challenge (10 guesses)", "Two Players", "Computer Guesses",
        "Display Settings", "History", "Switch User", "Exit"
    };
    static const char keys[] = "0123456789DHSE";
    tone(CYAN);
    printf("\n  CODE BREAKER   /   %s\n", name);
    puts("  ------------------------------------------");
    for (int i = 0; keys[i]; ++i) {
        if (i == 10) puts("  ------------------------------------------");
        tone(i < 10 ? CYAN : GOLD);
        printf("   [%c]  ", keys[i]);
        tone(NORMAL);
        puts(labels[i]);
    }
    puts("  ------------------------------------------");
    char line[LINE];
    while (prompt("Choose > ", line)) {
        if (*line && !line[1]) {
            const char *key = strchr(keys, toupper((unsigned char)*line));
            if (key) return *key;
        }
        puts("  Choose 0-9, D, H, S or E.");
    }
    return 'E';
}

static int confirm(const char *label) {
    char line[LINE];
    return prompt(label, line) && (!strcmp(line, "y") || !strcmp(line, "Y"));
}

static void rules(void) {
    puts("Use different digits from 0 to 9. Zero can come first.\n"
         "Hit = right digit and position. Near Hit = right digit, wrong position.\n"
         "Example: secret 123, guess 132 gives 1 Hit and 2 Near Hits.");
}

static void displayGuess(const Game *game, int index) {
    Code guess = game->guesses[index];
    Result r = evaluate(game->secret, guess);
    printf("  #%d  %-6s  | ", game->attempts-game->count+index+1, guess.digits);
    tone(GREEN);
    printf("Hits: %d", r.hits);
    tone(GOLD);
    printf("   Near Hits: %d\n", r.nearHits);
    tone(NORMAL);
}

static void finish(Game *g, const char *name, int won) {
    Stats before;
    int known = playerStats(&before);
    int score = g->attempts + 2*g->hints;
    tone(won ? GREEN : GOLD);
    puts("\n  +----------------------------------------+");
    animate(won ? "  |           CODE CRACKED!                |"
                : "  |           CHALLENGE OVER               |");
    puts("  +----------------------------------------+");
    tone(NORMAL);
    printf("  %s  /  %s  /  %s\n", name, levels[g->size-3],
           g->limit ? "Challenge" : "Classic");
    if (won) printf("  Solved %s in %d attempt%s. Score: %d\n", g->secret.digits,
                    g->attempts, g->attempts == 1 ? "" : "s", score);
    else printf("  Out of guesses. Code: %s  Attempts: %d\n", g->secret.digits, g->attempts);
    printf("  Time: %02d:%02d    Hints: %d (+%d)\n", g->seconds/60,
           g->seconds%60, g->hints, g->hints*2);
    if (known) {
        int best = before.best[g->size-3];
        if (won && (!best || score < best)) {
            tone(GREEN);
            printf("  Personal best: %d  NEW RECORD!\n", score);
            tone(NORMAL);
        } else if (best) printf("  Personal best: %d\n", best);
        else puts("  Personal best: --");
        if (g->limit) printf("  Challenge streak: %llu\n", won ? before.streak+1 : 0ULL);
    }
    puts("  +----------------------------------------+");
    recordResult(g, name, won);
}

static int play(Game *g, const char *name, int duel) {
    tone(CYAN);
    printf("\n%s  /  %s  /  %d digits  /  %s\n", duel ? "DUEL" : g->limit ? "CHALLENGE" : "CLASSIC", levels[g->size-3], g->size, name);
    tone(NORMAL);
    puts("h = history    ? = rules    q = return");
    if (!duel) puts("i = reveal next digit (+2 score)    Lower scores win. Autosave on.");
    if (g->count) displayGuess(g, g->count-1);
    char line[LINE];
    time_t start = time(NULL);
    int dirty = 0;
    for (;;) {
        if (g->hints) printf("Known prefix: %.*s\n", g->hints, g->secret.digits);
        if (g->limit) printf("%d guesses left  |  ", g->limit-g->attempts);
        printf("%d:%02d  |  ", g->seconds/60, g->seconds%60);
        int input = prompt("Guess > ", line);
        time_t now = time(NULL);
        double elapsed = difftime(now, start);
        if (elapsed > 0 && elapsed <= INT_MAX-g->seconds) g->seconds += (int)elapsed;
        start = now;
        if (!input || !strcmp(line, "q")) {
            if (!duel && !save(g)) {
                puts("Save failed.");
                if (dirty && input && !confirm("Leave anyway? [y/N] ")) continue;
            }
            return 0;
        }
        if (!strcmp(line, "?")) { rules(); continue; }
        if (!strcmp(line, "h")) {
            puts("  TRY CODE     | FEEDBACK");
            if (!g->count) puts("No guesses yet.");
            for (int i = 0; i < g->count; ++i) displayGuess(g, i);
            continue;
        }
        if (!duel && !strcmp(line, "i")) {
            if (g->hints == g->size-1) { puts("No more hints."); continue; }
            g->hints++;
        } else {
            if (!validCode(line, g->size)) {
                printf("Enter exactly %d unique digits (0-9).\n", g->size);
                continue;
            }
            int i = 0;
            while (i < g->count && strcmp(line, g->guesses[i].digits)) i++;
            if (i < g->count) {
                puts("Already tried. No attempt charged.");
                displayGuess(g, i);
                continue;
            }
            if (g->attempts >= INT_MAX-10) { puts("Attempt limit reached."); return 0; }
            Code guess = {{0}};
            strcpy(guess.digits, line);
            remember(g, guess);
            g->attempts++;
            displayGuess(g, g->count-1);
            int won = !strcmp(line, g->secret.digits);
            if (won || g->attempts == g->limit) {
                if (duel) animate("[ * * * ]  UNLOCKED");
                if (duel) printf("Code cracked in %d guesses, %d seconds!\n", g->attempts, g->seconds);
                else finish(g, name, won);
                return 1;
            }
        }
        if (!duel) {
            dirty = !save(g);
            if (dirty) puts("Warning: autosave failed.");
        }
    }
}

static int difficulty(void) {
    int level = menu("\n1  Easy (3 digits)\n2  Medium (4 digits)\n3  Hard (5 digits)\n4  Expert (6 digits)\n5  Back", '5');
    return level && level < 5 ? level+2 : 0;
}

static void solo(Game g, const char *name, int fresh) {
    for (;;) {
        if (fresh && !save(&g)) { puts("Cannot save. Check permissions and temporary file."); return; }
        if (!play(&g, name, 0) || !confirm("Play again? [y/N] ")) return;
        Game next = {0};
        next.limit = g.limit;
        next.size = g.size;
        next.secret = generate(g.size);
        g = next;
        fresh = 1;
    }
}

static void newGame(const char *name, int limit) {
    Game g = {0};
    g.size = difficulty();
    if (!g.size) return;
    int status = slotStatus();
    if (status < 0 || (status && !confirm("Replace your saved game? [y/N] "))) return;
    g.limit = limit;
    g.secret = generate(g.size);
    solo(g, name, 1);
}

static void resume(const char *name) {
    Game g;
    if (load(&g)) solo(g, name, 0);
}

static void duel(const char *name) {
    int size = difficulty();
    if (!size) return;
    for (;;) {
        Game g = {0};
        g.size = size;
        char line[LINE];
        printf("Setter: enter %d unique digits. No save or ranking.\n", size);
        int hidden = hideInput();
        if (hidden < 0) { puts("Cannot hide code."); return; }
        int ok = prompt("Secret > ", line);
        if (hidden) restoreInput();
        puts("");
        if (!ok || !strcmp(line, "q")) return;
        if (!validCode(line, size)) { puts("Invalid code. Try again."); continue; }
        strcpy(g.secret.digits, line);
        puts("Pass the keyboard to the guesser.");
        if (!play(&g, name, 1) || !confirm("Play again? [y/N] ")) return;
    }
}

static void computer(void) {
    static Code pool[MAX_CODES];
    int size = difficulty();
    if (!size) return;
    do {
        printf("Think of %d unique digits. Enter hits and near hits, e.g. 1 2, or q.\n", size);
        int count = candidates(pool, size);
        for (int turn = 1; ; ++turn) {
            Code guess = turn == 1 ? pool[0] : chooseGuess(pool, count);
            printf("#%d  %s  (%d possibilities)\n", turn, guess.digits, count);
            for (;;) {
                char line[LINE];
                if (!prompt("Hits NearHits > ", line) || !strcmp(line, "q")) return;
                Result r;
                if (number(strtok(line, " "), 0, size, &r.hits) &&
                    number(strtok(NULL, " "), 0, size, &r.nearHits) && !strtok(NULL, " ")) {
                    int left = narrow(pool, count, guess, r);
                    if (left) { count = left; break; }
                }
                puts("Inconsistent feedback. Check both counts.");
            }
            if (!strcmp(pool[0].digits, guess.digits)) {
                animate("[ * * * ]  SOLVED");
                printf("Solved %s in %d guesses!\n", guess.digits, turn);
                break;
            }
        }
    } while (confirm("Play again? [y/N] "));
}

static int colors = 1, motion = 1;

static void settings(void) {
    for (;;) {
        printf("\n  DISPLAY  /  All players\n  1  Colors      [%s]\n  2  Animation   [%s]\n",
               colors ? "on" : "off", motion ? "on" : "off");
        if (getenv("NO_COLOR") || getenv("NO_ANIMATION"))
            puts("  Environment overrides take priority.");
        int choice = menu("  3  Back", '3');
        if (!choice || choice == 3) return;
        if (choice == 1) colors = !colors;
        else motion = !motion;
        configureDisplay(colors, motion);
        saveDisplay(colors, motion);
    }
}

static int secretInput(const char *label, char value[LINE]) {
    int hidden = hideInput();
    if (hidden < 0) { puts("Cannot hide input."); return 0; }
    int ok = prompt(label, value);
    if (hidden) restoreInput();
    puts("");
    return ok && *value;
}

static int switchPlayer(char name[LINE], int initial) {
    char next[LINE];
    for (;;) {
        tone(CYAN);
        puts("\n  ACCOUNT\n  ------------------------------------------");
        tone(NORMAL);
        int mode = menu(initial ?
            "  [1] Log In\n  [2] Create Account\n  [3] Local Player\n  [4] Exit" :
            "  [1] Log In\n  [2] Create Account\n  [3] Local Player\n  [4] Cancel", '4');
        if (!mode || mode == 4) return 0;
        if (mode != 3 && !configured()) {
            puts("Online accounts are not configured yet. Local Player works offline.");
            continue;
        }
        if (!prompt(mode == 3 ? "Local player name > " : "Username > ", next)) return 0;
        if (!*next && !initial) return 0;
        if (!validName(next)) { puts("Use 1-49 bytes without surrounding spaces."); continue; }
        if (mode != 3) {
            char pass[LINE] = {0}, repeat[LINE] = {0};
            int ok = secretInput("Password (8-72 bytes) > ", pass);
            if (ok && mode == 2) {
                ok = secretInput("Confirm password > ", repeat) && !strcmp(pass, repeat);
                if (!ok) puts("Passwords do not match.");
            }
            if (ok) ok = signIn(next, pass, mode == 2);
            clearSecret(pass, sizeof pass);
            clearSecret(repeat, sizeof repeat);
            if (!ok) continue;
            puts("Signed in. Cloud sync active.");
        }
        strcpy(name, next);
        selectPlayer(name);
        return 1;
    }
}

int main(void) {
    loadDisplay(&colors, &motion);
    configureDisplay(colors, motion);
    srand((unsigned)time(NULL));
    char name[LINE];
    if (!welcome() || !switchPlayer(name, 1)) return 0;
    for (;;) {
        switch (mainMenu(name)) {
        case 'S':
            if (!online()) { switchPlayer(name, 0); break; }
            /* An online account always requires reauthentication after switching. */
            signOut();
            if (!switchPlayer(name, 1)) return 0;
            break;
        case '5':
            signOut();
            if (!switchPlayer(name, 1)) return 0;
            break;
        case 'D': settings(); break;
        case '1': newGame(name, 0); break;
        case '2': resume(name); break;
        case '3': showScores(); break;
        case '4':
            if (confirm("Delete all leaderboard scores? Profiles stay. [y/N] ")) {
                resetScores();
            }
            break;
        case '6': rules(); break;
        case '7': newGame(name, 10); break;
        case '8': duel(name); break;
        case '9': computer(); break;
        case 'H': profile(name, 1); break;
        case '0': profile(name, 0); break;
        default: signOut(); puts("Goodbye!"); return 0;
        }
    }
}
