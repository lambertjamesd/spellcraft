#include "../test/entity_test.h"

TEST(test_pinwheel_cleanup) {
    struct pinwheel_definition definition = {
        .position = {0.0f, 0.0f, 0.0f},
        .rotation = {0.0f, 0.0f, 0.0f, 1.0f},
    };
    test_entity_cleanup(t, ENTITY_TYPE_pinwheel, &definition);
}
