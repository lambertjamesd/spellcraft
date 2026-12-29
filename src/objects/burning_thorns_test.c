#include "../test/entity_test.h"

TEST(test_burning_thorns_cleanup) {
    struct burning_thorns_definition definition = {
        .position = {0.0f, 0.0f, 0.0f},
        .rotation = {1.0f, 0.0f},
        .scale = 1.0f,
        .mesh = "rom:/meshes/objects/burning_thorns.tmesh",
        .is_green = VARIABLE_DISCONNECTED,
    };
    test_entity_cleanup(t, ENTITY_TYPE_burning_thorns, &definition);
}
