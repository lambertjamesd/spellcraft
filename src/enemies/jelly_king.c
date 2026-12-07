#include "jelly_king.h"

#include "../collision/shapes/cylinder.h"
#include "../render/render_scene.h"
#include "../resource/animation_cache.h"
#include "../time/time.h"
#include "../collision/collision_scene.h"
#include "../math/constants.h"
#include "../entity/entity_spawner.h"
#include "../collision/shapes/cylinder.h"
#include "../entity/entity_spawner.h"
#include "../math/mathf.h"
#include "../player/player.h"

#define VISION_DISTANCE 12.0f

#define MAX_HEALTH      200.0f

#define MAX_ROTATE_PER_SECOND                   20.0f
#define MAX_AIM_ROTATE_PER_SECOND               60.0f
#define MAX_FACE_PLAYER_ROTATE_PER_SECOND       120.0f
#define SPEED                   10.0f
#define ACCEL                   5.0f

#define MINION_SPAWN_RADIUS     1.5f

#define MINION_DELAY_TIMER      10

#define ATTACK_DELAY_FRAMES     (3 * 30)

#define SHOOT_ATTACK_OFFSET     2.0f
#define SHOOT_ATTACK_OFFSET_COUNT   5
#define MIN_SHOOT_ATTACK        10.0f
#define BITE_ATTACK_RANGE       3.0f
#define BITE_ATTACK_ACCEL       2.0f
#define DASH_ACCEL              8.0f
#define MAX_DASH_SPEED          20.0f

#define BALL_ATTACK_SPEED       10.0f

#define DEFAULT_LAUNCH_SPEED    6.0f

#define MAX_CHANGE_TIME         4.0f

#define DASH_ATTACK_PROBABILITY 0.2f
#define DASH_COMBO_PROBABILITY  0.4f
#define BACK_STAB_ESCAPE_PROBABILITY 0.4f

static cutscene_actor_def_t jelly_cutscene_actor = {
    .eye_level = 1.8f,
    .move_speed = SPEED,
    .run_speed = SPEED,
    .run_threshold = SPEED,
    .rotate_speed = MAX_ROTATE_PER_SECOND,
    .collider = {
        CYLINDER_COLLIDER(2.0f, 1.5f),
        .friction = 0.1f,
        .bounce = 0.0f,
        // about a 40 degree slope
        .max_stable_slope = 0.219131191f,
        .center = { 0.0f, 1.5f, 0.0f },
    },
    .collision_layers = COLLISION_LAYER_TANGIBLE | COLLISION_LAYER_LIGHTING_TANGIBLE | COLLISION_LAYER_DAMAGE_ENEMY | COLLISION_LAYER_Z_TARGET,
};

static struct dynamic_object_type jelly_king_collider = {
    CYLINDER_COLLIDER(2.0f, 1.5f),
    .friction = 0.1f,
    .bounce = 0.0f,
    // about a 40 degree slope
    .max_stable_slope = 0.219131191f,
};

static struct spatial_trigger_type jelly_king_vision_type = {
    .type = SPATIAL_TRIGGER_CYLINDER,
    .data = {
        .cylinder = {
            .radius = VISION_DISTANCE,
            .half_height = VISION_DISTANCE,
        },
    },
};

static struct damage_source bite_attack = {
    .amount = 20.0f,
    .type = DAMAGE_TYPE_BASH,
    .knockback_strength = 0.0f,
};

static struct damage_source aoe_attack = {
    .amount = 10.0f,
    .type = DAMAGE_TYPE_KNOCKBACK,
    .knockback_strength = damage_knockback_with_time(1.0f),
};

static vector2_t shoot_offsets[SHOOT_ATTACK_OFFSET_COUNT] = {
    {0.0f, 1.0f},
    {0.7f, 0.7f},
    {1.0f, 0.0f},
    {0.7f, -0.7f},
    {0.0f, -1.0f},
};

contact_t* jelly_king_find_target(struct jelly_king* jelly_king) {
    struct contact* nearest_target = dynamic_object_nearest_contact(jelly_king->vision.active_contacts, cutscene_actor_get_pos(&jelly_king->cutscene_actor));

    if (nearest_target) {
        jelly_king->last_target = *nearest_target;
        jelly_king->last_target.next = NULL;
        return nearest_target;
    }

    if (jelly_king->last_target.other_object) {
        return &jelly_king->last_target;
    }
    
    return NULL;
}

