#include "../test/entity_test.h"

TEST(test_elevator_cleanup) {
    struct elevator_definition definition = {
        .position = {0.0f, 0.0f, 0.0f},
        .rotation = {1.0f, 0.0f},
        .target = {0.0f, 1.0f, 0.0f},
        .room_a = 0,
        .room_b = 1,
        .enabled = VARIABLE_DISCONNECTED,
    };
    test_entity_cleanup(t, ENTITY_TYPE_elevator, &definition);
}
