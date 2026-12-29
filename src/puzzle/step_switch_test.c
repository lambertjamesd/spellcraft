#include "../test/entity_test.h"

TEST(test_step_switch_cleanup) {
    struct step_switch_definition definition = {
        .position = {0.0f, 0.0f, 0.0f},
        .output = VARIABLE_DISCONNECTED,
    };
    test_entity_cleanup(t, ENTITY_TYPE_step_switch, &definition);
}
