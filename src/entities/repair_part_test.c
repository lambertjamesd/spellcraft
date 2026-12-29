#include "../test/entity_test.h"

TEST(test_repair_part_cleanup) {
    struct repair_part_definition definition = {
        .position = {0.0f, 0.0f, 0.0f},
        .rotation = {0.0f, 0.0f, 0.0f, 1.0f},
        .start_position = {1.0f, 0.0f, 0.0f},
        .start_rotation = {0.0f, 0.0f, 0.0f, 1.0f},
        .has_part = VARIABLE_DISCONNECTED,
        .depends_on = ENTITY_SPAWNER_UNLINKED,
        .mesh = "rom:/meshes/repair_part.tmesh",
    };
    test_entity_cleanup(t, ENTITY_TYPE_repair_part, &definition);
}
