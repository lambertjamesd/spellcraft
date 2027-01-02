#include "animator.h"

#include <libdragon.h>
#include <malloc.h>
#include "../math/transform.h"
#include "../math/mathf.h"
#include "../math/minmax.h"

#define MAX_ANIMATION_QUEUE_ENTRIES 20

#define ALIGN_UP(size)      (((size) + 7) & ~7)

void animator_sync() {
    dma_wait();
}

int animator_placeholder_size(material_placeholder_block_definition_t* def) {
    int result = 0;

    if (def->has_env) result += 4;
    if (def->has_prim) result += 4;
    if (def->tex0_width) result += 4;
    if (def->tex1_width) result += 4;

    return result;
}

void animator_init(struct animator* animator, armature_definition_t* arm_def) {
    animator->current_clip = NULL;
    animator->current_time = 0.0f;
    animator->blend_lerp = 0.0f;

    int bone_count = arm_def ? arm_def->bone_count : 0;

    int placeholder_size = 0;

    if (arm_def) {
        for (int i = 0; i < arm_def->placeholder_count; i += 1) {
            placeholder_size += animator_placeholder_size(&arm_def->placeholders[i]);
        }
    }

    animator->bone_state_size = ALIGN_UP(sizeof(struct armature_packed_transform) * bone_count + sizeof(uint16_t) + placeholder_size);
    if (bone_count) {
        animator->bone_state[0] = malloc(animator->bone_state_size);
        animator->bone_state[1] = malloc(animator->bone_state_size);
        data_cache_hit_writeback(animator->bone_state[0], animator->bone_state_size);
        data_cache_hit_writeback(animator->bone_state[1], animator->bone_state_size);
    } else {
        animator->bone_state[0] = NULL;
        animator->bone_state[1] = NULL;
    }
    animator->bone_state_frames[0] = -1;
    animator->bone_state_frames[1] = -1;
    animator->next_frame_state_index = -1;
    animator->bone_count = bone_count;
    animator->events.all = 0;
    animator->image_frame_0 = NO_IMAGE_FRAME;
    animator->image_frame_1 = NO_IMAGE_FRAME;
    animator->blend_frames = 0;
    animator->done = 0;
    animator->last_trigger = 0;
    animator->pos = &gZeroVec;
    animator->vel = &gZeroVec;
}

void animator_destroy(struct animator* animator) {
    free(animator->bone_state[0]);
    free(animator->bone_state[1]);

    animator->bone_state[0] = NULL;
    animator->bone_state[1] = NULL;
}

void animator_request_frame(struct animator* animator, int next_frame) {
    struct animation_clip* current_clip = animator->current_clip;

    if (!current_clip) {
        return;
    }

    if (next_frame < 0 || next_frame >= current_clip->frame_count) {
        return;
    }

    if (animator->next_frame_state_index == -1) {
        animator->next_frame_state_index = 0;
    }

    if (animator->bone_state_frames[animator->next_frame_state_index] == next_frame) {
        return;
    }

    animator->bone_state_frames[animator->next_frame_state_index] = next_frame;

    uint32_t start = (uint32_t)animator->bone_state[animator->next_frame_state_index];
    uint32_t end = start + current_clip->frame_size;

    start &= ~0xF;
    end = (end + 0xF) & ~0xF;

    assert(current_clip->frame_size <= animator->bone_state_size);
    data_cache_hit_invalidate((void*)start, end - start);
    dma_read(animator->bone_state[animator->next_frame_state_index], current_clip->frames_rom_address + current_clip->frame_size * next_frame, current_clip->frame_size);
}

int16_t* animator_extract_bone(int16_t* bone_data, struct animation_used_attributes attributes, struct Transform* result) {
    if (attributes.has_pos) {
        result->position.x = (float)(bone_data[0] * (1.0f / 8.0f));
        result->position.y = (float)(bone_data[1] * (1.0f / 8.0f));
        result->position.z = (float)(bone_data[2] * (1.0f / 8.0f));

        bone_data += 3;
    }

    if (attributes.has_rot) {
        quatUnpack(bone_data, &result->rotation);
        
        bone_data += 3;
    }

    if (attributes.has_scale) {
        result->scale.x = (float)(bone_data[0] * (1.0f / 256.0f));
        result->scale.y = (float)(bone_data[1] * (1.0f / 256.0f));
        result->scale.z = (float)(bone_data[2] * (1.0f / 256.0f));

        bone_data += 3;
    }

    return bone_data;
}

