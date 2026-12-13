#include <assert.h>
#include <stdio.h>
#include "policy.h"

/* Mirrors the ScoreSnap struct in native/module.c. */
typedef struct {
    int combo;
    int max_combo;
    uint8_t is_ap;
    uint8_t is_fc;
    int early;
    int late;
} ScoreSnap;

static void test_guard_apply(void) {
    /* Off: never changes */
    assert(guard_apply(0, 900000, 100, 50, 25, 10, 0, 0, 0, 3) == 3);
    assert(guard_apply(0, 900000, 100, 50, 25, 10, 0, 0, 0, 1) == 1);

    /* AP (1): anything non-Perfect -> Perfect (0) */
    assert(guard_apply(1, 0, 100, 50, 25, 10, 0, 0, 0, 1) == 0);
    assert(guard_apply(1, 0, 100, 50, 25, 10, 0, 0, 0, 2) == 0);
    assert(guard_apply(1, 0, 100, 50, 25, 10, 0, 0, 0, 3) == 0);
    assert(guard_apply(1, 0, 100, 50, 25, 10, 0, 0, 0, 0) == 0);

    /* FC (2): Bad/Miss -> Good (1); Good stays Good (1) */
    assert(guard_apply(2, 0, 100, 50, 25, 10, 0, 0, 0, 1) == 1);
    assert(guard_apply(2, 0, 100, 50, 25, 10, 0, 0, 0, 2) == 1);
    assert(guard_apply(2, 0, 100, 50, 25, 10, 0, 0, 0, 3) == 1);

    /* Score floor (3): the floor is an absolute final score.
     * With N = 100 and a full combo the run needs
     *   585000 + 315000 * p / 100 + 100000 * 100 / 100 >= floor
     * so a floor of 685000 is already carried by an all-Good run (685000),
     * while 900000 needs 100 Perfect notes. */
    /* 90 Perfect out of 100: 900000 needs 100 Perfects -> a Good is promoted. */
    assert(guard_apply(3, 900000, 100, 90, 90, 0, 0, 0, 0, 1) == 0);
    assert(guard_apply(3, 900000, 100, 90, 90, 0, 0, 0, 0, 3) == 0);
    /* 685000 is carried by an all-Good run -> Good is enough. */
    assert(guard_apply(3, 685000, 100, 90, 90, 0, 0, 0, 0, 3) == 1);
    assert(guard_apply(3, 685000, 100, 90, 90, 0, 0, 0, 0, 1) == 1);
}

static void test_score_promotion_consistency(void) {
    /* Case 1: AP rescues a Good -> Perfect: keeps the gold line, undoes early/late */
    int p = 50, g = 1, b = 0, m = 0, combo = 51, maxc = 51, early = 1, late = 0;
    uint8_t ap = 0, fc = 1; /* Game cleared is_ap=0 and bumped early=1 on Good */
    assert(apply_score_promotion(1, 0, 100, 1, &p, &g, &b, &m, &combo, &maxc, &ap, &fc, &early, &late,
                                 50, 51, 0, 1, 0, 0));
    assert(p == 51 && g == 0 && b == 0 && m == 0);
    assert(combo == 51 && maxc == 51);
    assert(ap == 1 && fc == 1);
    assert(early == 0 && late == 0);

    /* Case 2: AP rescues a Miss -> Perfect: restores combo, grows maxCombo, keeps gold+blue lines */
    p = 51; g = 0; b = 0; m = 1; combo = 0; maxc = 51; ap = 0; fc = 0; early = 0; late = 0;
    assert(apply_score_promotion(1, 0, 100, 3, &p, &g, &b, &m, &combo, &maxc, &ap, &fc, &early, &late,
                                 51, 51, 0, 1, 0, 0));
    assert(p == 52 && g == 0 && b == 0 && m == 0);
    assert(combo == 52 && maxc == 52);
    assert(ap == 1 && fc == 1);

    /* Case 3: FC rescues a Bad -> Good: restores combo and the blue line,
     * does NOT restore the gold line */
    p = 50; g = 0; b = 1; m = 0; combo = 0; maxc = 50; ap = 0; fc = 0; early = 0; late = 0;
    assert(apply_score_promotion(2, 0, 100, 2, &p, &g, &b, &m, &combo, &maxc, &ap, &fc, &early, &late,
                                 50, 50, 0, 1, 0, 0));
    assert(p == 50 && g == 1 && b == 0 && m == 0);
    assert(combo == 51 && maxc == 51);
    assert(ap == 0 && fc == 1);

    /* Case 4: FC does not promote Good and does not touch any counter */
    p = 50; g = 2; b = 0; m = 0; combo = 52; maxc = 52; ap = 0; fc = 1; early = 0; late = 0;
    assert(!apply_score_promotion(2, 0, 100, 1, &p, &g, &b, &m, &combo, &maxc, &ap, &fc, &early, &late,
                                  51, 52, 0, 1, 0, 0));
    assert(p == 50 && g == 2);
    assert(combo == 52 && maxc == 52 && fc == 1);
}

static void test_force_symbol(void) {
    int p = 10, g = 2, b = 1, m = 1;
    force_symbol(1, &p, &g, &b, &m);
    assert(p == 14 && g == 0 && b == 0 && m == 0);

    p = 10; g = 2; b = 1; m = 1;
    force_symbol(2, &p, &g, &b, &m);
    assert(p == 10 && g == 2 && b == 0 && m == 0);
}

/* The score floor must actually reach the configured target. */
static void test_score_floor_reaches_target(void) {
    int p = 0, g = 0, b = 0, m = 0, combo = 0, maxc = 0, early = 0, late = 0;
    uint8_t ap = 0, fc = 0;
    const int total = 100;
    const int floor = 900000;
    /* 100 misses: every note has to be rescued so the run reaches the floor. */
    for (int i = 0; i < total; i++) {
        int prev_combo = combo, prev_max = maxc;
        m++; combo = 0;
        apply_score_promotion(3, floor, total, 3, &p, &g, &b, &m, &combo, &maxc, &ap, &fc,
                              &early, &late, prev_combo, prev_max, 0, 0, 0, 0);
    }
    long long score = policy_score(p, g, maxc, total);
    printf("  100 misses rescued -> P=%d G=%d B=%d M=%d maxCombo=%d score=%lld (floor %d)\n",
           p, g, b, m, maxc, score, floor);
    assert(b == 0 && m == 0);
    assert(score >= floor);
}

int main(void) {
    test_guard_apply();
    test_score_promotion_consistency();
    test_force_symbol();
    test_score_floor_reaches_target();
    printf("POLICY + PROMOTION TESTS PASSED\n");
    return 0;
}
