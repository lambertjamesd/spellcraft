#include "../test/entity_test.h"

#include <string.h>
#include "../scene/scene.h"

static void test_restore_current_scene(void* scene) {
    current_scene = scene;
}

TEST(test_repair_scene_cleanup) {
    // the repair scene disables the player in the current scene
    static struct scene scene;
    memset(&scene, 0, sizeof(scene));
    test_unload_scene();
    test_defer_call(t, test_restore_current_scene, current_scene);
    current_scene = &scene;

    struct repair_scene_definition definition = {
        .position = {0.0f, 0.0f, 0.0f},
        .rotation = {0.0f, 0.0f, 0.0f, 1.0f},
        .fov = 70.0f,
        .puzzle_complete = VARIABLE_DISCONNECTED,
        .exit_scene = "",
    };
    test_entity_cleanup(t, ENTITY_TYPE_repair_scene, &definition);
}
