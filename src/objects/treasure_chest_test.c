#include "../test/entity_test.h"

TEST(test_treasure_chest_cleanup) {
    struct treasure_chest_definition definition = {
        .position = {0.0f, 0.0f, 0.0f},
        .rotation = {1.0f, 0.0f},
        .item = VARIABLE_DISCONNECTED,
        .has_item = VARIABLE_DISCONNECTED,
    };
    test_entity_cleanup(t, ENTITY_TYPE_treasure_chest, &definition);
}
