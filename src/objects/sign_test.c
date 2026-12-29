#include "../test/entity_test.h"

TEST(test_sign_cleanup) {
    struct sign_definition definition = {
        .position = {0.0f, 0.0f, 0.0f},
        .rotation = {1.0f, 0.0f},
        .sign_type = SIGN_TYPE_WOOD,
        .message = "rom:/scripts/fire_trails/entrance_sign.script",
    };
    test_entity_cleanup(t, ENTITY_TYPE_sign, &definition);
}
