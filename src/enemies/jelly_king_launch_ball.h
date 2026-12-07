#ifndef __ENEMIES_JELLY_KING_LAUNCH_BALL_H__
#define __ENEMIES_JELLY_KING_LAUNCH_BALL_H__

#include "../entities/entity_deps.h"

struct jelly_king_ball_attack {
    transform_t transform;
    vector2_t rotation;
    renderable_t renderable;
    dynamic_object_t collider;
    quaternion_t delta_rotation;
    vector3_t starting_velocity;
    entity_id jelly_link_id;
    bool active;
};

typedef struct jelly_king_ball_attack jelly_king_ball_attack_t;

void jelly_king_launch_ball_init(jelly_king_ball_attack_t* ball);
void jelly_king_launch_ball_launch(jelly_king_ball_attack_t* ball, vector3_t* at, vector3_t* velocity, entity_id jelly_id);
void jelly_king_launch_ball_update(jelly_king_ball_attack_t* ball);
void jelly_king_launch_ball_destroy(jelly_king_ball_attack_t* ball);

#endif