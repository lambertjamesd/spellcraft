#include "jelly.h"

#include "../collision/collision_scene.h"
#include "../collision/shapes/box.h"
#include "../collision/shapes/sphere.h"
#include "../entity/entity_id.h"
#include "../math/constants.h"
#include "../math/minmax.h"
#include "../math/mathf.h"
#include "../render/defs.h"
#include "../render/render_scene.h"
#include "../resource/tmesh_cache.h"
#include "../time/time.h"
#include "../entity/entity_spawner.h"
#include "../audio/audio.h"
#include "../physics/launch_at.h"
#include "../entity/shock_cylinder.h"
#include "vision.h"

#define MAX_HEALTH      400.0f
#define STARTING_HEALTH 20.0f
#define HEAL_RATE       30.0f

#define STARTING_RADIUS 0.4f
#define MIN_RADIUS      0.2f

#define FREEZE_TIME     1.0f

#define EXPLODE_TIME    1.5f

#define JUMP_INTERVAL   1.0f
#define JUMP_IMPULSE         4.0f
#define JUMP_SIDE_IMPULSE    4.0f
#define JUMP_WINDUP     0.25f
#define JUMP_TIME       0.2f

#define VISION_DISTANCE             8.0f
#define CYLINDER_VISION_DISTANCE    4.0f

#define SCALE_CHANGE_RATE   0.05f

#define DEFAULT_LAUNCH_SPEED    6.0f

static wav64_t* jump_sound;
static tmesh_t* mesh;
static tmesh_t* ice_mesh;

static struct Vector2 jelly_max_rotation;

static struct dynamic_object_type jelly_collider = {
    SPHERE_COLLIDER(1.0f),
    .friction = 0.5f,
    .bounce = 0.0f,
    // about a 40 degree slope
    .max_stable_slope = 0.219131191f,
    .center = {0.0f, 1.0f, 0.0f},
    .density = DYNAMIC_DENSITY_NEUTRAL,
};

static struct dynamic_object_type jelly_ice_collider = {
    BOX_COLLIDER(1.0f, 1.0f, 1.0f),
    .friction = 0.025f,
    .bounce = 0.1f,
    .max_stable_slope = 0.0f,
    .center = {0.0f, 1.0f, 0.0f},
    .density = DYNAMIC_DENSITY_MEDIUM,
};

static struct spatial_trigger_type jelly_vision_type = {
    .type = SPATIAL_TRIGGER_WEDGE,
    .data = {
        .wedge = {
            .radius = VISION_DISTANCE,
            .half_height = VISION_DISTANCE,
            .angle = {SQRT_1_2, SQRT_1_2},
            .cylinder_radius = CYLINDER_VISION_DISTANCE,
        },
    },
};

static struct damage_source damage_source = {
    .amount = 5.0f,
    .type = DAMAGE_TYPE_BASH,
};

static audio_3d_args_t jump_sound_args = {
    .max_volume = 1.0f,
    .min_range = 20.0f,
    .decade_distance = 30.0f,
    .pitch_shift = 1.0f,
    .priority = 1,
};

static audio_3d_args_t land_sound_args = {
    .max_volume = 0.5f,
    .min_range = 10.0f,
    .decade_distance = 30.0f,
    .pitch_shift = 1.0f,
    .priority = 1,
};

void jelly_freeze(struct jelly* jelly) {
    jelly->is_frozen = 1;
    jelly->freeze_timer = 0.0f;
    jelly->collider.type = &jelly_ice_collider;
}

void jelly_thaw(struct jelly* jelly) {
    jelly->is_frozen = 0;
    jelly->freeze_timer = 0.0f;
    jelly->collider.type = &jelly_collider;
}

float jelly_recalc_radius(struct jelly* jelly) {
    if (jelly->health.current_health <= 0.0f) {
        return 0.0f;
    }

    float health_ratio = sqrtf(MAX(jelly->health.current_health, 0.0f) * (1.0f / STARTING_HEALTH));
    return (health_ratio * (STARTING_RADIUS - MIN_RADIUS)) + MIN_RADIUS;
}

