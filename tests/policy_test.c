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

static uint32_t test_rng(uint32_t *state) {
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x % 10000u;
}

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

    /* Score floor (3):
     *   - Low floor (200k) with huge headroom must NOT rescue Bad/Miss to Good!
     *   - High floor (900k) that cannot be reached if keeping the incoming note
     *     MUST hard-rescue. */
    assert(guard_apply_ex(3, 200000, 1000, 10, 10, 10, 0, 0, 1, 3, 0) == 3);
    assert(guard_apply_ex(3, 200000, 1000, 10, 10, 10, 0, 1, 0, 2, 0) == 2);
    assert(guard_apply_ex(3, 200000, 1000, 10, 10, 10, 1, 0, 0, 1, 0) == 1);

    /* Hard rescue when keeping note drops max achievable score below 900k:
     * 100 notes, 90P + 1G (remaining=9, combo=91 -> max=996850 >= 900k): leave Good alone. */
    assert(guard_apply_ex(3, 900000, 100, 90, 90, 90, 1, 0, 0, 1, 0) == 1);
    /* 100 notes, 90P + 1M (remaining=9, max_combo=90 -> max=981000 >= 900k): outside soft zone, leave Miss alone. */
    assert(guard_apply_ex(3, 900000, 100, 90, 90, 90, 0, 0, 1, 3, 0) == 3);
    /* 100 notes, 89P + 11M (remaining=0, max=801000 < 900k): hard-rescue to Perfect. */
    assert(guard_apply_ex(3, 900000, 100, 89, 89, 89, 0, 0, 11, 3, 9999) == 0);
    /* 100 notes, 50P + 1M mid-chart (prev_combo=50, remaining=49 -> best_combo_keep=50 ->
     * max_keep = 900000*99/100 + 50000 = 941000 < 960000): hard-rescue!
     * Rescuing Miss -> Good keeps combo=51 -> max_good=996850 >= 960000 -> choose Good (1). */
    assert(guard_apply_ex(3, 960000, 100, 50, 50, 50, 0, 0, 1, 3, 9999) == 1);
}

static void test_score_promotion_consistency(void) {
    /* Case 1: AP rescues a Good -> Perfect: keeps the gold line, undoes early/late */
    int p = 50, g = 1, b = 0, m = 0, combo = 51, maxc = 51, early = 1, late = 0;
    uint8_t ap = 0, fc = 1;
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

    p = 10; g = 2; b = 1, m = 1;
    force_symbol(2, &p, &g, &b, &m);
    assert(p == 10 && g == 2 && b == 0 && m == 0);
}

static void test_soft_ramp_monotonic(void) {
    /* For floor = 200000, soft zone is 200000..400000 (width 200000). */
    assert(policy_soft_zone(200000) == 200000);
    assert(policy_soft_rescue_bps(200000, 300000) == 0);
    assert(policy_soft_rescue_bps(200000, 200000) == 0);
    int r1 = policy_soft_rescue_bps(200000, 150000); /* 25% into zone -> 6.25% */
    int r2 = policy_soft_rescue_bps(200000, 100000); /* 50% into zone -> 25% */
    int r3 = policy_soft_rescue_bps(200000, 50000);  /* 75% into zone -> 56.25% */
    int r4 = policy_soft_rescue_bps(200000, 10000);  /* 95% into zone -> 90.25% */
    int r5 = policy_soft_rescue_bps(200000, -1);     /* below floor   -> 100% */
    printf("  soft ramp @200k: slack150k=%d.%02d%% slack100k=%d.%02d%% slack50k=%d.%02d%% slack10k=%d.%02d%% <0=%d.%02d%%\n",
           r1/100, r1%100, r2/100, r2%100, r3/100, r3%100, r4/100, r4%100, r5/100, r5%100);
    assert(r1 > 0 && r1 < r2 && r2 < r3 && r3 < r4 && r4 < r5 && r5 == 10000);
}