void animator_init_zero_transform(struct animator* animator, struct animation_used_attributes* used_attributes, struct Transform* transforms) {
    if (animator->next_frame_state_index == -1) {
        return;
    }

    for (int i = 0; i < animator->bone_count; ++i) {
        if (used_attributes->has_pos) {
            transforms[i].position = gZeroVec;
        }
        if (used_attributes->has_rot) {
            transforms[i].rotation = gQuaternionZero;
        }
        if (used_attributes->has_scale) {
            transforms[i].scale = gZeroVec;
        }

        used_attributes += 1;
    }

    animator->events.all = 0;
}

void animator_scale_for_blending(struct animator* animator, struct animation_used_attributes* used_attributes, struct Transform* transforms, float weight) {
    if (animator->next_frame_state_index == -1) {
        return;
    }

    for (int i = 0; i < animator->bone_count; ++i) {
        if (used_attributes->has_pos) {
            vector3Scale(&transforms[i].position, &transforms[i].position, weight);
        }
        if (used_attributes->has_rot) {
            quatScale(&transforms[i].rotation, weight, &transforms[i].rotation);
        }
        if (used_attributes->has_scale) {
            vector3Scale(&transforms[i].scale, &transforms[i].scale, weight);
        }

        used_attributes += 1;
    }

    animator->events.all = 0;
}

void animator_normalize(struct animator* animator, struct Transform* transforms) {
    for (int i = 0; i < animator->bone_count; ++i) {
        quatNormalize(&transforms[i].rotation, &transforms[i].rotation);
    }
}

void animator_blend_transform(struct animator* animator, int16_t* frame, struct Transform* transforms, material_placeholder_block_t* placeholders, int bone_count, float weight) {
    animation_clip_t* clip = animator->current_clip;

    struct animation_used_attributes* used_attributes = animator->current_clip->used_bone_attributes;

    for (int i = 0; i < bone_count; ++i) {
        struct Transform boneTransform;
        frame = animator_extract_bone(frame, *used_attributes, &boneTransform);
        
        if (used_attributes->has_pos) {
            vector3AddScaled(&transforms[i].position, &boneTransform.position, weight, &transforms[i].position);
        }

        if (used_attributes->has_rot) {
            if (quatDot(&transforms[i].rotation, &boneTransform.rotation) < 0) {
                transforms[i].rotation.x -= boneTransform.rotation.x * weight;
                transforms[i].rotation.y -= boneTransform.rotation.y * weight;
                transforms[i].rotation.z -= boneTransform.rotation.z * weight;
                transforms[i].rotation.w -= boneTransform.rotation.w * weight;
            } else {
                transforms[i].rotation.x += boneTransform.rotation.x * weight;
                transforms[i].rotation.y += boneTransform.rotation.y * weight;
                transforms[i].rotation.z += boneTransform.rotation.z * weight;
                transforms[i].rotation.w += boneTransform.rotation.w * weight;
            }
        }

        if (used_attributes->has_scale) {
            vector3AddScaled(&transforms[i].scale, &boneTransform.scale, weight, &transforms[i].scale);
        }

        used_attributes += 1;
    }

    if (clip->has_events) {
        animator->events.all |= (uint16_t)*frame;
        frame += 1;
    }

    if (clip->has_image_frames) {
        uint16_t frames = (uint16_t)*frame;
        animator->image_frame_0 = (uint8_t)(frames >> 8);
        animator->image_frame_1 = (uint8_t)(frames & 0xFF);
        frame += 1;
    }

    if (clip->has_prim_color) {
        memcpy(&animator->prim_color, frame, sizeof(color_t));
        frame += 2;
    }

    if (clip->has_env_color) {
        memcpy(&animator->env_color, frame, sizeof(color_t));
        frame += 2;
    }

    int16_t* frame_end = frame + (clip->placecholders_size >> 1);

    while (frame < frame_end && placeholders) {
        if (placeholders->has_prim) {
            material_placeholder_set_prim(placeholders, *(color_t*)frame);
            frame += 2;
        }
        if (placeholders->has_env) {
            material_placeholder_set_env(placeholders, *(color_t*)frame);
            frame += 2;
        }
        if (placeholders->tex0_width) {
            material_placeholder_set_scroll0(
                placeholders, 
                (uint16_t)frame[0],
                (uint16_t)frame[1]
            );
            frame += 2;
        }
        if (placeholders->tex1_width) {
            material_placeholder_set_scroll1(
                placeholders, 
                (uint16_t)frame[0],
                (uint16_t)frame[1]
            );
            frame += 2;
        }

        placeholders += 1;
    }
}

