#include "../test/entity_test.h"

TEST(test_pulley_gate_cleanup) {
    struct pulley_gate_definition definition = {
        .position = {0.0f, 0.0f, 0.0f},
        .rotation = {1.0f, 0.0f},
        .harness_position = {2.0f, 0.0f, 0.0f},
        .output = VARIABLE_DISCONNECTED,
    };
    test_entity_cleanup(t, ENTITY_TYPE_pulley_gate, &definition);
}
