#include "../test/entity_test.h"

#include "line_mesh.h"

#define TEST_POINT_COUNT    2
#define TEST_LINE_COUNT     1
#define TEST_DATA_SIZE      (TEST_POINT_COUNT * sizeof(vector3_t) + TEST_LINE_COUNT * sizeof(line_mesh_edge_t))

static struct line_mesh_data test_line_mesh_data = {
    .point_count = TEST_POINT_COUNT,
    .line_count = TEST_LINE_COUNT,
    .data = {[0 ... TEST_DATA_SIZE - 1] = 0},
};

TEST(test_line_mesh_cleanup) {
    struct line_mesh_definition definition = {
        .position = {0.0f, 0.0f, 0.0f},
        .mesh = &test_line_mesh_data,
    };
    test_entity_cleanup(t, ENTITY_TYPE_line_mesh, &definition);
}