void animator_read_transform_with_weight(struct animator* animator, struct Transform* transforms, material_placeholder_block_t* placeholders, float weight) {
    if (animator->blend_lerp >= 1.0f) {
        animator_blend_transform(animator, animator->bone_state[animator->next_frame_state_index], transforms, placeholders, animator->bone_count, weight);
        return;
    }

    animator_blend_transform(animator, animator->bone_state[animator->next_frame_state_index], transforms, placeholders, animator->bone_count, animator->blend_lerp * weight);
    animator_blend_transform(animator, animator->bone_state[animator->next_frame_state_index ^ 1], transforms, placeholders, animator->bone_count, (1.0f - animator->blend_lerp) * weight);
}

void animator_read_transform(struct animator* animator, struct Transform* transforms, material_placeholder_block_t* placeholders) {
    if (animator->next_frame_state_index == -1) {
        return;
    }

    if (animator->blend_frames) {
        float blend_weight = 1.0f / (animator->blend_frames + 1);

        animator_scale_for_blending(animator, animator->current_clip->used_bone_attributes, transforms, 1.0f - blend_weight);
        animator_read_transform_with_weight(animator, transforms, placeholders, blend_weight);

        --animator->blend_frames;
    } else {
        animator_init_zero_transform(animator, animator->current_clip->used_bone_attributes, transforms);
        animator_read_transform_with_weight(animator, transforms, placeholders, 1.0f);
    }

    animator_normalize(animator, transforms);
}

int animator_bone_state_index_of_frame(struct animator* animator, int frame) {
    if (animator->bone_state_frames[0] == frame) {
        return 0;
    }

    if (animator->bone_state_frames[1] == frame) {
        return 1;
    }

    return -1;
}

int animator_clamp_frame(struct animator* animator, int frame) {
    if (frame < animator->current_clip->frame_count) {
        return frame;
    }

    if (animator->loop) {
        return frame - animator->current_clip->frame_count;
    }

    return animator->current_clip->frame_count - 1;
}

// returns the index of the first trigger that hasn't played yet at the given time
int animator_find_trigger_index(animation_clip_t* clip, float time, int start_index) {
    int frame = ceilf(time * clip->frames_per_second);

    while (start_index < clip->trigger_count && clip->triggers[start_index].frame < frame) {
        ++start_index;
    }

    while (start_index > 0 && clip->triggers[start_index - 1].frame >= frame) {
        --start_index;
    }

    return start_index;
}

void animator_run_triggers(animator_t* animator, animation_clip_t* clip, int from, int to) {
    for (int i = from; i < to; i += 1) {
        animation_trigger_t* trigger = &clip->triggers[i];

        switch (trigger->type) {
            case ANIMATION_TRIGGER_SOUND:
                audio_play_3d(trigger->sound->wav, animator->pos, animator->vel, &trigger->sound->args);
                break;
        }
    }
}