void jelly_king_set_rotation_speed(struct jelly_king* jelly_king, float deg_per_sec) {
    vector2ComplexFromAngle(deg_per_sec * M_DEG_2_RAD * fixed_time_step, &jelly_king->max_rotate);
}

bool jelly_king_rotate_to_target(struct jelly_king* jelly_king, struct contact* nearest_target, float threshold) {
    if (!nearest_target) {
        return false;
    }

    struct Vector3 offset;
    vector3Sub(&nearest_target->point, cutscene_actor_get_pos(&jelly_king->cutscene_actor), &offset);

    struct Vector2 targetRotation;
    vector2LookDir(&targetRotation, &offset);

    vector2_t* rot = cutscene_actor_get_rot(&jelly_king->cutscene_actor);

    vector2RotateTowards(rot, &targetRotation, &jelly_king->max_rotate, rot);

    return vector2Dot(&targetRotation, rot) > threshold;
}

bool jelly_king_can_fire_minion(struct jelly_king* jelly_king) {
    for (int i = 0; i < MAX_JELLY_MINIONS; i += 1) {
        if (!entity_get(jelly_king->minion[i])) {
            return true;
        }
    }

    return false;
}

void jelly_king_attack_ranged(struct jelly_king* jelly_king, int count) {
    jelly_king->state_data.fire_minion.number_left = count;
    jelly_king->state = JELLY_KING_ATTACK_AIMING;
}

void jelly_king_start_idle(struct jelly_king* jelly_king) {
    jelly_king->state = JELLY_KING_IDLE;
    jelly_king->state_data.idle.attack_timer = ATTACK_DELAY_FRAMES;
    animator_run_clip(&jelly_king->cutscene_actor.animator, jelly_king->animations.idle, 0.0f, true);
    jelly_king_set_rotation_speed(jelly_king, MAX_ROTATE_PER_SECOND);
}

void jelly_king_start_aoe_attack(struct jelly_king* jelly_king) {
    jelly_king->state = JELLY_KING_ATTACK_AOE;
    animator_run_clip(&jelly_king->cutscene_actor.animator, jelly_king->animations.attack_aoe, 0.0f, false);
}

void jelly_king_start_bite_attack(struct jelly_king* jelly_king) {
    jelly_king->state = JELLY_KING_ATTACK;
    jelly_king->state_data.bite.did_bite = false;
    cutscene_actor_run_clip(&jelly_king->cutscene_actor, jelly_king->animations.attack, 0.0f, false);
    jelly_king_set_rotation_speed(jelly_king, MAX_AIM_ROTATE_PER_SECOND);
}

void jelly_king_start_bite_aim(struct jelly_king* jelly_king) {
    jelly_king->state = JELLY_KING_BITE_AIM;
    jelly_king->state_data.bite_aim.aim_timer = 1.0f;
    jelly_king_set_rotation_speed(jelly_king, MAX_AIM_ROTATE_PER_SECOND);
}

void jelly_king_start_dash(struct jelly_king* jelly_king) {
    jelly_king->state = JELLY_KING_ATTACK_DASH;
    cutscene_actor_run_clip(&jelly_king->cutscene_actor, jelly_king->animations.attack_dash, 0.0f, false);
}

void jelly_king_die(struct jelly_king* jelly_king) {
    jelly_king->state = JELLY_KING_DIE;
    cutscene_actor_run_clip(&jelly_king->cutscene_actor, jelly_king->animations.die, 0.0f, false);
}

void jelly_king_start_dash_turnaround(struct jelly_king* jelly_king) {
    jelly_king->state = JELLY_KING_DASH_TURNAROUND;
    animator_run_clip(&jelly_king->cutscene_actor.animator, jelly_king->animations.idle, 0.0f, true);
    jelly_king_set_rotation_speed(jelly_king, MAX_FACE_PLAYER_ROTATE_PER_SECOND);
}

void jelly_king_start_face_player(struct jelly_king* jelly_king) {
    jelly_king->state = JELLY_KING_FACE_PLAYER;
    animator_run_clip(&jelly_king->cutscene_actor.animator, jelly_king->animations.idle, 0.0f, true);
    jelly_king_set_rotation_speed(jelly_king, MAX_FACE_PLAYER_ROTATE_PER_SECOND);
}

