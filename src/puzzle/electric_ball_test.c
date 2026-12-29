#include "../test/entity_test.h"

TEST(test_electric_ball_cleanup) {
    struct electric_ball_definition definition = {
        .position = {0.0f, 0.0f, 0.0f},
        .is_energized = true,
    };
    test_entity_cleanup(t, ENTITY_TYPE_electric_ball, &definition);
}
