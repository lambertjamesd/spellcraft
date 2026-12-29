#include "../test/entity_test.h"

#include "../cutscene/expression_evaluate.h"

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

void test_boss_door_cleanup(struct test_context* t) {
    struct boss_door_definition definition = test_boss_door_definition(VARIABLE_DISCONNECTED);
    test_entity_cleanup(t, ENTITY_TYPE_boss_door, &definition);
}

static void test_restore_scene_variables(void* variables) {
    expression_set_scene_variables(variables);
}

// a locked door also loads a model and animations for the lock
void test_boss_door_locked_cleanup(struct test_context* t) {
    static uint32_t scene_variables[1];
    scene_variables[0] = 0;

    test_defer_call(t, test_restore_scene_variables, expression_get_scene_variables());
    expression_set_scene_variables(scene_variables);

    // the first scene variable, which is false
    struct boss_door_definition definition = test_boss_door_definition(SCENE_VARIABLE_FLAG | 0);
    test_entity_cleanup(t, ENTITY_TYPE_boss_door, &definition);
}
