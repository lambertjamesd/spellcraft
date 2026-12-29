#include "../test/entity_test.h"

TEST(test_trigger_cube_cleanup) {
    struct trigger_cube_definition definition = {
        .position = {0.0f, 0.0f, 0.0f},
        .rotation = {1.0f, 0.0f},
        .scale = {1.0f, 1.0f, 1.0f},
    };
    test_entity_cleanup(t, ENTITY_TYPE_trigger_cube, &definition);
}
