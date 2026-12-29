#include "../test/entity_test.h"

TEST(test_bool_and_logic_cleanup) {
    struct bool_and_logic_definition definition = {
        .position = {0.0f, 0.0f, 0.0f},
        .output = VARIABLE_DISCONNECTED,
        .input_0 = VARIABLE_DISCONNECTED,
        .input_1 = VARIABLE_DISCONNECTED,
        .input_2 = VARIABLE_DISCONNECTED,
        .input_3 = VARIABLE_DISCONNECTED,
        .input_4 = VARIABLE_DISCONNECTED,
        .input_5 = VARIABLE_DISCONNECTED,
        .input_6 = VARIABLE_DISCONNECTED,
    };
    test_entity_cleanup(t, ENTITY_TYPE_bool_and_logic, &definition);
}
