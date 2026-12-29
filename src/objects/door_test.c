#include "../test/entity_test.h"

#include "../cutscene/evaluation_context.h"

TEST(test_door_cleanup) {
    struct door_definition definition = {
        .position = {0.0f, 0.0f, 0.0f},
        .rotation = {1.0f, 0.0f},
        .room_a = 0,
        .room_b = 1,
        .unlocked = VARIABLE_DISCONNECTED,
        .key_lock_3 = VARIABLE_DISCONNECTED,
    };
    test_entity_cleanup(t, ENTITY_TYPE_door, &definition);
}

// a locked door also loads a model and animations for the lock
TEST(test_door_locked_cleanup) {
    test_use_scene_variables(t);
    struct door_definition definition = {
        .position = {0.0f, 0.0f, 0.0f},
        .rotation = {1.0f, 0.0f},
        .room_a = 0,
        .room_b = 1,
        .unlocked = SCENE_VARIABLE_FLAG | 0,
        .key_lock_3 = SCENE_VARIABLE_FLAG | (DATA_TYPE_S32 << 12) | 1,
    };
    test_entity_cleanup(t, ENTITY_TYPE_door, &definition);
}