void jelly_update_spring(struct jelly* jelly, struct Vector3* jump_dir) {
    struct Vector3 target_spring;
    vector3Add(&jelly->transform.position, &gUp, &target_spring);

    float time_left = JUMP_INTERVAL - jelly->jump_timer;

    if (time_left < JUMP_WINDUP + JUMP_TIME) {
        if (time_left < JUMP_TIME) {
            target_spring.y += 0.1f;
        } else {
            float spring_back_amount = 0.5f - (time_left - JUMP_TIME) * (0.5f / JUMP_WINDUP);

            target_spring.x -= spring_back_amount * jump_dir->x;
            target_spring.y -= spring_back_amount;
            target_spring.z -= spring_back_amount * jump_dir->z;
        }
    }

    struct Vector3 offset;
    vector3Sub(&target_spring, &jelly->shear_spring, &offset);

    vector3AddScaled(&jelly->shear_velocity, &offset, 2.5f, &jelly->shear_velocity);
    vector3Scale(&jelly->shear_velocity, &jelly->shear_velocity, 0.91f);
    vector3AddScaled(&jelly->shear_spring, &jelly->shear_velocity, fixed_time_step, &jelly->shear_spring);
}

void jelly_electric_explosion(jelly_t* jelly) {
    shock_cylinder_new(
        &jelly->transform.position, 
        jelly->health.current_health * (1.0f / STARTING_HEALTH) * 2.0f, 
        COLLISION_LAYER_DAMAGE_PLAYER | COLLISION_LAYER_DAMAGE_ENEMY,
        jelly->collider.collision_group
    );
    health_damage_all(&jelly->health);
    jelly->needs_new_radius = true;
    jelly->is_electified = false;
}

void jelly_update_handle_damage(struct jelly* jelly, bool is_grounded) {
    if (jelly->is_attacking) {
        if (health_apply_contact_damage(jelly->collider.active_contacts, &damage_source, NULL)) {
            jelly->is_attacking = 0;

            if (jelly->is_electified) {
                jelly_electric_explosion(jelly);
            }
        }
    }

    if (!is_grounded) {
        jelly->is_jumping = 0;
    } else if (is_grounded && !jelly->is_jumping) {
        jelly->is_attacking = 0;
    }
}

void jelly_update_target(struct jelly* jelly, struct Vector3* jump_target, bool is_grounded) {
    if (jelly->vision.active_contacts) {
        dynamic_object_wake(&jelly->collider);
    }

    if (!is_grounded) {
        jelly->jump_timer = 0.0f;
        *jump_target = gZeroVec;
        return;
    }

    struct Vector3 offset;

    struct dynamic_object* target = vision_update_current_target(
        &jelly->current_target,
        &jelly->vision,
        VISION_DISTANCE,
        &offset
    );

    if (!target) {
        jelly->jump_timer = 0.0f;
        *jump_target = gZeroVec;
        return;
    }
    
    struct Vector2 target_rotation;
    vector2LookDir(&target_rotation, &offset);
    vector2RotateTowards(&jelly->transform.rotation, 
            &target_rotation, 
            &jelly_max_rotation, 
            &jelly->transform.rotation
    );
    if (jelly->jump_timer <= 0.0f &&
        vector2Dot(&jelly->transform.rotation, &target_rotation) < 0.9f) {
        *jump_target = gZeroVec;
        return;
    }

    vector2ToLookDir(&jelly->transform.rotation, jump_target);

    if (jelly->jump_timer > JUMP_INTERVAL) {
        jelly->collider.velocity.x += JUMP_SIDE_IMPULSE * jump_target->x;
        jelly->collider.velocity.y += JUMP_IMPULSE;
        jelly->collider.velocity.z += JUMP_SIDE_IMPULSE * jump_target->z;
        jelly->jump_timer = randomInRangef(-0.5f, 0.0f);
        jelly->is_jumping = 1;
        jelly->is_attacking = 1;
        
        jump_sound_args.pitch_shift = randomInRangef(0.9f, 1.1f);
        audio_play_3d(jump_sound, &jelly->transform.position, &gZeroVec, &jump_sound_args);
    } else {
        jelly->jump_timer += fixed_time_step;
    }

}

float jelly_on_hit(void* data, struct damage_info* damage) {
    struct jelly* jelly = (struct jelly*)data;

    if (jelly->is_frozen) {
        if (damage->type & (DAMAGE_TYPE_BASH | DAMAGE_TYPE_PROJECTILE)) {
            return damage->amount;
        }

        if (damage->type & DAMAGE_TYPE_FIRE) {
            jelly->freeze_timer += fixed_time_step;

            if (jelly->freeze_timer > FREEZE_TIME) {
                jelly_thaw(jelly);
            }
            return 0.0f;
        }

        return 0.0f;
    }
    
    jelly->needs_new_radius = 1;

    if (damage->type & DAMAGE_TYPE_WATER) {
        health_heal(&jelly->health, fixed_time_step * HEAL_RATE);
        return 0.0f;
    }

    if (damage->type & DAMAGE_TYPE_ICE) {
        jelly->freeze_timer += fixed_time_step;

        if (jelly->freeze_timer > FREEZE_TIME) {
            jelly_freeze(jelly);
        }

        return 0.0f;
    }

    if (damage->type & DAMAGE_TYPE_STEAL) {
        return jelly->health.current_health;
    }

    if (damage->type & DAMAGE_TYPE_LIGHTING) {
        jelly->jump_timer = 0.0f;
        jelly->is_electified = true;
        if (jelly->collider.is_sleeping) {
            jelly->was_grounded = true;
            dynamic_object_wake(&jelly->collider);
        }
        return 0.0f;
    }

    if (damage->type & DAMAGE_TYPE_FIRE) {
        return damage->amount;
    }

    return 0.0f;
}

