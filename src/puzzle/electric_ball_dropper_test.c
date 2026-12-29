#include "../test/entity_test.h"

// spawns an electric ball right away since is_active is disconnected
TEST(test_electric_ball_dropper_cleanup) {
    struct electric_ball_dropper_definition definition = {
        .position = {0.0f, 0.0f, 0.0f},
        .is_active = VARIABLE_DISCONNECTED,
        .is_energized = true,
    };
    test_entity_cleanup(t, ENTITY_TYPE_electric_ball_dropper, &definition);
}
