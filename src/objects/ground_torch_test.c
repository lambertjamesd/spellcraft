#include "../test/entity_test.h"

TEST(test_ground_torch_cleanup) {
    struct ground_torch_definition definition = {
        .position = {0.0f, 0.0f, 0.0f},
        .rotation = {1.0f, 0.0f},
        .torch_type = GROUND_TORCH_FIRE,
        .lit_source = VARIABLE_DISCONNECTED,
    };
    test_entity_cleanup(t, ENTITY_TYPE_ground_torch, &definition);
}
