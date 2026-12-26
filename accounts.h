#ifndef ACCOUNTS_H
#define ACCOUNTS_H
#include <stdio.h>
int signIn(const char *name, const char *password, int create);
void signOut(void);
int online(void);
int configured(void);
int cloudHasSave(void);
FILE *cloudRead(int history);
int cloudWrite(FILE *stream, int finished);
void clearSecret(void *memory, size_t length);
#endif
