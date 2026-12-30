#include "elemental_sword.h"

#include "../render/render_scene.h"
#include "../resource/tmesh_cache.h"
#include "../math/transform.h"
#include "../collision/collision_scene.h"
#include "../entity/health.h"
#include "../time/time.h"
#include "../audio/audio.h"
#include "assets.h"

#define MAX_SWING_ANIM_COUNT    3

static float attack_index_scale[MAX_SWING_ANIM_COUNT] = {
    1.0f,
    1.0f,
    1.5f,
};

static struct elemental_sword_definition swing_definitions[] = {
    [ELEMENT_TYPE_FIRE] = {
        .damage_source = {
            .amount = 10.0f,
            .type = DAMAGE_TYPE_FIRE | DAMAGE_TYPE_KNOCKBACK,
            .knockback_strength = 2.0f,
        },
        .animation = SPELL_ANIMATION_SWING_0,
        .sword_length = 1.0f,
        .mana_cost = 1.0f,

        .free_swing_time = 1.0f,
        .free_swing_angle = -0.7853975f,
        .free_swing_velocity = 1.570795f,
        .color = { 200, 50, 20, 0 },
    },
    [ELEMENT_TYPE_ICE] = {
        .damage_source = {
            .amount = 10.0f,
            .type = DAMAGE_TYPE_ICE | DAMAGE_TYPE_KNOCKBACK,
            .knockback_strength = 2.0f,
        },
        .animation = SPELL_ANIMATION_SWING_0,
        .sword_length = 1.0f,
        .mana_cost = 1.0f,

        .free_swing_time = 1.0f,
        .free_swing_angle = -0.7853975f,
        .free_swing_velocity = 1.570795f,
        .color = { 50, 180, 200, 0 },
    },
};

static struct elemental_sword_definition spin_definitions[] = {
    [ELEMENT_TYPE_FIRE] = {
        .damage_source = {
            .amount = 10.0f,
            .type = DAMAGE_TYPE_FIRE | DAMAGE_TYPE_KNOCKBACK,
            .knockback_strength = 3.0f,
        },
        .animation = SPELL_ANIMATION_SPIN,
        .sword_length = 1.5f,
        .mana_cost = 3.0f,

        .free_swing_time = 2.0f,
        .free_swing_angle = -0.7853975f,
        .free_swing_velocity = 6.28318f,
        .color = { 200, 50, 20, 0 },
    },
    [ELEMENT_TYPE_ICE] = {
        .damage_source = {
            .amount = 10.0f,
            .type = DAMAGE_TYPE_ICE | DAMAGE_TYPE_KNOCKBACK,
            .knockback_strength = 3.0f,
        },
        .animation = SPELL_ANIMATION_SPIN,
        .sword_length = 1.5f,
        .mana_cost = 3.0f,

        .free_swing_time = 2.0f,
        .free_swing_angle = -0.7853975f,
        .free_swing_velocity = 6.28318f,
        .color = { 50, 180, 200, 0 },
    },
};

static audio_3d_args_t sword_sound_args = {
    .max_volume = 1.0f,
    .min_range = 20.0f,
    .decade_distance = 30.0f,
    .pitch_shift = 1.0f,
    .priority = 1,
};

void elemental_sword_render(void* data, struct render_batch* batch) {
    struct elemental_sword* sword = (struct elemental_sword*)data;

    T3DMat4FP* mtxfp = render_batch_get_transformfp(batch);

    if (!mtxfp) {
        return;
    }

    struct Transform transform;
    transform.position = sword->data_source->staff_pos;
    quatLook(&sword->data_source->staff_dir, &gUp, &transform.rotation);
    transform.scale = gOneVec;

    mat4x4 mtx;
    transformToWorldMatrix(&transform, mtx);
    render_batch_relative_mtx(batch, mtx);
    t3d_mat4_to_fixed_3x4(mtxfp, (T3DMat4*)mtx);

    render_batch_add_tmesh(batch, sword->mesh, mtxfp, NULL, NULL, NULL);
}

void element_sword_check_sound(struct elemental_sword* elemental_sword) {
    if (elemental_sword->attack_index == elemental_sword->sound_index) {
        return;
    }

    if (elemental_sword->swing_sound) {
        audio_stop(elemental_sword->swing_sound);
    }

    elemental_sword->swing_sound = audio_play_3d(spell_assets_get()->spell_sounds[SPELL_SOUND_FIRE_SWING_0 + elemental_sword->attack_index], &elemental_sword->data_source->position, NULL, &sword_sound_args);
    elemental_sword->sound_index = elemental_sword->attack_index;
}

