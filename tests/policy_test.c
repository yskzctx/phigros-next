#include <assert.h>
#include <stdio.h>
#include "../native/policy.h"

static void test_guard_apply(void) {
    /* Off: never changes */
    assert(guard_apply(0, 900000, 10, 0, 0, 1, 3) == 3);
    assert(guard_apply(0, 900000, 10, 1, 0, 0, 1) == 1);

    /* AP (1): anything non-Perfect -> Perfect (0) */
    assert(guard_apply(1, 0, 10, 1, 0, 0, 1) == 0);
    assert(guard_apply(1, 0, 10, 0, 1, 0, 2) == 0);
    assert(guard_apply(1, 0, 10, 0, 0, 1, 3) == 0);
    assert(guard_apply(1, 0, 10, 0, 0, 0, 0) == 0);

    /* FC (2): Bad/Miss -> Good (1); Good stays Good (1) */
    assert(guard_apply(2, 0, 10, 1, 0, 0, 1) == 1);
    assert(guard_apply(2, 0, 10, 0, 1, 0, 2) == 1);
    assert(guard_apply(2, 0, 10, 0, 0, 1, 3) == 1);

    /* Score floor (3): rescue Bad/Miss -> Good only when running score < floor */
    assert(guard_apply(3, 900000, 9, 0, 0, 1, 3) == 3);  /* 9/10 = 900000 >= 900000 */
    assert(guard_apply(3, 900000, 8, 0, 0, 2, 3) == 1);  /* 8/10 = 800000 < 900000 */
    assert(guard_apply(3, 900000, 0, 1, 0, 0, 1) == 1);  /* Good is never promoted */
}

static void test_score_promotion_consistency(void) {
    /* Case 1: AP rescues a Good -> Perfect: keeps gold line, undoes early/late */
    int p = 50, g = 1, b = 0, m = 0, combo = 51, maxc = 51, early = 1, late = 0;
    uint8_t ap = 0, fc = 1; /* Game cleared is_ap=0 and bumped early=1 on Good */
    assert(apply_score_promotion(1, 0, 1, &p, &g, &b, &m, &combo, &maxc, &ap, &fc, &early, &late,
                                 50, 1, 1, 0, 0));
    assert(p == 51 && g == 0 && b == 0 && m == 0);
    assert(combo == 51 && maxc == 51);
    assert(ap == 1 && fc == 1);
    assert(early == 0 && late == 0);

    /* Case 2: AP rescues a Miss -> Perfect: restores combo, grows maxCombo, keeps gold+blue lines */
    p = 51; g = 0; b = 0; m = 1; combo = 0; maxc = 51; ap = 0; fc = 0; early = 0; late = 0;
    assert(apply_score_promotion(1, 0, 3, &p, &g, &b, &m, &combo, &maxc, &ap, &fc, &early, &late,
                                 51, 1, 1, 0, 0));
    assert(p == 52 && g == 0 && b == 0 && m == 0);
    assert(combo == 52 && maxc == 52);
    assert(ap == 1 && fc == 1);

    /* Case 3: FC rescues a Bad -> Good: restores combo and blue line, does NOT restore gold line */
    p = 50; g = 0; b = 1; m = 0; combo = 0; maxc = 50; ap = 0; fc = 0;
    assert(apply_score_promotion(2, 0, 2, &p, &g, &b, &m, &combo, &maxc, &ap, &fc, &early, &late,
                                 50, 1, 1, 0, 0));
    assert(p == 50 && g == 1 && b == 0 && m == 0);
    assert(combo == 51 && maxc == 51);
    assert(ap == 0 && fc == 1);

    /* Case 4: FC does not promote Good */
    p = 50; g = 2; b = 0; m = 0; combo = 52; maxc = 52; ap = 0; fc = 1;
    assert(!apply_score_promotion(2, 0, 1, &p, &g, &b, &m, &combo, &maxc, &ap, &fc, &early, &late,
                                  51, 0, 1, 1, 0));
    assert(p == 50 && g == 2);
}

static void test_force_symbol(void) {
    int p = 10, g = 2, b = 1, m = 1;
    force_symbol(1, &p, &g, &b, &m);
    assert(p == 14 && g == 0 && b == 0 && m == 0);

    p = 10; g = 2; b = 1; m = 1;
    force_symbol(2, &p, &g, &b, &m);
    assert(p == 10 && g == 2 && b == 0 && m == 0);
}

int main(void) {
    test_guard_apply();
    test_score_promotion_consistency();
    test_force_symbol();
    printf("POLICY + PROMOTION TESTS PASSED\n");
    return 0;
}
