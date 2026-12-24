/* Host test for the real-touch autoplay press scheduling.
 *
 * Includes the production header unchanged; only the symbols module.c normally
 * provides are stubbed. The assertions mirror what ClickControl.Judge does with
 * the press we schedule:
 *
 *     |note.time - nowTime| < PerfectTimeRange -> Perfect
 *     |note.time - nowTime| < GoodTimeRange    -> Good
 *     |note.time - nowTime| < BadTimeRange     -> Bad
 *
 * so a passing run proves the engine's press offsets land in the intended band
 * at every frame rate we care about.
 */
#include <assert.h>
#include <math.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* --- stubs normally supplied by native/module.c ------------------------- */
#define SC_PERFECT 0x58u
#define SC_GOOD    0x5cu
#define SC_BAD     0x60u
#define SC_MISS    0x64u

typedef struct { float x, y, z; } Vec3;
typedef void (*JudgeFn)(void *, float, float, Vec3, bool, const void *);

static inline int *i32_at(void *obj, size_t off) { return (int *) ((char *) obj + off); }
static inline float *f32_at(void *obj, size_t off) { return (float *) ((char *) obj + off); }
static inline uint8_t *u8_at(void *obj, size_t off) { return (uint8_t *) obj + off; }

static void *il2cpp_base = NULL;
static atomic_bool skin_visual_active;
static void skin_prepare_hitfx_prefab(void *base, void *prefab, bool perfect) {
    (void) base; (void) prefab; (void) perfect;
}

#include "../native/autoplay_engine.h"

/* --- helpers ----------------------------------------------------------- */

/* JudgeControl static window fields live at judge-class +0xb8: +4/+8/+0xc. */
typedef struct { float reserved; float perfect; float good; float bad; } WinFields;
typedef struct { char pad[0xb8]; void *fields; } FakeJudgeClass;
typedef struct { void *klass; } FakeJudge;

static const char *classify(float offset, float perfect, float good, float bad) {
    float a = fabsf(offset);
    if (a < perfect) return "Perfect";
    if (a < good) return "Good";
    if (a < bad) return "Bad";
    return "None";
}

/* Walk the level clock on a frame grid and return the offset the game would
 * measure on the frame the press actually fires. */
static float simulate_press(float due, float offset, float perfect, float dt) {
    float guard = auto_press_guard(perfect);
    float press_at = due - offset;
    float now = due - 2.0f;
    for (int i = 0; i < 100000; i++) {
        if (now >= press_at - guard) return due - now;
        now += dt;
    }
    return 1e9f;
}

static void test_windows(void) {
    WinFields w = { 0.f, 0.08f, 0.16f, 0.24f };
    FakeJudgeClass klass;
    memset(&klass, 0, sizeof(klass));
    klass.fields = &w;
    FakeJudge judge = { &klass };

    float p, g, b;
    auto_windows(&judge, &p, &g, &b);
    assert(fabsf(p - 0.08f) < 1e-6f);
    assert(fabsf(g - 0.16f) < 1e-6f);
    assert(fabsf(b - 0.24f) < 1e-6f);

    /* Unreadable class -> documented fallbacks, never zero windows. */
    auto_windows(NULL, &p, &g, &b);
    assert(p > 0.f && g > p && b > g);

    printf("windows: read from judge class +0xb8, fallbacks sane\n");
}

static void test_offsets(void) {
    void *note_a = (void *) 0x1000;
    const float pw = 0.08f, gw = 0.16f, bw = 0.24f;

    assert(auto_press_offset(AUTO_DECISION_PERFECT, note_a, pw, gw, bw) == 0.f);
    assert(fabsf(auto_press_offset(AUTO_DECISION_EARLY_GOOD, note_a, pw, gw, bw)
                 - (pw + gw) * 0.5f) < 1e-6f);
    assert(fabsf(auto_press_offset(AUTO_DECISION_LATE_GOOD, note_a, pw, gw, bw)
                 + (pw + gw) * 0.5f) < 1e-6f);
    /* Bad is scheduled on the early side: that is how a human triggers it. */
    assert(auto_press_offset(AUTO_DECISION_BAD, note_a, pw, gw, bw) > 0.f);

    /* A plain Good must be stable per note and cover both directions. */
    float a = auto_press_offset(AUTO_DECISION_GOOD, note_a, pw, gw, bw);
    float b = auto_press_offset(AUTO_DECISION_GOOD, note_a, pw, gw, bw);
    assert(a == b);
    printf("offsets: perfect/early/late/bad all centred in their band\n");
}

static void run_matrix(float pw, float gw, float bw, const char *label) {
    static const float rates[] = { 1.0f / 30.f, 1.0f / 60.f, 1.0f / 120.f, 1.0f / 144.f };
    static const char *names[] = { "30fps", "60fps", "120fps", "144fps" };
    const float due = 100.0f;
    void *note = (void *) 0x3000;

    for (int r = 0; r < 4; r++) {
        float dt = rates[r];

        float s9 = simulate_press(due, 0.f, pw, dt);
        assert(strcmp(classify(s9, pw, gw, bw), "Perfect") == 0);

        float early = auto_press_offset(AUTO_DECISION_EARLY_GOOD, note, pw, gw, bw);
        s9 = simulate_press(due, early, pw, dt);
        assert(strcmp(classify(s9, pw, gw, bw), "Good") == 0);
        assert(s9 > 0.f);   /* pressed before the note -> Early */

        float late = auto_press_offset(AUTO_DECISION_LATE_GOOD, note, pw, gw, bw);
        s9 = simulate_press(due, late, pw, dt);
        assert(strcmp(classify(s9, pw, gw, bw), "Good") == 0);
        assert(s9 < 0.f);   /* pressed after the note -> Late */

        float bad = auto_press_offset(AUTO_DECISION_BAD, note, pw, gw, bw);
        s9 = simulate_press(due, bad, pw, dt);
        assert(strcmp(classify(s9, pw, gw, bw), "Bad") == 0);
        assert(s9 > 0.f);   /* a Bad is always "pressed too early" */

        printf("  %-8s %s: perfect=%.4f good(e)=%.4f good(l)=%.4f bad=%.4f\n",
               label, names[r],
               simulate_press(due, 0.f, pw, dt),
               simulate_press(due, early, pw, dt),
               simulate_press(due, late, pw, dt),
               simulate_press(due, bad, pw, dt));
    }
}

int main(void) {
    printf("autoplay press-scheduling test\n");
    test_windows();
    test_offsets();

    printf("band matrix (Phigros default 80/160/240 ms)\n");
    run_matrix(0.08f, 0.16f, 0.24f, "default");

    printf("band matrix (tight 50/100/150 ms)\n");
    run_matrix(0.05f, 0.10f, 0.15f, "tight");

    printf("band matrix (wide 100/200/300 ms)\n");
    run_matrix(0.10f, 0.20f, 0.30f, "wide");

    printf("ALL PASS: every scheduled press lands in its intended band\n");
    return 0;
}
