#include "../test/entity_test.h"

TEST(test_golem_enemy_cleanup) {
    struct golem_enemy_definition definition = {
        .position = {0.0f, 0.0f, 0.0f},
        .rotation = {1.0f, 0.0f},
        .activated = VARIABLE_DISCONNECTED,
    };
    test_entity_cleanup(t, ENTITY_TYPE_golem_enemy, &definition);
}