void jelly_king_spawn_minions(struct jelly_king* jelly_king) {
    jelly_king->state = JELLY_KING_SPAWN_MINIONS;
    jelly_king->state_data.spawn_minions.did_spawn = false;
    animator_run_clip(&jelly_king->cutscene_actor.animator, jelly_king->animations.spawn_minions, 0.0f, false);
}

void jelly_king_choose_ranged_attack(struct jelly_king* jelly_king) {
    if (randomInRangef(0.0f, 1.0f) > 0.5f) {
        jelly_king_attack_ranged(jelly_king, 1);
    } else {
        jelly_king_spawn_minions(jelly_king);
    }
}

void jelly_king_fire_ball(jelly_king_t* jelly_king) {
    if (jelly_king->ball_attack.active) {
        return;
    }

    vector3_t start = jelly_king->cutscene_actor.transform.position;
    start.y += 1.0f;

    vector3_t vel;
    vector2ToLookDir(&jelly_king->cutscene_actor.transform.rotation, &vel);
    vector3Scale(&vel, &vel, BALL_ATTACK_SPEED);

    jelly_king_launch_ball_launch(&jelly_king->ball_attack, &start, &vel, jelly_king->cutscene_actor.collider.entity_id);
}

bool jelly_move_towards_target(struct jelly_king* jelly_king, struct contact* nearest_target) {
    if (jelly_king_rotate_to_target(jelly_king, nearest_target, 0.5f)) {
        struct Vector3 targetVel;
        vector2ToLookDir(cutscene_actor_get_rot(&jelly_king->cutscene_actor), &targetVel);
        vector3Scale(&targetVel, &targetVel, SPEED);

        vector3_t* vel = cutscene_actor_get_vel(&jelly_king->cutscene_actor);

        vector3MoveTowards(vel, &targetVel, ACCEL * fixed_time_step, vel);

        return true;
    }

    return false;
}

void jelly_king_idle(struct jelly_king* jelly_king) {
    vector3_t* pos = cutscene_actor_get_pos(&jelly_king->cutscene_actor);

    struct contact* nearest_target = jelly_king_find_target(jelly_king);

    if (!nearest_target) {
        return;
    }
    
    jelly_move_towards_target(jelly_king, nearest_target);

    if (jelly_king->state_data.idle.attack_timer > 0) {
        --jelly_king->state_data.idle.attack_timer;
    }

    if (jelly_king->state_data.idle.attack_timer <= 0 || cutscene_actor_is_touching(&jelly_king->cutscene_actor, nearest_target->other_object)) {
        struct Vector3 offset;
        vector3Sub(&nearest_target->point, pos, &offset);

        float distanceSq = vector3MagSqrd2D(&offset);

        if (distanceSq < BITE_ATTACK_RANGE * BITE_ATTACK_RANGE) {
            struct Vector2 rotation;
            vector2LookDir(&rotation, &offset);

            if (vector2Dot(&rotation, cutscene_actor_get_rot(&jelly_king->cutscene_actor)) < 0.7f) {
                jelly_king_start_aoe_attack(jelly_king);
            } else if (mathfRandomFloat() > DASH_ATTACK_PROBABILITY) {
                jelly_king_start_bite_aim(jelly_king);
            } else {
                jelly_king_start_dash(jelly_king);
            }
        } else if (distanceSq > MIN_SHOOT_ATTACK * MIN_SHOOT_ATTACK && jelly_king_can_fire_minion(jelly_king)) {
            jelly_king_choose_ranged_attack(jelly_king);
        }
    }
}

void jelly_king_bite_aim(struct jelly_king* jelly_king) {
    struct contact* nearest_target = jelly_king_find_target(jelly_king);

    bool can_bite = jelly_move_towards_target(jelly_king, nearest_target);

    jelly_king->state_data.bite_aim.aim_timer -= fixed_time_step;

    if (can_bite || jelly_king->state_data.bite_aim.aim_timer < 0.0f) {
        jelly_king_start_bite_attack(jelly_king);
    }
}

