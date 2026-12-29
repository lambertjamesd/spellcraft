#include "../test/entity_test.h"

TEST(test_fan_switch_cleanup) {
    struct fan_switch_definition definition = {
        .position = {0.0f, 0.0f, 0.0f},
        .rotation = {1.0f, 0.0f},
        .output = VARIABLE_DISCONNECTED,
    };
    test_entity_cleanup(t, ENTITY_TYPE_fan_switch, &definition);
}