void elemental_sword_init(struct elemental_sword* elemental_sword, struct spell_data_source* source, struct spell_event_options event_options, enum element_type element_type) {
    entity_id entity_id = entity_id_new();
    elemental_sword->data_source = spell_data_source_retain(source);
    elemental_sword->definition = event_options.rune.earthy ?
        &spin_definitions[element_type] :
        &swing_definitions[element_type];

    elemental_sword->has_animation = spell_data_source_request_animation(source, elemental_sword->definition->animation, true);

    render_scene_add(&source->position, 1.0f, elemental_sword_render, elemental_sword);

    elemental_sword->mesh = element_type == ELEMENT_TYPE_ICE ? spell_assets_get()->ice_sword : spell_assets_get()->fire_sword;

    elemental_sword->trail = sword_trail_new(spell_assets_get()->sword_trail_material);

    swing_shape_init(&elemental_sword->swing_shape, &elemental_sword->collider_type);

    dynamic_object_init(
        entity_id, 
        &elemental_sword->collider, 
        &elemental_sword->collider_type, 
        COLLISION_LAYER_DAMAGE_ENEMY,
        &gZeroVec,
        NULL
    );

    elemental_sword->collider.trigger_type = TRIGGER_TYPE_OVERLAP;
    dynamic_object_wake(&elemental_sword->collider);

    collision_scene_add(&elemental_sword->collider);

    damaged_set_reset(&elemental_sword->damaged_set);

    elemental_sword->needs_mana_check = 1;
    elemental_sword->attack_index = 0;
    elemental_sword->power_ratio = 0.0f;
    elemental_sword->animation_time = 0.0f;
    elemental_sword->did_recast = false;
    elemental_sword->swing_sound = 0;
    elemental_sword->sound_index = 3;
}

void elemental_sword_destroy(struct elemental_sword* elemental_sword) {
    spell_data_source_release(elemental_sword->data_source);
    render_scene_remove(elemental_sword);
    sword_trail_stop(elemental_sword->trail);
    collision_scene_remove(&elemental_sword->collider);
}

bool elemental_sword_update(struct elemental_sword* elemental_sword, struct spell_event_listener* event_listener, struct spell_sources* spell_sources) {
    if (elemental_sword->needs_mana_check) {
        elemental_sword->power_ratio = mana_pool_request_ratio(&spell_sources->mana_pool, elemental_sword->definition->mana_cost);
        elemental_sword->needs_mana_check = 0;
    }
    
    dynamic_object_wake(&elemental_sword->collider);

    bool is_active = false;
    bool is_attacking = false;

    struct Vector3 pos;
    struct Vector3 dir;

    if (elemental_sword->has_animation) {
        is_active = elemental_sword->data_source->flags.is_animating;
        is_attacking = elemental_sword->power_ratio > 0.0f && elemental_sword->data_source->flags.cast_state == SPELL_CAST_STATE_ACTIVE;
        pos = elemental_sword->data_source->staff_pos;
        dir = elemental_sword->data_source->staff_dir;

        spell_event_listener_add(event_listener, SPELL_EVENT_ADD_RECAST, NULL, 0.0f);
        if (elemental_sword->did_recast && elemental_sword->data_source->flags.can_recast) {
            damaged_set_reset(&elemental_sword->damaged_set);
            elemental_sword->attack_index = elemental_sword->attack_index + 1;
            
            if (elemental_sword->attack_index == MAX_SWING_ANIM_COUNT) {
                elemental_sword->attack_index = 0;
            }

            elemental_sword->has_animation = spell_data_source_request_animation(elemental_sword->data_source, elemental_sword->definition->animation + elemental_sword->attack_index, true);
            elemental_sword->did_recast = false;
            is_attacking = false;
        }
    } else {
        is_active = elemental_sword->animation_time < elemental_sword->definition->free_swing_time;
        is_attacking = true;
        pos = elemental_sword->data_source->staff_pos;
        struct Vector3 up_vec;
        vector3Cross(&elemental_sword->data_source->staff_dir, &gRight, &up_vec);
        vector3Normalize(&up_vec, &up_vec);
        struct Quaternion rotate_amount;
        quatAxisAngle(
            &up_vec, 
            elemental_sword->definition->free_swing_angle + elemental_sword->definition->free_swing_velocity * elemental_sword->animation_time,
            &rotate_amount
        );
        quatMultVector(&rotate_amount, &elemental_sword->data_source->direction, &dir);
        elemental_sword->animation_time += fixed_time_step;
    }

    if (is_attacking) {
        struct Vector3 tip;

        float power_ratio = elemental_sword->power_ratio * attack_index_scale[elemental_sword->attack_index];

        vector3AddScaled(
            &pos, 
            &dir, 
            elemental_sword->definition->sword_length * power_ratio, 
            &tip
        );
        sword_trail_move(elemental_sword->trail, &pos, &tip);
        swing_shape_add(&elemental_sword->swing_shape, &pos, &tip);
        
        damage_source_t damage_source = elemental_sword->definition->damage_source;
        damage_source.amount *= power_ratio;
        health_apply_contact_damage(
            elemental_sword->collider.active_contacts, 
            &damage_source, 
            &elemental_sword->damaged_set
        );
        
        element_sword_check_sound(elemental_sword);
    }

    if (!is_active) {
        spell_event_listener_add(event_listener, SPELL_EVENT_PRIMARY, elemental_sword->data_source, 0.0f);
        spell_event_listener_add(event_listener, SPELL_EVENT_REMOVE_RECAST, NULL, 0.0f);
    }

    return is_active;
}

void elemental_sword_recast(struct elemental_sword* elemental_sword) {
    elemental_sword->did_recast = true;
}