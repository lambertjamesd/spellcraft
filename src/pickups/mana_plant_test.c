#include "../test/entity_test.h"

TEST(test_mana_plant_cleanup) {
    struct mana_plant_definition definition = {
        .position = {0.0f, 0.0f, 0.0f},
        .rotation = {1.0f, 0.0f},
    };
    test_entity_cleanup(t, ENTITY_TYPE_mana_plant, &definition);
}
