#include "../test/entity_test.h"

TEST(test_rune_upgrade_cleanup) {
    struct rune_upgrade_definition definition = {
        .position = {0.0f, 0.0f, 0.0f},
        .rotation = {1.0f, 0.0f},
        .mesh = "rom:/meshes/objects/rune_upgrade/fire.tmesh",
        .rune_level = VARIABLE_DISCONNECTED,
        .has_item = VARIABLE_DISCONNECTED,
    };
    test_entity_cleanup(t, ENTITY_TYPE_rune_upgrade, &definition);
}
