#ifndef __ENEMIES_JELLY_H__
#define __ENEMIES_JELLY_H__

#include <stdbool.h>
#include "../collision/dynamic_object.h"
#include "../collision/spatial_trigger.h"
#include "../entity/health.h"
#include "../math/transform_single_axis.h"
#include "../render/renderable.h"
#include "../render/tmesh.h"
#include "../scene/scene_definition.h"
#include "../effects/drop_shadow.h"
#include "../entity/damage.h"

struct jelly {
    struct TransformSingleAxis transform;
    struct health health;
    struct dynamic_object collider;
    struct spatial_trigger vision;

    struct Vector3 shear_spring;
    struct Vector3 shear_velocity;

    float jump_timer;

    float freeze_timer;
    float target_radius;

    entity_id current_target;

    uint16_t needs_new_radius: 1;
    uint16_t is_frozen: 1;
    uint16_t is_jumping: 1; 
    uint16_t is_attacking: 1;
    uint16_t was_grounded: 1;
    uint16_t is_electified: 1;

    struct drop_shadow drop_shadow;
};

typedef struct jelly jelly_t;

void jelly_init(struct jelly* jelly, struct jelly_definition* definition, entity_id id);
void jelly_destroy(struct jelly* jelly);
void jelly_common_init();
void jelly_common_destroy();

void jelly_launch_attack(struct jelly* jelly, struct Vector3* velocity, entity_id target, uint16_t collision_group);
entity_id jelly_launch_at(vector3_t* from, vector3_t* offset, entity_id to_target, uint16_t collision_group);
entity_id jelly_spawn_at(vector3_t* target, vector2_t* rotation);

void jelly_reset_collision_group(struct jelly* jelly);

#endif