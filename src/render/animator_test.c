#include "../test/framework_test.h"

#include "animator.h"

#define TEST_TRIGGER_COUNT  3

// 10 frames at 10 fps so it lasts one second. The type isn't one
// the animator knows so nothing is played when they are run
static animation_trigger_t test_triggers[TEST_TRIGGER_COUNT] = {
    {.frame = 0, .type = 0xFFFF},
    {.frame = 5, .type = 0xFFFF},
    {.frame = 10, .type = 0xFFFF},
};

static animation_clip_t test_clip = {
    .frame_count = 10,
    .frames_per_second = 10,
    .trigger_count = TEST_TRIGGER_COUNT,
    .triggers = test_triggers,
};

TEST(test_animator_triggers) {
    animator_t animator;
    animator_init(&animator, NULL);
    animator_run_clip(&animator, &test_clip, 0.0f, false);
    test_eqi(t, 0, animator.last_trigger);

    animator_update(&animator, 0.25f);
    test_eqi(t, 1, animator.last_trigger);
    animator_update(&animator, 0.5f);
    test_eqi(t, 2, animator.last_trigger);
    animator_update(&animator, 0.5f);
    test_eqi(t, 3, animator.last_trigger);
    test_eqi(t, 1, animator.done);
}

TEST(test_animator_triggers_loop) {
    animator_t animator;
    animator_init(&animator, NULL);
    animator_run_clip(&animator, &test_clip, 0.75f, true);
    test_eqi(t, 2, animator.last_trigger);

    // loops back to 0.25
    animator_update(&animator, 0.5f);
    test_eqi(t, 1, animator.last_trigger);
    animator_update(&animator, 0.5f);
    test_eqi(t, 2, animator.last_trigger);
}

TEST(test_animator_triggers_start_at_end) {
    animator_t animator;
    animator_init(&animator, NULL);
    animator_run_clip(&animator, &test_clip, 1.0f, false);
    test_eqi(t, TEST_TRIGGER_COUNT, animator.last_trigger);
}
