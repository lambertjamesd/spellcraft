#include "../test/entity_test.h"

TEST(test_crate_cleanup) {
    struct crate_definition definition = {
        .position = {0.0f, 0.0f, 0.0f},
        .rotation = {1.0f, 0.0f},
        .scale = 1.0f,
        .line_mesh = ENTITY_SPAWNER_UNLINKED,
    };
    test_entity_cleanup(t, ENTITY_TYPE_crate, &definition);
}
