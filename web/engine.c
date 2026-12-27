#include "../game.h"
static Code pool[MAX_CODES], guess;
static int count;
static Code code(int value, int size) {
    Code c = {{0}};
    while (size) { c.digits[--size]='0'+value%10; value/=10; }
    return c;
}
int score(int a,int b,int size) {
    if (size<3 || size>6) return -1;
    Result r=evaluate(code(a,size),code(b,size));
    return r.hits*10+r.nearHits;
}
int start(int size) { return count=candidates(pool,size); }
int pick(void) {
    int n=0;
    if (!count) return -1;
    guess=chooseGuess(pool,count);
    for(int i=0;guess.digits[i];i++) n=n*10+guess.digits[i]-'0';
    return n;
}
int reduce(int hits,int near) {
    int n=narrow(pool,count,guess,(Result){hits,near});
    if(n) count=n;
    return n;
}
