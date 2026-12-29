#include "../test/entity_test.h"

TEST(test_pottery_wheel_cleanup) {
    struct pottery_wheel_definition definition = {
        .position = {0.0f, 0.0f, 0.0f},
        .input = VARIABLE_DISCONNECTED,
        .output = VARIABLE_DISCONNECTED,
    };
    test_entity_cleanup(t, ENTITY_TYPE_pottery_wheel, &definition);
}
