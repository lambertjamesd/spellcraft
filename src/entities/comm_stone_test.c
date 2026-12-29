#include "../test/entity_test.h"

TEST(test_comm_stone_cleanup) {
    struct comm_stone_definition definition = {
        .position = {0.0f, 0.0f, 0.0f},
    };
    test_entity_cleanup(t, ENTITY_TYPE_comm_stone, &definition);
}
