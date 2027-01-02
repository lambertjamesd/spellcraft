#include "golem_enemy.h"    

#include "../math/constants.h"
#include "../collision/shapes/capsule.h"
#include "../collision/shapes/sphere.h"
#include "../math/mathf.h"
#include "../entity/entity_spawner.h"

#define VISION_DISTANCE 10.0f
#define CYLINDER_VISION_DISTANCE    2.0f

#define GOLEM_TURN_RATE             0.7f
#define GOLEM_HEAD_TURN_RATE        2.0f
#define GOLEM_HEAD_ROTATION_OFFSET  -0.78f
#define GOLEM_WALK_SPEED            0.8f
#define GOLEM_ACCEL                 0.5f
#define GOLEM_ATTACK_GAP            3.0f
#define GOLEM_RESPONSE_GAP          0.5f
#define FIRE_RESISTANCE             0.5f
#define SEARCH_TIME                 8.0f
#define LOOK_SIDE_TIME              4.0f

#define GOLEM_MAX_HEALTH            60.0f

#define PUNCH_RANGE         2.5f

#define HEAD_BONE           1

static tmesh_t* golem_pot;
static tmesh_t* golem_full;
static armature_attachment_t* golem_r_attachment;
static armature_attachment_t* golem_l_attachment;

enum golem_animations {
    GOLEM_ANIM_WAKE_UP,
    GOLEM_ANIM_WALK,
    GOLEM_ANIM_PUNCH,
    GOLEM_ANIM_SPIN,
    GOLEM_ANIM_DIE,
    GOLEM_ANIM_IDLE,

    GOLEM_ANIM_COUNT,
};

static animation_set_t* golem_animation_set;
static animation_clip_t* golem_animations[GOLEM_ANIM_COUNT];

static const char* golem_animation_names[GOLEM_ANIM_COUNT] = {
    [GOLEM_ANIM_WAKE_UP] = "wake_up",
    [GOLEM_ANIM_WALK] = "walk",
    [GOLEM_ANIM_PUNCH] = "punch",
    [GOLEM_ANIM_SPIN] = "spin_attack",
    [GOLEM_ANIM_DIE] = "die",
    [GOLEM_ANIM_IDLE] = "idle",
};

static dynamic_object_type_t golem_collider = {
    CAPSULE_COLLIDER(0.9f, 0.6f),
    .center = {0.0f, 1.5f, 0.0f},
    .friction = 1.0f,
    .bounce = 0.0f,
    .push_resistance = PUSH_RESISTANCE_HEAVY,
    .density = DYNAMIC_DENSITY_HEAVY,
};

static dynamic_object_type_t golem_fist_collider = {
    SPHERE_COLLIDER(1.0f),
};

