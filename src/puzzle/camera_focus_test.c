#include "../test/entity_test.h"

TEST(test_camera_focus_cleanup) {
    struct camera_focus_definition definition = {
        .position = {0.0f, 0.0f, 0.0f},
        .rotation = {0.0f, 0.0f, 0.0f, 1.0f},
        .fov = 70.0f,
        .input = VARIABLE_DISCONNECTED,
        .output = VARIABLE_DISCONNECTED,
    };
    test_entity_cleanup(t, ENTITY_TYPE_camera_focus, &definition);
}
