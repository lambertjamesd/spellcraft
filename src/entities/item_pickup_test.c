#include "../test/entity_test.h"

#include "../cutscene/expression_evaluate.h"

TEST(test_item_pickup_cleanup) {
    struct item_pickup_definition definition = {
        .position = {0.0f, 0.0f, 0.0f},
        .rotation = {1.0f, 0.0f},
        .has_item = VARIABLE_DISCONNECTED,
        .has_item_count = VARIABLE_DISCONNECTED,
        .mesh = "rom:/meshes/objects/pickups/lock_gem.tmesh",
    };
    test_entity_cleanup(t, ENTITY_TYPE_item_pickup, &definition);
}

// nothing is loaded if the player already has the item
TEST(test_item_pickup_taken_cleanup) {
    test_use_scene_variables(t);
    expression_set_bool(SCENE_VARIABLE_FLAG | 0, true);
    struct item_pickup_definition definition = {
        .position = {0.0f, 0.0f, 0.0f},
        .rotation = {1.0f, 0.0f},
        .has_item = SCENE_VARIABLE_FLAG | 0,
        .has_item_count = VARIABLE_DISCONNECTED,
        .mesh = "rom:/meshes/objects/pickups/lock_gem.tmesh",
    };
    test_entity_cleanup(t, ENTITY_TYPE_item_pickup, &definition);
}