static void simulate_all_miss(int total, int floor) {
    int p = 0, g = 0, b = 0, m = 0, combo = 0, maxc = 0, early = 0, late = 0;
    uint8_t ap = 0, fc = 0;
    uint32_t rng = 0x12345678u;
    int rescues_q1 = 0, rescues_q2 = 0, rescues_q3 = 0, rescues_q4 = 0;
    for (int i = 0; i < total; i++) {
        int prev_combo = combo, prev_max = maxc;
        m++; combo = 0;
        bool rescued = apply_score_promotion_ex(
                3, floor, total, 3, &p, &g, &b, &m, &combo, &maxc, &ap, &fc,
                &early, &late, prev_combo, prev_max, 0, 0, 0, 0, test_rng(&rng));
        if (rescued) {
            if (i < total / 4) rescues_q1++;
            else if (i < total / 2) rescues_q2++;
            else if (i < (3 * total) / 4) rescues_q3++;
            else rescues_q4++;
        }
    }
    long long score = policy_score(p, g, maxc, total);
    printf("  all-miss N=%d floor=%d -> P=%d G=%d B=%d M=%d maxC=%d fc=%d score=%lld (q1=%d q2=%d q3=%d q4=%d)\n",
           total, floor, p, g, b, m, maxc, fc, score, rescues_q1, rescues_q2, rescues_q3, rescues_q4);
    assert(score >= floor);
    if (floor <= 200000) {
        /* Crucial regression check: a 200k floor must NOT produce FC or a V rank! */
        assert(fc == 0);
        assert(m > total / 2);
        assert(score < 400000);
        assert(rescues_q1 == 0 && rescues_q2 == 0);
        assert(rescues_q4 >= rescues_q3);
    }
}

static void test_normal_bad_play_with_low_floor(void) {
    /* Player hits ~450k naturally on a 1000-note chart with floor = 200k.
     * Guard should never turn it into FC or V. */
    int total = 1000, floor = 200000;
    int p = 0, g = 0, b = 0, m = 0, combo = 0, maxc = 0, early = 0, late = 0;
    uint8_t ap = 0, fc = 0;
    uint32_t rng = 0xabcdef01u;
    int rescued_cnt = 0;
    for (int i = 0; i < total; i++) {
        int prev_combo = combo, prev_max = maxc;
        int inc;
        if (i % 10 < 4) inc = 0;       /* 40% P */
        else if (i % 10 < 5) inc = 1;  /* 10% G */
        else inc = 3;                  /* 50% M */
        if (inc == 0) { p++; combo++; if (combo > maxc) maxc = combo; }
        else if (inc == 1) { g++; combo++; if (combo > maxc) maxc = combo; }
        else { m++; combo = 0; }
        if (inc != 0 && apply_score_promotion_ex(
                3, floor, total, inc, &p, &g, &b, &m, &combo, &maxc, &ap, &fc,
                &early, &late, prev_combo, prev_max, 0, 0, 0, 0, test_rng(&rng))) {
            rescued_cnt++;
        }
    }
    long long score = policy_score(p, g, maxc, total);
    printf("  40P/10G/50M floor=200k -> P=%d G=%d M=%d maxC=%d fc=%d score=%lld rescued=%d\n",
           p, g, b + m, maxc, fc, score, rescued_cnt);
    assert(fc == 0);
    assert(rescued_cnt == 0);
    assert(score >= floor && score < 550000);
}

int main(void) {
    test_guard_apply();
    test_score_promotion_consistency();
    test_force_symbol();
    test_soft_ramp_monotonic();
    simulate_all_miss(1000, 200000);
    simulate_all_miss(1000, 500000);
    simulate_all_miss(1000, 800000);
    simulate_all_miss(1000, 900000);
    simulate_all_miss(1000, 960000);
    simulate_all_miss(100, 900000);
    test_normal_bad_play_with_low_floor();
    printf("POLICY + PROMOTION TESTS PASSED\n");
    return 0;
}