void jelly_render(void* data, struct render_batch* batch) {
    struct jelly* jelly = (struct jelly*)data;
    
    T3DMat4FP* mtxfp = render_batch_get_transformfp(batch);

    if (!mtxfp) {
        return;
    }

    mat4x4 mtx;
    transformSAToMatrix(&jelly->transform, mtx);

    if (!jelly->is_frozen) {
        struct Vector3 shear_direction;

        vector3Sub(&jelly->shear_spring, &jelly->transform.position, &shear_direction);

        if (jelly->is_electified) {
            shear_direction.x += randomInRangef(-0.1f, 0.1f);
            shear_direction.y += randomInRangef(-0.1f, 0.1f);
            shear_direction.z += randomInRangef(-0.1f, 0.1f);
        }

        if (shear_direction.y < 0.1f) {
            shear_direction.y = 0.1f;
        }
        float side_scale = 1.0f / sqrtf(shear_direction.y);
        vector3Scale(&shear_direction, &shear_direction, jelly->collider.scale * MODEL_WORLD_SCALE);
        mtx[0][0] *= side_scale;
        mtx[0][2] *= side_scale;
        mtx[1][0] = shear_direction.x;
        mtx[1][1] = shear_direction.y;
        mtx[1][2] = shear_direction.z;
        mtx[2][0] *= side_scale;
        mtx[2][2] *= side_scale;
    }

    render_batch_relative_mtx(batch, mtx);
    t3d_mat4_to_fixed_3x4(mtxfp, (T3DMat4*)mtx);

    render_batch_add_tmesh(
        batch, 
        jelly->is_frozen ? ice_mesh : mesh, 
        mtxfp,
        NULL, 
        NULL,
        NULL
    );
}

void jelly_update(void* data) {
    struct jelly* jelly = (struct jelly*)data;

    if (jelly->needs_new_radius) {
        jelly->target_radius = jelly_recalc_radius(jelly);
        jelly->needs_new_radius = 0;
    }

    if (jelly->target_radius != jelly->collider.scale) {
        jelly->transform.scale = mathfMoveTowards(jelly->collider.scale, jelly->target_radius, SCALE_CHANGE_RATE);
        dynamic_object_set_scale(&jelly->collider, jelly->transform.scale);
    }

    if (jelly->is_electified) {
        jelly->freeze_timer += scaled_time_step;

        if (jelly->freeze_timer > EXPLODE_TIME && jelly->jump_timer == 0.0f && (jelly->was_grounded || jelly->collider.is_sleeping)) {
            jelly_electric_explosion(jelly);
            return;
        }
    }

    if (!jelly->is_frozen) {
        struct Vector3 jump_target;
        bool is_grounded = dynamic_object_is_grounded(&jelly->collider);
        jelly_update_handle_damage(jelly, is_grounded);
        jelly_update_target(jelly, &jump_target, is_grounded);
        jelly_update_spring(jelly, &jump_target);

        if (jelly->collider.under_water) {
            health_damage_all(&jelly->health);
            jelly->needs_new_radius = true;
        }

        if (is_grounded && !jelly->was_grounded) {
            land_sound_args.pitch_shift = randomInRangef(0.4f, 0.6f);
            audio_play_3d(jump_sound, &jelly->transform.position, &gZeroVec, &land_sound_args);

            if (jelly->is_electified) {
                jelly_electric_explosion(jelly);
                return;
            }
        }

        jelly->was_grounded = is_grounded;
    }

    if (jelly->transform.scale <= 0.0f) {
        entity_despawn(jelly->health.entity_id);
    }
}

