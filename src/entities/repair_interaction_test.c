#include "../test/entity_test.h"

TEST(test_repair_interaction_cleanup) {
    struct repair_interaction_definition definition = {
        .position = {0.0f, 0.0f, 0.0f},
        .rotation = {1.0f, 0.0f},
        .is_repaired = VARIABLE_DISCONNECTED,
        .broken_mesh = "rom:/meshes/temples/fire_pot_broken.tmesh",
        .repaired_mesh = "rom:/meshes/temples/fire_pot_fixed.tmesh",
        .on_interact = "",
    };
    test_entity_cleanup(t, ENTITY_TYPE_repair_interaction, &definition);
}
