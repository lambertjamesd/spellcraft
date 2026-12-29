#include "../test/entity_test.h"

#include "../cutscene/expression_evaluate.h"

TEST(test_electric_ball_grabber_cleanup) {
    struct electric_ball_grabber_definition definition = {
        .position = {0.0f, 0.0f, 0.0f},
        .rotation = {1.0f, 0.0f},
        .output = VARIABLE_DISCONNECTED,
    };
    test_entity_cleanup(t, ENTITY_TYPE_electric_ball_grabber, &definition);
}

// a grabber that is already on requests a ball to hold
TEST(test_electric_ball_grabber_active_cleanup) {
    test_use_scene_variables(t);
    expression_set_bool(SCENE_VARIABLE_FLAG | 0, true);
    struct electric_ball_grabber_definition definition = {
        .position = {0.0f, 0.0f, 0.0f},
        .rotation = {1.0f, 0.0f},
        .output = SCENE_VARIABLE_FLAG | 0,
    };
    test_entity_cleanup(t, ENTITY_TYPE_electric_ball_grabber, &definition);
}