void jelly_init(struct jelly* jelly, struct jelly_definition* definition, entity_id id) {
    transformSaInit(&jelly->transform, &definition->position, &definition->rotation, 1.0f);

    render_scene_add(&jelly->transform.position, 1.0f, jelly_render, jelly);

    health_init(&jelly->health, id, MAX_HEALTH);
    health_set_callback(&jelly->health, jelly_on_hit, jelly);
    jelly->health.current_health = STARTING_HEALTH;
    jelly->needs_new_radius = 0;
    jelly->is_frozen = 0;
    jelly->is_jumping = 0;
    jelly->is_attacking = 0;
    jelly->was_grounded = 0;
    jelly->is_electified = 0;

    jelly->freeze_timer = 0.0f;
    vector3Add(&definition->position, &gUp, &jelly->shear_spring);
    jelly->shear_velocity = gZeroVec;

    dynamic_object_init(
        id, 
        &jelly->collider, 
        &jelly_collider, 
        COLLISION_LAYER_TANGIBLE | COLLISION_LAYER_DAMAGE_ENEMY | COLLISION_LAYER_Z_TARGET,
        &jelly->transform.position,
        &jelly->transform.rotation
    );

    jelly->collider.scale = jelly_recalc_radius(jelly);
    jelly->collider.collision_group = id;
    jelly->target_radius = jelly->collider.scale;
    jelly->transform.scale = jelly->collider.scale;
    jelly->jump_timer = 0.0f;
    jelly->current_target = 0;

    collision_scene_add(&jelly->collider);

    spatial_trigger_init(
        &jelly->vision, 
        &jelly->transform,
        &jelly_vision_type,
        COLLISION_LAYER_DAMAGE_PLAYER,
        id
    );

    collision_scene_add_trigger(&jelly->vision);

    update_add(jelly, jelly_update, UPDATE_PRIORITY_SPELLS, UPDATE_LAYER_WORLD);

    vector2ComplexFromAngle(fixed_time_step * 3.0f, &jelly_max_rotation);

    drop_shadow_init(&jelly->drop_shadow, &jelly->collider);
}

void jelly_destroy(struct jelly* jelly) {
    render_scene_remove(jelly);
    health_destroy(&jelly->health);
    collision_scene_remove(&jelly->collider);
    update_remove(jelly);
    collision_scene_remove_trigger(&jelly->vision);
    drop_shadow_destroy(&jelly->drop_shadow);
}

void jelly_common_init() {
    assert(jump_sound == NULL);
    jump_sound = wav64_load("rom:/sounds/enemies/jelly/jump.wav64", NULL);
    mesh = tmesh_cache_load("rom:/meshes/enemies/water_jelly.tmesh");
    ice_mesh = tmesh_cache_load("rom:/meshes/enemies/ice_jelly.tmesh");
}

void jelly_common_destroy() {
    wav64_close(jump_sound);
    jump_sound = NULL;
    tmesh_cache_release(mesh);
    tmesh_cache_release(ice_mesh);
}

void jelly_launch_attack(struct jelly* jelly, struct Vector3* velocity, entity_id target, uint16_t collision_group) {
    jelly->collider.velocity = *velocity;
    dynamic_object_wake(&jelly->collider);
    jelly->jump_timer = 0.0f;
    jelly->is_jumping = 1;
    jelly->is_attacking = 1;
    jelly->current_target = target;
    jelly->collider.collision_group = collision_group;
}

void jelly_reset_collision_group(struct jelly* jelly) {
    jelly->collider.collision_group = jelly->collider.entity_id;
}

entity_id jelly_launch_at(vector3_t* from, vector3_t* offset, entity_id to_target, uint16_t collision_group) {
    struct jelly_definition definition;
    definition.position = *from;

    vector2LookDir(&definition.rotation, offset);

    entity_id result = entity_spawn(ENTITY_TYPE_jelly, &definition);

    if (!result) {
        return result;
    }

    struct Vector3 attack_velocity;
    phys_launch_at(from, offset, 3.0f, &attack_velocity);
    
    jelly_launch_attack(
        entity_get(result), 
        &attack_velocity, 
        to_target,
        collision_group
    );

    return result;
}

entity_id jelly_spawn_at(vector3_t* target, vector2_t* rotation) {
    struct jelly_definition definition = {
        .position = *target,
        .rotation = *rotation,
    };

    definition.position.y += 0.02f;

    entity_id result = entity_spawn(ENTITY_TYPE_jelly, &definition);

    jelly_t* jelly = entity_get(result);

    float start_scale = 0.01f;

    jelly->transform.scale = start_scale;
    dynamic_object_set_scale(&jelly->collider,start_scale);
    jelly->shear_spring.y = jelly->transform.position.y;
    jelly->shear_velocity.y = 2.0f;
    dynamic_object_wake(&jelly->collider);
    jelly->collider.velocity.y = 5.0f;
    jelly->is_jumping = 1;
    jelly->is_attacking = 0;
    jelly->current_target = 1;
    jelly->jump_timer = 0.0f;

    return result;
}

void jelly_electrify(entity_id target) {
    jelly_t* jelly = entity_get(target);
    
    if (!jelly) {
        return;
    }

    jelly->is_electified = true;
}