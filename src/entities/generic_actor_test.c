#include "../test/entity_test.h"

// TODO switch to TEST() once this is fixed. Without animations, animation_set is
// NULL and cutscene_actor_destroy() hits an assert in animation_cache_release()
TEST_SKIP(test_generic_actor_cleanup) {
    struct generic_actor_definition definition = {
        .position = {0.0f, 0.0f, 0.0f},
        .rotation = {1.0f, 0.0f},
        .mesh = "rom:/meshes/objects/crate.tmesh",
        .collider = {
            .type = COLLIDER_SHAPE_BOX,
            .half_size = {1.0f, 1.0f, 1.0f},
        },
    };
    test_entity_cleanup(t, ENTITY_TYPE_generic_actor, &definition);
}

// a mesh with bones also loads animations
TEST(test_generic_actor_animated_cleanup) {
    struct generic_actor_definition definition = {
        .position = {0.0f, 0.0f, 0.0f},
        .rotation = {1.0f, 0.0f},
        .mesh = "rom:/meshes/characters/mentor.tmesh",
        .collider = {
            .type = COLLIDER_SHAPE_BOX,
            .half_size = {1.0f, 1.0f, 1.0f},
        },
    };
    test_entity_cleanup(t, ENTITY_TYPE_generic_actor, &definition);
}
