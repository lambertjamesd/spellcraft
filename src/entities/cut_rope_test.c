#include "../test/entity_test.h"

TEST(test_cut_rope_cleanup) {
    struct cut_rope_definition definition = {
        .position = {0.0f, 0.0f, 0.0f},
        .connected_to = ENTITY_SPAWNER_UNLINKED,
    };
    test_entity_cleanup(t, ENTITY_TYPE_cut_rope, &definition);
}
