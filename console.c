#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif
#include <time.h>
#include <string.h>
#include "console.h"
#include <stdio.h>
#include <stdlib.h>
static int useColor = 1, useMotion = 1;
void configureDisplay(int colors, int motion) {
    useColor = colors;
    useMotion = motion;
}
#ifdef _WIN32
#include <windows.h>
static DWORD original;
int hideInput(void) {
    HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    if (!GetConsoleMode(input, &original)) return 0;
    return SetConsoleMode(input, original & ~(DWORD)ENABLE_ECHO_INPUT) ? 1 : -1;
}
void restoreInput(void) {
    SetConsoleMode(GetStdHandle(STD_INPUT_HANDLE), original);
}
void tone(enum Tone color) {
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_SCREEN_BUFFER_INFO info;
    static WORD normal;
    static const WORD colors[] = {0, 10, 14, 11};
    if (!useColor || getenv("NO_COLOR") || !GetConsoleScreenBufferInfo(out, &info)) return;
    if (!normal) normal = info.wAttributes;
    SetConsoleTextAttribute(out, color ? colors[color] : normal);
}
#else
#include <termios.h>
#include <unistd.h>
static struct termios original;
int hideInput(void) {
    if (!isatty(STDIN_FILENO)) return 0;
    if (tcgetattr(STDIN_FILENO, &original)) return -1;
    struct termios hidden = original;
    hidden.c_lflag &= ~(tcflag_t)ECHO;
    return tcsetattr(STDIN_FILENO, TCSANOW, &hidden) ? -1 : 1;
}
void restoreInput(void) {
    tcsetattr(STDIN_FILENO, TCSANOW, &original);
}
void tone(enum Tone color) {
    static const char *const colors[] = {"\033[0m","\033[92m","\033[93m","\033[96m"};
    if (useColor && !getenv("NO_COLOR") && isatty(STDOUT_FILENO)) fputs(colors[color], stdout);
}
#endif

void animate(const char *text) {
#ifdef _WIN32
    DWORD mode;
    int interactive = GetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), &mode);
#else
    int interactive = isatty(STDOUT_FILENO);
#endif
    if (!useMotion || !interactive || getenv("NO_ANIMATION")) {
        puts(text);
        return;
    }
    while (*text) {
        putchar(*text++);
        fflush(stdout);
#ifdef _WIN32
        if (*text && *text == '\n') Sleep(40);
        else if (strchr("*x", text[-1])) Sleep(35);
#else
        struct timespec delay = {0, 4000000};
        nanosleep(&delay, NULL);
#endif
    }
    putchar('\n');
}
