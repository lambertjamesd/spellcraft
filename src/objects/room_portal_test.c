#include "../test/entity_test.h"

TEST(test_room_portal_cleanup) {
    struct room_portal_definition definition = {
        .position = {0.0f, 0.0f, 0.0f},
        .rotation = {0.0f, 0.0f, 0.0f, 1.0f},
        .scale = 1.0f,
        .room_a = 0,
        .room_b = 1,
        .mesh = "rom:/meshes/objects/room_portal.tmesh",
    };
    test_entity_cleanup(t, ENTITY_TYPE_room_portal, &definition);
}