void jelly_king_bite_attack(struct jelly_king* jelly_king) {
    if (!cutscene_actor_is_animating(&jelly_king->cutscene_actor)) {
        jelly_king_start_idle(jelly_king);
        return;
    }

    struct contact* nearest_target = jelly_king_find_target(jelly_king);

    if (!nearest_target) {
        return;
    }

    if (nearest_target && !jelly_king->state_data.bite.did_bite) {
        jelly_move_towards_target(jelly_king, nearest_target);
    }

    if (cutscene_actor_get_animator_events(&jelly_king->cutscene_actor).attack) {
        jelly_king->state_data.bite.did_bite = true;
        jelly_king_set_rotation_speed(jelly_king, MAX_ROTATE_PER_SECOND);

        if (nearest_target) {
            struct Vector3 offset;
            vector3Sub(&nearest_target->point, cutscene_actor_get_pos(&jelly_king->cutscene_actor), &offset);
    
            float distanceSq = vector3MagSqrd2D(&offset);
    
            if (distanceSq < BITE_ATTACK_RANGE * BITE_ATTACK_RANGE) {
                vector3Scale(&offset, &offset, 1.0f / sqrtf(distanceSq));

                damage_info_t damage = {
                    .amount = bite_attack.amount,
                    .type = bite_attack.type,
                    .source = cutscene_actor_get_id(&jelly_king->cutscene_actor),
                    .knockback_strength = bite_attack.knockback_strength,
                    .direction = offset,
                };
                health_damage_id(nearest_target->other_object, &damage, NULL);
            }
        }

        struct Vector3 forward;
        vector2ToLookDir(cutscene_actor_get_rot(&jelly_king->cutscene_actor), &forward);
        struct Vector3* vel = cutscene_actor_get_vel(&jelly_king->cutscene_actor);
        vector3AddScaled(vel, &forward, BITE_ATTACK_ACCEL, vel);
    }
}

void jelly_king_apply_target_offset(struct jelly_king* jelly_king, vector3_t* offset) {
    vector2_t offset_2d;

    offset_2d.x = offset->x;
    offset_2d.y = offset->z;

    vector2Normalize(&offset_2d, &offset_2d);

    vector2ComplexMul(&offset_2d, &shoot_offsets[jelly_king->next_lauch_offset], &offset_2d);

    offset->x += offset_2d.x * SHOOT_ATTACK_OFFSET;
    offset->z += offset_2d.y * SHOOT_ATTACK_OFFSET;

    jelly_king->next_lauch_offset += 1;

    if (jelly_king->next_lauch_offset == SHOOT_ATTACK_OFFSET_COUNT) {
        jelly_king->next_lauch_offset = 0;
    }
}

int jelly_king_next_minion(struct jelly_king* jelly_king) {
    int jelly_index = -1;

    for (int i = 0; i < MAX_JELLY_MINIONS; i += 1) {
        jelly_index = jelly_king->next_minion;
        jelly_king->last_minion = jelly_king->next_minion;
        jelly_king->next_minion = (jelly_king->next_minion == MAX_JELLY_MINIONS - 1) ? 0 : (jelly_king->next_minion + 1);

        if (entity_get(jelly_king->minion[jelly_index])) {
            jelly_index = -1;
            continue;
        }

        break;
    }

    return jelly_index;
}

void jelly_king_fire_jelly(struct jelly_king* jelly_king) {
    int jelly_index = jelly_king_next_minion(jelly_king);

    if (jelly_index == -1) {
        return;
    }
    
    struct contact* nearest_target = jelly_king_find_target(jelly_king);

    struct Vector3 offset;

    if (nearest_target) {
        vector3Sub(&nearest_target->point, cutscene_actor_get_pos(&jelly_king->cutscene_actor), &offset);
        jelly_king_apply_target_offset(jelly_king, &offset);
    } else {
        vector2ToLookDir(cutscene_actor_get_rot(&jelly_king->cutscene_actor), &offset);
        vector3Scale(&offset, &offset, DEFAULT_LAUNCH_SPEED);
    }

    vector3_t target;
    vector3Add(cutscene_actor_get_pos(&jelly_king->cutscene_actor), &offset, &target);

    jelly_king->minion[jelly_index] = jelly_launch_at(
        cutscene_actor_get_pos(&jelly_king->cutscene_actor),
        &offset,
        nearest_target ? nearest_target->other_object : 0,
        jelly_king->cutscene_actor.collider.collision_group
    );
}