void animator_step_time(struct animator* animator, float delta_time) {
    struct animation_clip* current_clip = animator->current_clip;

    if (!current_clip || animator->done) {
        return;
    }

    animator->current_time += delta_time;

    // hot reloading can change the number of triggers while a clip is running
    int last_trigger = MIN(animator->last_trigger, current_clip->trigger_count);

    float duration = (float)current_clip->frame_count / (float)current_clip->frames_per_second;

    if (animator->current_time >= duration && delta_time > 0.0f) {
        animator_run_triggers(animator, current_clip, last_trigger, current_clip->trigger_count);

        if (animator->loop) {
            animator->current_time = duration ? mathfMod(animator->current_time, duration) : 0.0f;
            last_trigger = 0;
        } else {
            animator->current_time = duration;
            animator->done = 1;
            last_trigger = current_clip->trigger_count;
        }
    } else if (animator->current_time < 0.0f && delta_time < 0.0f) {
        animator_run_triggers(animator, current_clip, 0, last_trigger);

        if (animator->loop) {
            animator->current_time = duration ? mathfMod(animator->current_time, duration) : 0.0f;
            last_trigger = current_clip->trigger_count;
        } else {
            animator->current_time = 0.0f;
            animator->done = 1;
            last_trigger = 0;
        }
    }

    // a step of 0 has to leave last_trigger alone since animator_run_clip sets it and then does one
    if (!animator->done && delta_time != 0.0f) {
        // this has to use the time after looping or the
        // triggers that were just run would run again
        int next_trigger = animator_find_trigger_index(current_clip, animator->current_time, last_trigger);

        if (delta_time > 0.0f) {
            animator_run_triggers(animator, current_clip, last_trigger, next_trigger);
        } else {
            animator_run_triggers(animator, current_clip, next_trigger, last_trigger);
        }

        last_trigger = next_trigger;
    }

    animator->last_trigger = last_trigger;

    animator->last_applied_armature = NULL;
}

void animator_request_needed_frames(struct animator* animator) {
    struct animation_clip* current_clip = animator->current_clip;

    float current_frame_fractional = animator->current_time * current_clip->frames_per_second;
    int prev_frame = (int)floorf(current_frame_fractional);
    int next_frame = (int)ceilf(current_frame_fractional);
    float lerpValue = current_frame_fractional - prev_frame;

    prev_frame = animator_clamp_frame(animator, prev_frame);
    next_frame = animator_clamp_frame(animator, next_frame);

    if (next_frame == prev_frame) {
        lerpValue = 1.0f;
    }

    int existing_prev_frame = animator_bone_state_index_of_frame(animator, prev_frame);
    int existing_next_frame = animator_bone_state_index_of_frame(animator, next_frame);
    
    animator->blend_lerp = lerpValue;

    if (existing_prev_frame == -1 && existing_next_frame == -1) {
        // both frames need to be requested
        if (prev_frame != next_frame) {
            animator->next_frame_state_index = 0;
            animator_request_frame(animator, prev_frame);
        }
        animator->next_frame_state_index = 1;
        animator_request_frame(animator, next_frame);
        return;
    }

    if (existing_next_frame == -1) {
        // only the next frame needs to be requested
        animator->next_frame_state_index = existing_prev_frame ^ 1;
        animator_request_frame(animator, next_frame);
        return;
    }

    if (existing_prev_frame == -1) {
        // only the previous frame needs to be requested
        animator->next_frame_state_index = existing_next_frame ^ 1;
        animator_request_frame(animator, prev_frame);
        animator->next_frame_state_index = existing_next_frame;
        return;
    }

    if (existing_next_frame == existing_prev_frame) {
        // only one frame is needed and is already present
        animator->blend_lerp = 1.0f;
        animator->next_frame_state_index = existing_next_frame;
        return;
    }
}

void animator_step(struct animator* animator, float delta_time) {
    animator_step_time(animator, delta_time);
}

void animator_copy_attributes(struct animator* animator, struct armature* armature) {
    armature->image_frame_0 = animator->image_frame_0;
    armature->image_frame_1 = animator->image_frame_1;
    armature->prim_color = animator->prim_color;
    armature->env_color = animator->env_color;
}

