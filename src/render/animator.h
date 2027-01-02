#ifndef __RENDER_ANIMATIONS_H__
#define __RENDER_ANIMATIONS_H__

#include <stdint.h>
#include <stdbool.h>
#include "armature_definition.h"
#include "animation_clip.h"
#include "armature.h"
#include "../math/transform.h"
#include "material.h"

union animator_events {
    struct {
        uint16_t reserved: 13;
        uint16_t can_recast: 1;
        uint16_t step: 1;
        uint16_t attack: 1;
    };
    uint16_t all;
};

typedef union animator_events animator_events_t;

struct animator {
    struct animation_clip* current_clip;
    int16_t* bone_state[2];
    float current_time;
    float blend_lerp;
    uint16_t bone_state_frames[2];
    // -1 when no frame has been requested yet
    int16_t next_frame_state_index;
    uint16_t bone_count;
    uint16_t bone_state_size;
    uint8_t loop;
    uint8_t done;
    uint8_t blend_frames;
    uint16_t last_trigger;
    animator_events_t events;
    uint8_t image_frame_0;
    uint8_t image_frame_1;
    color_t prim_color;
    color_t env_color;
    armature_t* last_applied_armature;
    vector3_t* pos;
    vector3_t* vel;
};

typedef struct animator animator_t;

void animator_init(struct animator* animator, armature_definition_t* arm_def);
void animator_destroy(struct animator* animator);
void animator_update(struct animator* animator, float delta_time);
void animator_apply(struct animator* animator, struct armature* armature);
void animator_run_clip(struct animator* animator, struct animation_clip* clip, float start_time, bool loop);
void animator_stop(struct animator* animator);
int animator_is_running(struct animator* animator);
bool animator_is_running_clip(struct animator* animator, struct animation_clip* clip);
float animator_get_time(struct animator* animator);

// where sound events play from. pos is required, vel can be NULL. They are
// read each time a sound plays so they need to stay valid as long as the animator
static inline void animator_set_pos(animator_t* animator, vector3_t* pos, vector3_t* vel) {
    animator->pos = pos;
    animator->vel = vel;
}

struct animation_blender {
    armature_t* armature;
    float* bone_weights;
};

typedef struct animation_blender animation_blender_t;

void animation_blender_init(animation_blender_t* blender, armature_t* armature, float* bone_weights);
void animation_blender_blend(animation_blender_t* blender, animator_t* animator, float delta_time, float weight);
void animation_blender_finish(animation_blender_t* blender);

#define ANIMATION_BLENDER_STACK_INIT(blender, armature)  float blender ## _weights[armature->bone_count]; animation_blender_init(blender, armature, blender ## _weights)

#endif