#ifndef CONSOLE_H
#define CONSOLE_H
enum Tone { NORMAL, GREEN, GOLD, CYAN };
void tone(enum Tone color);
int hideInput(void);
void restoreInput(void);
void animate(const char *text);
void configureDisplay(int colors, int motion);
#endif
