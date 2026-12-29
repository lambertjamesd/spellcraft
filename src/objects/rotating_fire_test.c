#include "../test/entity_test.h"

TEST(test_rotating_fire_cleanup) {
    struct rotating_fire_definition definition = {
        .position = {0.0f, 0.0f, 0.0f},
        .rotation = {1.0f, 0.0f},
    };
    test_entity_cleanup(t, ENTITY_TYPE_rotating_fire, &definition);
}
