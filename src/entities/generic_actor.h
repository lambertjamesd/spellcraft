#ifndef __ENTITIES_GENERIC_ACTOR_H__
#define __ENTITIES_GENERIC_ACTOR_H__

#include "../math/vector3.h"
#include "../entity/entity_id.h"
#include "../scene/scene_definition.h"
#include "../cutscene/cutscene_actor.h"

struct generic_actor {
    cutscene_actor_t actor;
    cutscene_actor_def_t actor_def;
    struct renderable renderable;
};

typedef struct generic_actor generic_actor_t;

void generic_actor_init(generic_actor_t* generic_actor, struct generic_actor_definition* definition, entity_id entity_id);
void generic_actor_destroy(generic_actor_t* generic_actor, struct generic_actor_definition* definition);
void generic_actor_common_init();
void generic_actor_common_destroy();

#endif
