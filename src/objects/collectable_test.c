#include "../test/entity_test.h"

TEST(test_collectable_cleanup) {
    struct collectable_definition definition = {
        .position = {0.0f, 0.0f, 0.0f},
        .rotation = {1.0f, 0.0f},
        .collectable_type = COLLECTABLE_TYPE_HEALTH,
        .has_item = VARIABLE_DISCONNECTED,
    };
    test_entity_cleanup(t, ENTITY_TYPE_collectable, &definition);
}
