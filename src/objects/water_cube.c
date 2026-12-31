#include "water_cube.h"

#include "../collision/collision_scene.h"
#include "../collision/collide.h"
#include "../time/time.h"
#include "../math/mathf.h"
#include "../water/water.h"

#define MAX_MOVE_AMOUNT     10.0f

#define VEL_POS_RATIO       64.0f
#define HORZ_VEL_RATIO      0.05f
#define MAX_DRAG            0.90f

static float density_level[] = {
    [DYNAMIC_DENSITY_LIGHT] = GRAVITY_CONSTANT / 0.3f,
    [DYNAMIC_DENSITY_MEDIUM] = GRAVITY_CONSTANT / 0.6f,
    [DYNAMIC_DENSITY_NEUTRAL] = GRAVITY_CONSTANT / 1.0f,
    [DYNAMIC_DENSITY_HEAVY] = GRAVITY_CONSTANT / 1.4f,
};

void water_cube_apply_water(spatial_trigger_t* trigger, bool apply_sim) {
    for (
        struct contact* current = trigger->active_contacts;
        current;
        current = current->next
    ) {
        struct dynamic_object* obj = collision_scene_find_object(current->other_object);

        if (!obj) {
            continue;
        }

        float water_top = trigger->bounding_box.max.y;

        if (obj->bounding_box.min.y >= water_top) {
            continue;
        }

        if (obj->has_ice_dash) {
            struct contact* other = collision_scene_new_contact();

            if (!other) {
                continue;
            }

            other->next = obj->active_contacts;
            other->normal = gUp;
            other->other_object = 0;
            other->point = *obj->position;
            other->penetration = 0.0f;
            other->point.y = water_top;
            other->surface_type = SURFACE_TYPE_WATER;
            other->sound_type = SOUND_TYPE_STONE;
            other->collision_layers = 0;

            obj->active_contacts = other;

            float target_pos = water_top + obj->position->y - obj->bounding_box.min.y;

            obj->position->y = mathfMoveTowards(obj->position->y, target_pos, MAX_MOVE_AMOUNT * fixed_time_step);
            correct_velocity(&obj->velocity, &gUp, -1.0f, 0.01f, 0.0f);

            continue;   
        }

        if (DYNAMIC_OBJECT_WAS_MARKED_UNDER_WATER(obj)) {
            // already has water physics
            continue;
        }

        if (apply_sim) {
            float offset = water_simuation_get_offset(&current->point);
            water_top += offset;
        }

        float underwater_ratio = obj->bounding_box.max.y <= water_top ? 
            1.0f : 
            (water_top - obj->bounding_box.min.y) / (obj->bounding_box.max.y - obj->bounding_box.min.y);

        float target_pos = VEL_POS_RATIO * (obj->velocity.y - (obj->velocity.x * obj->velocity.x + obj->velocity.z * obj->velocity.z) * HORZ_VEL_RATIO);

        if (target_pos > 127.0f) {
            target_pos = 127.0f;
        } else if (target_pos < -127.0f) {
            target_pos = -127.0f;
        }

        vector3Scale(&obj->velocity, &obj->velocity, mathfLerp(1.0f, MAX_DRAG, underwater_ratio));
        obj->velocity.y -= underwater_ratio * density_level[obj->type->density] * fixed_time_step;
        water_simulation_apply_impulse(&current->point, (obj->bounding_box.max.x - obj->bounding_box.min.x) * 0.5f, (int)target_pos);

        if (underwater_ratio > 0.5f) {
            DYNAMIC_OBJECT_MARK_UNDER_WATER(obj);
        }
    }
}

void water_cube_update(void* data) {
    struct water_cube* cube = (struct water_cube*)data;

    water_cube_apply_water(&cube->trigger, false);
}

void water_cube_init(struct water_cube* cube, struct water_cube_definition* definition, entity_id id) {
    transformSaInit(&cube->transform, &definition->position, &definition->rotation, 1.0f);
    cube->trigger_type = (struct spatial_trigger_type){
        SPATIAL_TRIGGER_BOX(definition->scale.x, definition->scale.y, definition->scale.z)
    };
    spatial_trigger_init(&cube->trigger, &cube->transform, &cube->trigger_type, COLLISION_LAYER_TANGIBLE, id);
    collision_scene_add_trigger(&cube->trigger);
    update_add(cube, water_cube_update, UPDATE_PRIORITY_PHYICS, UPDATE_LAYER_WORLD);
}

void water_cube_destroy(struct water_cube* cube) {
    collision_scene_remove_trigger(&cube->trigger);
    update_remove(cube);
}

void water_cube_common_init() {

}

void water_cube_common_destroy() {

}