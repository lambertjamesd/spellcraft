#include "../test/entity_test.h"

TEST(test_script_runner_cleanup) {
    struct script_runner_definition definition = {
        .position = {0.0f, 0.0f, 0.0f},
        .target = "rom:/scripts/test/fn_call_test.script",
        .loop = false,
    };
    test_entity_cleanup(t, ENTITY_TYPE_script_runner, &definition);
}
