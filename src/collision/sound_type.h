#ifndef __COLLISION_SOUND_TYPE_H__
#define __COLLISION_SOUND_TYPE_H__

// matches soundTypeNames in tools/mesh_export/entities/mesh_collider.py
// stored in 4 bits so there can be at most 16 values
enum sound_type {
    SOUND_TYPE_STONE,
    SOUND_TYPE_DIRT,
    SOUND_TYPE_GRASS,

    SOUND_TYPE_COUNT,
};

typedef enum sound_type sound_type_t;

#endif
