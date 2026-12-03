#ifndef __ENTITY_SHOCK_CYLINDER_H__
#define __ENTITY_SHOCK_CYLINDER_H__

#include "../entities/entity_deps.h"

struct shock_cylinder {
    transform_sa_t transform;
    renderable_t renderable;
    dynamic_object_t collider;

    float timer;
};

typedef struct shock_cylinder shock_cylinder_t;

shock_cylinder_t* shock_cylinder_new(vector3_t* position, float scale, uint16_t collision_layers, uint16_t collision_group);

#endif