void jelly_king_reaim(struct jelly_king* jelly_king) {
    --jelly_king->state_data.fire_minion.number_left;
    jelly_king->state = JELLY_KING_ATTACK_AIMING;
}

void jelly_king_attack_ranged_update(struct jelly_king* jelly_king) {
    if (!cutscene_actor_is_animating_clip(&jelly_king->cutscene_actor, jelly_king->animations.attack_ranged)) {
        jelly_king_reaim(jelly_king);
        return;
    }

    if (cutscene_actor_get_animator_events(&jelly_king->cutscene_actor).attack) {
        jelly_king_fire_ball(jelly_king);
        jelly_king_start_idle(jelly_king);
    }
}

void jelly_king_attack_aiming(struct jelly_king* jelly_king) {
    if (cutscene_actor_is_animating_clip(&jelly_king->cutscene_actor, jelly_king->animations.attack_ranged)) {
        return;
    } else if (!cutscene_actor_is_animating(&jelly_king->cutscene_actor)) {
        cutscene_actor_run_clip(&jelly_king->cutscene_actor, jelly_king->animations.idle, 0.0f, true);
    }

    if (jelly_king->state_data.fire_minion.number_left == 0 || !jelly_king_can_fire_minion(jelly_king)) {
        jelly_king_start_idle(jelly_king);
        return;
    }

    struct contact* nearest_target = jelly_king_find_target(jelly_king);

    if (!nearest_target) {
        return;
    }
    
    if (jelly_king_rotate_to_target(jelly_king, nearest_target, 0.95f)) {
        jelly_king->state = JELLY_KING_ATTACK_RANGED;
        cutscene_actor_run_clip(&jelly_king->cutscene_actor, jelly_king->animations.attack_ranged, 0.0f, false);
    }
}

void jelly_king_attack_aoe(struct jelly_king* jelly_king) {
    if (!cutscene_actor_is_animating(&jelly_king->cutscene_actor)) {
        jelly_king_start_face_player(jelly_king);
    }

    if (cutscene_actor_get_animator_events(&jelly_king->cutscene_actor).attack) {
        health_apply_contact_damage(jelly_king->cutscene_actor.collider.active_contacts, &aoe_attack, NULL);
    }
}

void jelly_king_attack_dash(struct jelly_king* jelly_king) {
    if (!cutscene_actor_is_animating(&jelly_king->cutscene_actor)) {
        jelly_king_start_dash_turnaround(jelly_king);
        return;
    }

    if (cutscene_actor_get_animator_events(&jelly_king->cutscene_actor).attack) {
        struct Vector3 forward;
        vector2ToLookDir(cutscene_actor_get_rot(&jelly_king->cutscene_actor), &forward);
        struct Vector3* vel = cutscene_actor_get_vel(&jelly_king->cutscene_actor);
        vector3AddScaled(vel, &forward, DASH_ACCEL, vel);

        float speedSqrd = vector3MagSqrd(vel);

        if (speedSqrd > MAX_DASH_SPEED * MAX_DASH_SPEED) {
            vector3Scale(vel, vel, MAX_DASH_SPEED / sqrtf(speedSqrd));
        }
    }
}

void jelly_king_dash_turnaround(struct jelly_king* jelly_king) {
    struct contact* nearest_target = jelly_king_find_target(jelly_king);
    
    if (!nearest_target || jelly_king_rotate_to_target(jelly_king, nearest_target, 0.95f)) {
        if (mathfRandomFloat() > DASH_COMBO_PROBABILITY) {
            jelly_king_start_idle(jelly_king);
        } else {
            jelly_king_choose_ranged_attack(jelly_king);
        }
        return;
    }
}

void jelly_king_face_player(struct jelly_king* jelly_king) {
    struct contact* nearest_target = jelly_king_find_target(jelly_king);
    
    if (!nearest_target || jelly_king_rotate_to_target(jelly_king, nearest_target, 0.95f)) {
        jelly_king_start_idle(jelly_king);
        return;
    }
}

