#include "jelly_king_launch_ball.h"

#include "../collision/shapes/cylinder_horz.h"

static dynamic_object_type_t collider = {
    CYLINDER_COLLIDER_HORZ(0.75f, 1.0f),
};

static damage_source_t jelly_ball_damage_source = {
    .amount = 10.0f,
    .knockback_strength = damage_knockback_with_time(0.75f),
    .type = DAMAGE_TYPE_KNOCKBACK,
};

void jelly_king_launch_ball_init(jelly_king_ball_attack_t* ball) {
    ball->active = false;
}

void jelly_king_launch_ball_launch(jelly_king_ball_attack_t* ball, vector3_t* at, vector3_t* velocity, entity_id jelly_id) {
    if (ball->active) {
        return;
    }

    vector2_t rotation_2d;
    vector2LookDir(&rotation_2d, velocity);

    ball->rotation = rotation_2d;
    vector2Rotate90(&ball->rotation, &ball->rotation);

    ball->transform.position = *at;
    quatLook(velocity, &gUp, &ball->transform.rotation);
    ball->transform.scale = gOneVec;
    ball->starting_velocity = *velocity;
    vector3Normalize(&ball->starting_velocity, &ball->starting_velocity);

    renderable_init(&ball->renderable, &ball->transform, "rom:/meshes/enemies/jelly_king_ball.tmesh");
    render_scene_add_renderable(&ball->renderable, 0.0f);

    dynamic_object_init(
        entity_id_new(), 
        &ball->collider, 
        &collider, 
        COLLISION_LAYER_DAMAGE_PLAYER | COLLISION_LAYER_DAMAGE_ENEMY | COLLISION_LAYER_TANGIBLE,
        &ball->transform.position,
        &ball->rotation
    );

    collision_scene_add(&ball->collider);
    dynamic_object_wake(&ball->collider);
    ball->collider.velocity = *velocity;
    ball->collider.collision_group = jelly_id;
    ball->collider.weight_class = WEIGHT_CLASS_HEAVY;
    ball->jelly_link_id = jelly_id;
    ball->active = true;
}

void jelly_king_launch_ball_update(jelly_king_ball_attack_t* ball) {
    if (!ball->active) {
        return;
    }

    vector3Project(&ball->collider.velocity, &ball->starting_velocity, &ball->collider.velocity);
    
    vector3_t knocback_dir;
    vector3Normalize(&ball->collider.velocity, &knocback_dir);
    vector3Negate(&knocback_dir, &knocback_dir);
    health_apply_contact_damage_with_direction(ball->collider.active_contacts, &jelly_ball_damage_source, NULL, &knocback_dir);

    bool should_break = false;

    for (contact_t* contact = ball->collider.active_contacts; contact; contact = contact->next) {
        if (contact->other_object) {
            if (contact->other_object == ENTITY_ID_PLAYER || contact->other_object == ball->jelly_link_id) {
                should_break = true;
                break;
            }
        } else {
            if (contact->normal.y < 0.8f) {
                should_break = true;
                break;
            }
        }
    }

    if (should_break) {
        jelly_king_launch_ball_destroy(ball);
    }

    if (ball->collider.is_pushed) {
        ball->collider.collision_group = 0;
    }
}

void jelly_king_launch_ball_destroy(jelly_king_ball_attack_t* ball) {
    if (!ball->active) {
        return;
    }

    renderable_destroy(&ball->renderable);
    render_scene_remove(&ball->renderable);
    collision_scene_remove(&ball->collider);
    ball->active = false;
}