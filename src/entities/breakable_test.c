#include "../test/entity_test.h"

TEST(test_breakable_cleanup) {
    struct breakable_definition definition = {
        .position = {0.0f, 0.0f, 0.0f},
        .rotation = {1.0f, 0.0f},
        .breakable_type = BREAKABLE_FIRE_POT_MED,
    };
    test_entity_cleanup(t, ENTITY_TYPE_breakable, &definition);
}
