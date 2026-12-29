#include "../test/entity_test.h"

static struct boss_door_definition test_boss_door_definition(boolean_variable unlocked) {
    return (struct boss_door_definition){
        .position = {0.0f, 0.0f, 0.0f},
        .rotation = {1.0f, 0.0f},
        .room_a = 0,
        .room_b = 1,
        .unlocked = unlocked,
        .on_interact = "",
    };
}

TEST(test_boss_door_cleanup) {
    struct boss_door_definition definition = test_boss_door_definition(VARIABLE_DISCONNECTED);
    test_entity_cleanup(t, ENTITY_TYPE_boss_door, &definition);
}

// a locked door also loads a model and animations for the lock
TEST(test_boss_door_locked_cleanup) {
    test_use_scene_variables(t);

    // the first scene variable, which is false
    struct boss_door_definition definition = test_boss_door_definition(SCENE_VARIABLE_FLAG | 0);
    test_entity_cleanup(t, ENTITY_TYPE_boss_door, &definition);
}
