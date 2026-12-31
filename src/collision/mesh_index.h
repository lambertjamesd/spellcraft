#ifndef __COLLISION_MESH_INDEX_H__
#define __COLLISION_MESH_INDEX_H__

#include <stdint.h>
#include <stdbool.h>
#include "../math/vector3.h"
#include "surface_type.h"
#include "sound_type.h"

struct mesh_triangle_indices {
    uint16_t indices[3];
    uint8_t surface_type;
    // sound_type is the upper 4 bits and skipped_edges is the lower 4 bits
    uint8_t sound_type: 4;
    uint8_t skipped_edges: 4;
};

#define SKIP_EDGE(triangle, edge_index)  (((triangle)->skipped_edges & (1 << (edge_index))) != 0)

struct mesh_shadow_cast_result {
    float y;
    struct Vector3 normal;
    uint16_t surface_type;
    uint16_t sound_type;
};

typedef struct mesh_triangle_indices mesh_triangle_indices_t;

bool mesh_triangle_filter_edge_contacts(
    struct mesh_triangle_indices* triangle,
    struct Vector3* vertices,
    struct Vector3* contact_normal
);

#endif