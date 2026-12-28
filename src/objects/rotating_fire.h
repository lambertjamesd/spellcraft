#ifndef __OBJECTS_ROTATING_FIRE_H__
#define __OBJECTS_ROTATING_FIRE_H__

#include "../scene/scene_definition.h"
#include "../math/transform_single_axis.h"
#include "../render/renderable.h"
#include "../collision/dynamic_object.h"
#include "../time/time.h"

struct rotating_fire {
    struct TransformSingleAxis transform;
    renderable_t renderable; 
    dynamic_object_t dynamic_object;
};

typedef struct rotating_fire rotating_fire_t;

void rotating_fire_update(void* data);
void rotating_fire_init(rotating_fire_t* rotating_fire, struct rotating_fire_definition* def, entity_id entity_id);
void rotating_fire_destroy(rotating_fire_t* rotating_fire);
void rotating_fire_common_init();
void rotating_fire_common_destroy();

#endif