void animator_update(struct animator* animator, float delta_time) {
    animator_step_time(animator, delta_time);
}

void animator_apply(struct animator* animator, struct armature* armature) {
    if (!animator->current_clip || animator->last_applied_armature == armature) {
        return;
    }

    animator->last_applied_armature = armature;

    animator_request_needed_frames(animator);
    animator_read_transform(animator, armature->pose, armature->placeholders);
    animator_copy_attributes(animator, armature);

    if (animator->done) {
        animator->current_clip = NULL;
    }
}

void animator_run_clip(struct animator* animator, struct animation_clip* clip, float start_time, bool loop) {
    bool should_blend = animator->current_clip != 0 || animator->done;

    animator->current_clip = clip;

    if (!clip) {
        return;
    }

    if (animator->next_frame_state_index != -1) {
        animator->next_frame_state_index ^= 1;
    }
    
    animator->bone_state_frames[0] = -1;
    animator->bone_state_frames[1] = -1;

    animator->blend_lerp = 1.0f;

    animator->current_time = start_time;
    animator->loop = loop;
    animator->done = 0;
    animator->events.all = 0;
    // clips that start at the end, such as a chest that is already open, shouldn't play any triggers
    animator->last_trigger = !loop && start_time >= animation_clip_get_duration(clip) ? 
        clip->trigger_count : 
        animator_find_trigger_index(clip, start_time, 0);

    animator->blend_frames = should_blend ? 1 : 0;
    animator->last_applied_armature = NULL;

    animator_step(animator, 0.0f);
}

void animator_stop(struct animator* animator) {
    animator->current_clip = NULL;
    animator->done = 0;
}

int animator_is_running(struct animator* animator) {
    return animator->current_clip != NULL && !animator->done;
}

bool animator_is_running_clip(struct animator* animator, struct animation_clip* clip) {
    return clip != NULL && animator->current_clip == clip && !animator->done;
}

float animator_get_time(struct animator* animator) {
    return animator->current_time;
}

void animation_blender_init(animation_blender_t* blender, armature_t* armature, float* bone_weights) {
    blender->armature = armature;
    blender->bone_weights = bone_weights;

    for (int i = 0; i < armature->bone_count; i += 1) {
        bone_weights[i] = 0.0f;
        armature->pose[i] = (transform_t){};
    }
}

void animation_blender_apply_weights(animation_blender_t* blender, struct animation_used_attributes* used_attributes, float weight) {
    for (int i = 0; i < blender->armature->bone_count; ++i) {
        if (used_attributes->has_pos || used_attributes->has_rot || used_attributes->has_scale) {
            blender->bone_weights[i] += weight;
        }

        used_attributes += 1;
    }
}

void animation_blender_blend(animation_blender_t* blender, animator_t* animator, float delta_time, float weight) {
    struct animation_clip* current_clip = animator->current_clip;

    if (!current_clip) {
        return;
    }

    if (animator->next_frame_state_index != -1) {
        animator->events.all = 0;
        animator_read_transform_with_weight(animator, blender->armature->pose, blender->armature->placeholders, weight);
    }

    animator_step(animator, delta_time);
    animator_copy_attributes(animator, blender->armature);
}

void animation_blender_finish(animation_blender_t* blender) {
    transform_t* pose = blender->armature->pose;

    struct armature_packed_transform* default_pose = blender->armature->definition->default_pose;

    for (int i = 0; i < blender->armature->bone_count; ++i, ++pose) {
        float weight = blender->bone_weights[i];

        if (weight < 0.001f) {
            armature_unpack_transform(
                &default_pose[i], 
                pose
            );
            continue;
        }

        if (weight < 0.99f || weight > 1.01f) {
            weight = 1.0f / weight;
            vector3Scale(&pose->position, &pose->position, weight);
            vector3Scale(&pose->scale, &pose->scale, weight);
            quatScale(&pose->rotation, weight, &pose->rotation);
        }

        
        quatNormalize(&pose->rotation, &pose->rotation);
    }
}