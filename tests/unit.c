#include "../game.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

static Code pool[MAX_CODES];
static int solve(Code target, int size, int smart) {
    int count = candidates(pool, size);
    for (int turn = 1; turn <= 64; ++turn) {
        Code guess = smart && turn > 1 ? chooseGuess(pool, count) : pool[0];
        Result result = evaluate(target, guess);
        if (result.hits == size) return turn;
        int left = narrow(pool, count, guess, result);
        assert(left > 0 && left < count);
        count = left;
    }
    assert(0);
    return 0;
}

int main(void) {
    const int counts[] = {720, 5040, 30240, 151200};
    Code a = {"012345"}, b = {"021678"};
    Result r = evaluate(a, b);
    assert(r.hits == 1 && r.nearHits == 2);
    assert(!validCode("012340", 6) && !validCode("01234a", 6));
    Game g = {0};
    remember(&g, a);
    for (int i = 0; i < HISTORY; i++) remember(&g, b);
    assert(g.count == HISTORY && !strcmp(g.guesses[0].digits, b.digits));
    static Code targets[MAX_CODES];
    for (int size = 3; size <= MAX_DIGITS; size++) {
        int n = candidates(targets, size);
        assert(n == counts[size-3]);
        for (int i = 0; i < n; i++) {
            assert(validCode(targets[i].digits, size));
            assert(!i || strcmp(targets[i-1].digits, targets[i].digits) < 0);
        }
        int turns = 0, baseline = 0;
        clock_t ticks = 0;
        for (int i = 0; i < 32; i++) {
            Code target = targets[i*(n-1)/31];
            baseline += solve(target, size, 0);
            clock_t start = clock();
            turns += solve(target, size, 1);
            ticks += clock()-start;
        }
        printf("%d digits | first %.2f | sampled %.2f | %.2f ms/game\n",
               size, baseline/32., turns/32., 1000.*ticks/CLOCKS_PER_SEC/32.);
    }
    return 0;
}