void jelly_king_spawn_minions_update(struct jelly_king* jelly_king) {
    if (!cutscene_actor_is_animating(&jelly_king->cutscene_actor)) {
        jelly_king->state_data.idle.attack_timer = ATTACK_DELAY_FRAMES;
        jelly_king_start_face_player(jelly_king);
        return;
    }

    if (!jelly_king->state_data.spawn_minions.did_spawn && jelly_king->cutscene_actor.animator.events.attack) {
        jelly_king->state_data.spawn_minions.did_spawn = true;

        vector3_t* target;
        struct contact* nearest_target = jelly_king_find_target(jelly_king);

        if (nearest_target) {
            target = &nearest_target->point;
        } else {
            target = player_get_position(player_get());
        }

        for (int i = 0; i < 3; i += 1) {
            int jelly_index = jelly_king_next_minion(jelly_king);

            if (jelly_index == -1) {
                break;
            }

            vector2_t rotation;
            vector2RandomUnitCircle(&rotation);

            vector3_t pos = {
                .x = target->x + rotation.y * MINION_SPAWN_RADIUS,
                .y = target->y,
                .z = target->z - rotation.x * MINION_SPAWN_RADIUS,
            };

            jelly_king->minion[jelly_index] = jelly_spawn_at(&pos, &rotation);
        }
    }
}

void jelly_king_update_die(struct jelly_king* jelly_king) {
    if (!cutscene_actor_is_animating(&jelly_king->cutscene_actor)) {
        entity_despawn(cutscene_actor_get_id(&jelly_king->cutscene_actor));
    }
}

float jelly_king_on_damage(void* data, struct damage_info* damage) {
    struct jelly_king* jelly_king = (struct jelly_king*)data;

    damage->knockback_strength *= 0.5f;

    if (damage->type & DAMAGE_TYPE_FIRE) {
        jelly_king_fire_jelly(jelly_king);
    }

    if (jelly_king->state == JELLY_KING_IDLE) {
        jelly_king->state_data.idle.attack_timer = 0.0f;
    }

    struct contact* nearest_target = jelly_king_find_target(jelly_king);
    vector3_t* pos = cutscene_actor_get_pos(&jelly_king->cutscene_actor);

    if (nearest_target) {
        struct Vector3 offset;
        vector3Sub(&nearest_target->point, pos, &offset);
    
        float distanceSq = vector3MagSqrd2D(&offset);
    
        if (distanceSq < BITE_ATTACK_RANGE * BITE_ATTACK_RANGE) {
            struct Vector2 rotation;
            vector2LookDir(&rotation, &offset);
    
            if (vector2Dot(&rotation, cutscene_actor_get_rot(&jelly_king->cutscene_actor)) < 0.7f) {
                if (mathfRandomFloat() < BACK_STAB_ESCAPE_PROBABILITY) {
                    jelly_king_start_aoe_attack(jelly_king);
                } else {
                    jelly_king_start_dash(jelly_king);
                }
            }
        }
    }

    return damage->amount;
}

void jelly_king_update(void* data) {
    struct jelly_king* jelly_king = (struct jelly_king*)data;
    if (cutscene_actor_update(&jelly_king->cutscene_actor) || !update_has_layer(UPDATE_LAYER_WORLD)) {
        return;
    }

    jelly_king_launch_ball_update(&jelly_king->ball_attack);

    jelly_king->actor_def.collider.data.cylinder.half_height = jelly_king_collider.data.cylinder.half_height * jelly_king->renderable.mesh_render.armature.pose[0].scale.y;
    jelly_king->actor_def.collider.data.cylinder.radius = jelly_king_collider.data.cylinder.radius * jelly_king->renderable.mesh_render.armature.pose[0].scale.x;

    switch (jelly_king->state)
    {
        case JELLY_KING_IDLE:
            jelly_king_idle(jelly_king);
            break;
        case JELLY_KING_BITE_AIM:
            jelly_king_bite_aim(jelly_king);
            break;
        case JELLY_KING_ATTACK:
            jelly_king_bite_attack(jelly_king);
            break;
        case JELLY_KING_ATTACK_RANGED:
            jelly_king_attack_ranged_update(jelly_king);
            break;
        case JELLY_KING_ATTACK_AIMING:
            jelly_king_attack_aiming(jelly_king);
            break;
        case JELLY_KING_ATTACK_AOE:
            jelly_king_attack_aoe(jelly_king);
            break;
        case JELLY_KING_ATTACK_DASH:
            jelly_king_attack_dash(jelly_king);
            break;
        case JELLY_KING_DASH_TURNAROUND:
            jelly_king_dash_turnaround(jelly_king);
            break;
        case JELLY_KING_FACE_PLAYER:
            jelly_king_face_player(jelly_king);
            break;
        case JELLY_KING_SPAWN_MINIONS:
            jelly_king_spawn_minions_update(jelly_king);
            break;
        case JELLY_KING_DIE:
            jelly_king_update_die(jelly_king);
            break;
    }

    if (jelly_king->health.current_health <= 0.0f && jelly_king->state != JELLY_KING_DIE) {
        jelly_king_die(jelly_king);
    }
}