static spatial_trigger_type_t golem_vision = {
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

static struct damage_source punch_attack = {
    .amount = 8.0f,
    .type = DAMAGE_TYPE_KNOCKBACK,
    .knockback_strength = damage_knockback_with_time(1.0f),
};

static vector2_t golem_rotation_speed;
static vector2_t golem_head_rotation_speed;


void golem_fist_activate(golem_fist_t* fist) {
    if (fist->is_active) {
        return;
    }
    
    collision_scene_add(&fist->collider);
    fist->is_active = true;
}

void golem_fist_deactivate(golem_fist_t* fist) {
    if (!fist->is_active) {
        return;
    }

    collision_scene_remove(&fist->collider);
    fist->is_active = false;
}

void golem_fist_update(golem_enemy_t* golem, golem_fist_t* fist) {
    armature_transform_position(
        &golem->renderable.mesh_render.armature, 
        fist->attachment->bone_index,
        &golem_r_attachment->local_pos, 
        &fist->position
    );
    transformSaTransformPoint(&golem->transform, &fist->position, &fist->position);
}

void golem_enemy_look_forward(golem_enemy_t* golem) {
    vector2RotateTowards(&golem->head_rotation, &gRight2, &golem_head_rotation_speed, &golem->head_rotation);
}

void golem_look_at_target(golem_enemy_t* golem) {
    dynamic_object_t* target = collision_scene_find_object(golem->target);

    if (!target) {
        return;
    }

    vector3_t offset;
    vector3Sub(target->position, &golem->transform.position, &offset);

    vector2_t target_rotation;
    vector2_t inv_rot;
    vector2ComplexConj(&golem->transform.rotation, &inv_rot);
    vector2LookDir(&target_rotation, &offset);

    vector2ComplexMul(&inv_rot, &target_rotation, &target_rotation);

    vector2RotateTowards(&golem->head_rotation, &target_rotation, &golem_head_rotation_speed, &golem->head_rotation);
}

void golem_enemy_render(void* data, struct render_batch* batch) {
    golem_enemy_t* golem = (golem_enemy_t*)data;
    T3DMat4FP* mtx = render_batch_transformfp_from_sa(batch, &golem->transform);

    if (!mtx) {
        return;
    }

    if (golem->state == GOLEM_STATE_IDLE) {
        render_batch_add_tmesh(batch, golem_pot, mtx, NULL, NULL, NULL);
        return;
    }

    animator_apply(&golem->animator, &golem->renderable.mesh_render.armature);
    quatAxisComplex(
        &gUp, 
        &golem->head_rotation,
        &golem->renderable.mesh_render.armature.pose[HEAD_BONE].rotation
    );
    
    render_batch_add_tmesh(batch, golem_full, mtx, &golem->renderable.mesh_render.armature, NULL, NULL);
}

void golem_enemy_activate(golem_enemy_t* golem) {
    animator_run_clip(&golem->animator, golem_animations[GOLEM_ANIM_WAKE_UP], 0.0f, false);
    golem->state = GOLEM_STATE_ACTIVATING;
    golem->animator_speed = 1.0f;
    golem->collider.collision_layers |= COLLISION_LAYER_Z_TARGET;
}

void golem_enemy_follow(golem_enemy_t* golem) {
    animator_run_clip(&golem->animator, golem_animations[GOLEM_ANIM_WALK], 0.0f, true);
    golem->state = GOLEM_STATE_FOLLOW;
    golem->animator_speed = 1.0f;
    golem->last_pos = golem->transform.position;
}

void golem_enemy_punch(golem_enemy_t* golem) {
    animator_run_clip(&golem->animator, golem_animations[GOLEM_ANIM_PUNCH], 0.0f, false);
    golem->state = GOLEM_STATE_PUNCH;
    golem->animator_speed = 1.0f;
    golem->target_speed = 0.0f;
    golem->collider.velocity = gZeroVec;
    golem->attack_timer = GOLEM_ATTACK_GAP;
    
    golem_fist_activate(&golem->fist_r);
}

void golem_enemy_spin(golem_enemy_t* golem) {
    animator_run_clip(&golem->animator, golem_animations[GOLEM_ANIM_SPIN], 0.0f, false);
    golem->state = GOLEM_STATE_SPIN_ATTACK;
    golem->animator_speed = 1.0f;
    golem->target_speed = 0.0f;
    golem->collider.velocity = gZeroVec;
    golem->attack_timer = GOLEM_ATTACK_GAP;
    
    golem_fist_activate(&golem->fist_r);
    golem_fist_activate(&golem->fist_l);
}

void golem_enemy_search(golem_enemy_t* golem) {
    animator_run_clip(&golem->animator, golem_animations[GOLEM_ANIM_IDLE], 0.0f, false);
    golem->state = GOLEM_STATE_SEARCH;
    golem->attack_timer = SEARCH_TIME;
}

void golem_enemy_deactivate(golem_enemy_t* golem) {
    animator_run_clip(
        &golem->animator, 
        golem_animations[GOLEM_ANIM_WAKE_UP], 
        animation_clip_get_duration(golem_animations[GOLEM_ANIM_WAKE_UP]), 
        false
    );
    golem->state = GOLEM_STATE_DEACTIVATE;
    golem->animator_speed = -1.0f;
}

void golem_enemy_die(golem_enemy_t* golem) {
    animator_run_clip(
        &golem->animator, 
        golem_animations[GOLEM_ANIM_DIE], 
        0.0f, 
        false
    );
    golem->state = GOLEM_STATE_DIE;
    golem->animator_speed = 1.0f;
    golem->collider.collision_layers &= ~COLLISION_LAYER_Z_TARGET;
}

void golem_enemy_update_idle(golem_enemy_t* golem) {
    vector3_t offset;
    bool should_activate = vision_update_current_target(&golem->target, &golem->vision, VISION_DISTANCE, &offset) != NULL;

    if (golem->activated != VARIABLE_DISCONNECTED && !golem->was_activated) {
        if (expression_get_bool(golem->activated)) {
            should_activate = true;
            golem->was_activated = true;
        } else {
            should_activate = false;
        }
    }

    if (should_activate) {
        golem_enemy_activate(golem);
    }
    
    golem_enemy_look_forward(golem);
}

void golem_enemy_update_activating(golem_enemy_t* golem) {
    if (!animator_is_running_clip(&golem->animator, golem_animations[GOLEM_ANIM_WAKE_UP]) && update_has_layer(UPDATE_LAYER_WORLD)) {
        golem_enemy_follow(golem);
    }

    golem_enemy_look_forward(golem);
}

void golem_update_speed(golem_enemy_t* golem, float speed) {
    golem->target_speed = mathfMoveTowards(golem->target_speed, speed, GOLEM_ACCEL * fixed_time_step);

    vector3_t target_vel;
    vector2ToLookDir(&golem->transform.rotation, &target_vel);
    vector3Scale(&target_vel, &target_vel, golem->target_speed);
    target_vel.y = golem->collider.velocity.y;
    golem->collider.velocity = target_vel;
    dynamic_object_wake(&golem->collider);
}

void golem_enemy_update_follow(golem_enemy_t* golem) {
    vector3_t offset;
    dynamic_object_t* target = vision_update_current_target(&golem->target, &golem->vision, VISION_DISTANCE, &offset);

    if (!target) {
        golem_enemy_search(golem);
        return;
    }

    vector2_t target_rotate;
    vector2LookDir(&target_rotate, &offset);
    vector2RotateTowards(&golem->transform.rotation, &target_rotate, &golem_rotation_speed, &golem->transform.rotation);

    vector3_t last_offset;
    vector3Sub(&golem->transform.position, &golem->last_pos, &last_offset);
    golem->last_pos = golem->transform.position;

    golem->animator_speed = sqrtf(vector3MagSqrd2D(&last_offset)) * (1.0f / GOLEM_WALK_SPEED) * scaled_time_step_inv;
    golem->attack_timer -= fixed_time_step;

    golem_look_at_target(golem);

    if (vector3MagSqrd2D(&offset) < PUNCH_RANGE * PUNCH_RANGE) {
        if (golem->attack_timer > 0.0f) {
            golem_update_speed(golem, 0.0f);
        } else if (vector2Dot(&golem->head_rotation, &gRight2) > 0.9f) {
            golem_enemy_punch(golem);
        } else {
            golem_enemy_spin(golem);
        }

        return;
    }

    golem_update_speed(golem, GOLEM_WALK_SPEED);
}

void golem_enemy_update_punch(golem_enemy_t* golem) {
    golem_update_speed(golem, 0.0f);

    animator_apply(&golem->animator, &golem->renderable.mesh_render.armature);

    golem_fist_update(golem, &golem->fist_r);

    if (!animator_is_running_clip(&golem->animator, golem_animations[GOLEM_ANIM_PUNCH])) {
        golem_fist_deactivate(&golem->fist_r);
        golem_enemy_follow(golem);
        return;
    }

    if (golem->animator.events.attack) {
        vector3_t direction;
        vector2ToLookDir(&golem->transform.rotation, &direction);
        vector3Negate(&direction, &direction);
        health_apply_contact_damage_with_direction(golem->fist_r.collider.active_contacts, &punch_attack, NULL, &direction);
    }
    
    golem_enemy_look_forward(golem);
}

void golem_enemy_update_spin_attack(golem_enemy_t* golem) {
    golem_update_speed(golem, 0.0f);
    golem_enemy_look_forward(golem);
    
    animator_apply(&golem->animator, &golem->renderable.mesh_render.armature);
    golem_fist_update(golem, &golem->fist_r);
    golem_fist_update(golem, &golem->fist_l);

    if (!animator_is_running_clip(&golem->animator, golem_animations[GOLEM_ANIM_SPIN])) {
        golem_fist_deactivate(&golem->fist_r);
        golem_fist_deactivate(&golem->fist_l);
        golem_enemy_follow(golem);
        return;
    }

    if (golem->animator.events.attack) {
        health_apply_contact_damage_from_origin(golem->fist_r.collider.active_contacts, &punch_attack, NULL, &golem->transform.position);
        health_apply_contact_damage_from_origin(golem->fist_l.collider.active_contacts, &punch_attack, NULL, &golem->transform.position);
    }
}

void golem_enemy_update_search(golem_enemy_t* golem) {
    golem_update_speed(golem, 0.0f);

    vector3_t offset;
    dynamic_object_t* target = vision_update_current_target(&golem->target, &golem->vision, VISION_DISTANCE, &offset);

    if (target) {
        golem_enemy_follow(golem);
    }

    golem->attack_timer -= fixed_time_step;

    if (golem->attack_timer < 0.0f) {
        golem_enemy_deactivate(golem);
        return;
    }

    bool look_side = fmodf(golem->attack_timer, LOOK_SIDE_TIME) > LOOK_SIDE_TIME * 0.5;
    
    vector2RotateTowards(
        &golem->head_rotation, 
        &(vector2_t){
            .x = SQRT_1_2,
            .y = look_side ? -SQRT_1_2 : SQRT_1_2,
        }, 
        &golem_head_rotation_speed, 
        &golem->head_rotation
    );
}

void golem_enemy_update_deactivate(golem_enemy_t* golem) {
    golem_update_speed(golem, 0.0f);
    golem_enemy_look_forward(golem);
    
    vector3_t offset;
    dynamic_object_t* target = vision_update_current_target(&golem->target, &golem->vision, VISION_DISTANCE, &offset);

    if (target) {
        golem->state = GOLEM_STATE_ACTIVATING;
        golem->animator_speed = 1.0f;
        return;
    }

    if (!animator_is_running_clip(&golem->animator, golem_animations[GOLEM_ANIM_WAKE_UP])) {
        golem->state = GOLEM_STATE_IDLE;
        golem->collider.collision_layers &= ~COLLISION_LAYER_Z_TARGET;
    }   
}

void golem_enemy_update_die(golem_enemy_t* golem) {
    golem_update_speed(golem, 0.0f);
    
    if (!animator_is_running(&golem->animator)) {
        entity_despawn(golem->collider.entity_id);
    }
}

void golem_enemy_update(void* data) {
    golem_enemy_t* golem_enemy = (golem_enemy_t*)data;

    animator_update(&golem_enemy->animator, fixed_time_step * golem_enemy->animator_speed);
    
    switch (golem_enemy->state) {
        case GOLEM_STATE_IDLE:
            golem_enemy_update_idle(golem_enemy);
            break;
        case GOLEM_STATE_ACTIVATING:
            golem_enemy_update_activating(golem_enemy);
            break;
        case GOLEM_STATE_FOLLOW:
            golem_enemy_update_follow(golem_enemy);
            break;
        case GOLEM_STATE_PUNCH:
            golem_enemy_update_punch(golem_enemy);
            break;
        case GOLEM_STATE_SPIN_ATTACK:
            golem_enemy_update_spin_attack(golem_enemy);
            break;
        case GOLEM_STATE_SEARCH:
            golem_enemy_update_search(golem_enemy);
            break;
        case GOLEM_STATE_DEACTIVATE:
            golem_enemy_update_deactivate(golem_enemy);
            break;
        case GOLEM_STATE_DIE:
            golem_enemy_update_die(golem_enemy);
            break;
    }

    golem_enemy->head_transform.position = golem_enemy->transform.position;
    vector2ComplexMul(&golem_enemy->head_rotation, &golem_enemy->transform.rotation, &golem_enemy->head_transform.rotation);

    if ((!health_is_alive(&golem_enemy->health) || golem_enemy->collider.under_water) && golem_enemy->state != GOLEM_STATE_DIE) {
        golem_enemy_die(golem_enemy);
    }
}

void golem_fist_init(golem_fist_t* fist, entity_id entity_id, armature_attachment_t* attachment) {
    fist->position = gZeroVec;
    fist->trail = NULL;
    fist->is_active = false;
    fist->attachment = attachment;
    dynamic_object_init(
        entity_id,
        &fist->collider,
        &golem_fist_collider,
        COLLISION_LAYER_DAMAGE_PLAYER,
        &fist->position,
        NULL
    );
    fist->collider.trigger_type = TRIGGER_TYPE_OVERLAP;
    dynamic_object_wake(&fist->collider);
}

float golem_enemy_on_hit(void* data, struct damage_info* damage) {
    golem_enemy_t* golem = (golem_enemy_t*)data;

    if (golem->state == GOLEM_STATE_IDLE) {
        return 0.0f;
    }

    golem->last_hit_by = damage->source;
    
    if (golem->attack_timer > GOLEM_RESPONSE_GAP) {
        golem->attack_timer = GOLEM_RESPONSE_GAP;
    }

    if (damage->type & DAMAGE_TYPE_FIRE) {
        return damage->amount * FIRE_RESISTANCE;
    }

    return damage->amount;
}

void golem_enemy_init(golem_enemy_t* golem_enemy, struct golem_enemy_definition* definition, entity_id entity_id) {
    transformSaInit(&golem_enemy->transform, &definition->position, &definition->rotation, 1.0f);
    golem_enemy->head_transform = golem_enemy->transform;

    renderable_single_axis_init_direct(&golem_enemy->renderable, &golem_enemy->transform, golem_full);
    render_scene_add(&golem_enemy->transform.position, 1.5f, golem_enemy_render, golem_enemy);
    animator_init(&golem_enemy->animator, &golem_full->armature);
    animator_set_pos(&golem_enemy->animator, &golem_enemy->transform.position, NULL);

    spatial_trigger_init(&golem_enemy->vision, &golem_enemy->head_transform, &golem_vision, COLLISION_LAYER_DAMAGE_PLAYER, entity_id);
    collision_scene_add_trigger(&golem_enemy->vision);

    dynamic_object_init(
        entity_id, 
        &golem_enemy->collider, 
        &golem_collider, 
        COLLISION_LAYER_TANGIBLE | COLLISION_LAYER_DAMAGE_ENEMY, 
        &golem_enemy->transform.position, 
        &golem_enemy->transform.rotation
    );
    golem_enemy->collider.weight_class = WEIGHT_CLASS_HEAVY;
    collision_scene_add(&golem_enemy->collider);

    golem_enemy->activated = definition->activated;
    golem_enemy->target = 0;
    golem_enemy->state = GOLEM_STATE_IDLE;
    golem_enemy->animator_speed = 1.0f;
    golem_enemy->target_speed = 0.0f;

    golem_enemy->head_rotation = gRight2;
    golem_enemy->attack_timer = 0.0f;
    golem_enemy->was_activated = expression_get_bool(golem_enemy->activated);

    update_add(golem_enemy, golem_enemy_update, UPDATE_PRIORITY_ENEMY, UPDATE_LAYER_WORLD  | UPDATE_LAYER_CUTSCENE);

    golem_fist_init(&golem_enemy->fist_r, entity_id_new(), golem_r_attachment);
    golem_fist_init(&golem_enemy->fist_l, entity_id_new(), golem_l_attachment);

    health_init(&golem_enemy->health, entity_id, GOLEM_MAX_HEALTH);
    health_set_callback(&golem_enemy->health, golem_enemy_on_hit, golem_enemy);
    golem_enemy->health.unmovable = true;
}

void golem_fist_destroy(golem_fist_t* fist) {
    if (fist->is_active) {
        collision_scene_remove(&fist->collider);
    }
} 

void golem_enemy_destroy(golem_enemy_t* golem_enemy, struct golem_enemy_definition* definition) {
    renderable_destroy_direct(&golem_enemy->renderable);
    render_scene_remove(golem_enemy);
    update_remove(golem_enemy);
    collision_scene_remove_trigger(&golem_enemy->vision);
    collision_scene_remove(&golem_enemy->collider);
    animator_destroy(&golem_enemy->animator);

    golem_fist_destroy(&golem_enemy->fist_r);
    golem_fist_destroy(&golem_enemy->fist_l);
    health_destroy(&golem_enemy->health);
}

void golem_enemy_common_init() {
    golem_pot = tmesh_cache_load("rom:/meshes/enemies/golem_pot.tmesh");
    golem_full = tmesh_cache_load("rom:/meshes/enemies/golem.tmesh");

    golem_animation_set = animation_cache_load("rom:/meshes/enemies/golem.anim");

    for (int i = 0; i < GOLEM_ANIM_COUNT; i += 1) {
        golem_animations[i] = animation_set_find_clip(golem_animation_set, golem_animation_names[i]);
    }

    vector2ComplexFromAngle(GOLEM_TURN_RATE * fixed_time_step, &golem_rotation_speed);
    vector2ComplexFromAngle(GOLEM_HEAD_TURN_RATE * fixed_time_step, &golem_head_rotation_speed);

    golem_r_attachment = tmesh_find_attachment(golem_full, "fist_r");
    golem_l_attachment = tmesh_find_attachment(golem_full, "fist_l");
}

void golem_enemy_common_destroy() {
    tmesh_cache_release(golem_pot);
    tmesh_cache_release(golem_full);
    animation_cache_release(golem_animation_set);
}
