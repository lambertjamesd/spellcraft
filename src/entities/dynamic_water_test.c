#include "../test/entity_test.h"

TEST(test_dynamic_water_cleanup) {
    struct dynamic_water_definition definition = {
        .position = {0.0f, 0.0f, 0.0f},
        .mesh = "rom:/meshes/water/dynamic_water.tmesh",
        .mesh_lod1 = "rom:/meshes/water/dynamic_water.tmesh",
        .collider = {
            .type = COLLIDER_SHAPE_BOX,
            .half_size = {1.0f, 1.0f, 1.0f},
        },
        .other_level = {0.0f, 1.0f, 0.0f},
        .is_other_level = VARIABLE_DISCONNECTED,
    };
    test_entity_cleanup(t, ENTITY_TYPE_dynamic_water, &definition);
}