void jelly_king_init(struct jelly_king* jelly_king, struct jelly_king_definition* definition, entity_id id) {
    transformSaInit(&jelly_king->cutscene_actor.transform, &definition->position, &definition->rotation, 1.0f);

    renderable_single_axis_init(&jelly_king->renderable, &jelly_king->cutscene_actor.transform, "rom:/meshes/enemies/jelly_king.tmesh");

    render_scene_add_renderable(&jelly_king->renderable, 3.0f);
    renderable_set_animator(&jelly_king->renderable, &jelly_king->cutscene_actor.animator);
    
    jelly_king->actor_def = jelly_cutscene_actor;
    jelly_king->actor_def.collision_group = id;

    cutscene_actor_init(
        &jelly_king->cutscene_actor,
        &jelly_king->actor_def,
        id,
        &jelly_king->cutscene_actor.transform,
        NPC_TYPE_JELLY_KING,
        0,
        &jelly_king->renderable.mesh_render.armature,
        "rom:/meshes/enemies/jelly_king.anim"
    );

    jelly_king->animations.idle = cutscene_actor_find_clip(&jelly_king->cutscene_actor, "idle");
    jelly_king->animations.attack = cutscene_actor_find_clip(&jelly_king->cutscene_actor, "attack");
    jelly_king->animations.attack_ranged = cutscene_actor_find_clip(&jelly_king->cutscene_actor, "attack_ranged");
    jelly_king->animations.attack_aoe = cutscene_actor_find_clip(&jelly_king->cutscene_actor, "attack_aoe");
    jelly_king->animations.attack_dash = cutscene_actor_find_clip(&jelly_king->cutscene_actor, "attack_dash");
    jelly_king->animations.spawn_minions = cutscene_actor_find_clip(&jelly_king->cutscene_actor, "spawn_minions");
    jelly_king->animations.die = cutscene_actor_find_clip(&jelly_king->cutscene_actor, "die");
    jelly_king->last_target = (contact_t){};
    jelly_king_launch_ball_init(&jelly_king->ball_attack);

    jelly_king_start_idle(jelly_king);

    update_add(jelly_king, jelly_king_update, UPDATE_PRIORITY_SPELLS, UPDATE_LAYER_WORLD | UPDATE_LAYER_CUTSCENE);

    jelly_king->next_minion = 0;
    jelly_king->last_minion = 0;
    jelly_king->next_lauch_offset = 0;

    health_init(&jelly_king->health, id, MAX_HEALTH);
    health_set_callback(&jelly_king->health, jelly_king_on_damage, jelly_king);

    spatial_trigger_init(&jelly_king->vision, &jelly_king->cutscene_actor.transform, &jelly_king_vision_type, COLLISION_LAYER_DAMAGE_PLAYER, id);
    collision_scene_add_trigger(&jelly_king->vision);

    jelly_king_set_rotation_speed(jelly_king, MAX_ROTATE_PER_SECOND);

    memset(jelly_king->minion, 0, sizeof(jelly_king->minion));
}

void jelly_king_destroy(struct jelly_king* jelly_king) {
    render_scene_remove(&jelly_king->renderable);
    renderable_destroy(&jelly_king->renderable);
    update_remove(jelly_king);
    cutscene_actor_destroy(&jelly_king->cutscene_actor);
    collision_scene_remove_trigger(&jelly_king->vision);
    jelly_king_launch_ball_destroy(&jelly_king->ball_attack);

    for (int i = 0; i < MAX_JELLY_MINIONS; i += 1) {
        entity_despawn(jelly_king->minion[i]);
    }
}

void jelly_king_common_init() {

}

void jelly_king_common_destroy() {

}