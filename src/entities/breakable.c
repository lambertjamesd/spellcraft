#include "breakable.h"

#include "../collision/shapes/cylinder.h"
#include "../entity/entity_spawner.h"
#include "../math/mathf.h"
#include "../resource/wav_cache.h"

struct breakable_type_def {
    const char* mesh_name;
    const char* break_mesh;
    const char* break_animations;
    const char* break_sound;
    float health;
    dynamic_object_type_t collider;
    uint8_t weight;
    uint8_t can_pickup;
};

typedef struct breakable_type_def breakable_type_def_t;

#define SHARD_FLY_TIME      1.0f
#define SHARD_SCALE_TIME    0.5f
#define HORZ_SHARD_VEL      (2.0f * MODEL_SCALE)
#define ANGULAR_VEL         7.0f

static breakable_type_def_t breakable_definitions[BREAKABLE_TYPE_COUNT] = {
    [BREAKABLE_FIRE_POT_MED] = {
        .mesh_name = "rom:/meshes/breakables/fire_pot_med.tmesh",
        .break_mesh = "rom:/meshes/breakables/fire_pot_med_break.tmesh",
        .break_animations = "rom:/meshes/breakables/fire_pot_med_break.anim",
        .break_sound = "rom:/sounds/objects/pot_break.wav64",

        .health = 10.0f,

        .collider = {
            CYLINDER_COLLIDER(0.5f, 0.5f),
            .center = {0.0f, 0.5f, 0.0f},
            .friction = 0.9f,
            .bounce = 0.1f,
        },

        .weight = WEIGHT_CLASS_HEAVY,
        .can_pickup = true,
    }
};


static audio_3d_args_t break_sound_args = {
    .max_volume = 0.25f,
    .min_range = 10.0f,
    .decade_distance = 10.0f,
    .pitch_shift = 1.0f,
    .priority = 1,
};

void breakable_shard_update(breakable_shard_t* shard, float scale_lerp) {
    vector3AddScaled(&shard->transform->position, &shard->velocity, fixed_time_step, &shard->transform->position);
    quatApplyAngularVelocity(&shard->transform->rotation, &shard->angular_velocity, fixed_time_step, &shard->transform->rotation);
    vector3Scale(&shard->start_scale, &shard->transform->scale, scale_lerp);
}

void breakable_launch_shards(breakable_t* breakable) {
    if (!breakable->break_effect_mesh->armature.bone_count) {
        return;
    }

    breakable->break_timer = SHARD_FLY_TIME;

    armature_definition_t* def = &breakable->break_effect_mesh->armature;

    uint8_t shard_count = 0;

    for (int i = 0; i < def->bone_count; i += 1) {
        if (def->parent_linkage[i] == NO_BONE_PARENT) {
            shard_count += 1;
        }
    }

    breakable->shard_count = shard_count;
    breakable->shards = malloc(sizeof(breakable_shard_t) * shard_count);

    breakable_shard_t* shard = breakable->shards;

    for (int i = 0; i < def->bone_count; i += 1) {
        if (def->parent_linkage[i] == NO_BONE_PARENT) {
            shard->transform = &breakable->renderable.mesh_render.armature.pose[i];
            shard->start_scale = shard->transform->scale;
            shard->velocity = (vector3_t){
                randomInRangef(-HORZ_SHARD_VEL, HORZ_SHARD_VEL),
                HORZ_SHARD_VEL,
                randomInRangef(-HORZ_SHARD_VEL, HORZ_SHARD_VEL),
            };
            shard->angular_velocity = (vector3_t){
                randomInRangef(-ANGULAR_VEL, ANGULAR_VEL),
                randomInRangef(-ANGULAR_VEL, ANGULAR_VEL),
                randomInRangef(-ANGULAR_VEL, ANGULAR_VEL),
            },
            
            shard += 1;
        }
    }
}

void breakable_update(void* data) {
    breakable_t* breakable = (breakable_t*)data;

    // animator_update(&breakable->animator, fixed_time_step);

    if (breakable->interactable.flags.thrown && breakable->collider.active_contacts && breakable->collider.active_contacts->other_object != ENTITY_ID_PLAYER) {
        health_damage_all(&breakable->health);
    }

    if (breakable->is_breaking) {
        if (breakable->break_timer <= 0.0f) {
            if (!audio_is_playing(breakable->audio_id)) {
                entity_despawn(breakable->collider.entity_id);
            }
        } else {
            breakable->break_timer -= fixed_time_step;

            float scale_lerp = 1.0f;

            if (breakable->break_timer < SHARD_SCALE_TIME) {
                scale_lerp = breakable->break_timer * (1.0f / SHARD_SCALE_TIME);
            }

            for (int i = 0; i < breakable->shard_count; i += 1) {
                breakable_shard_update(&breakable->shards[i], scale_lerp);
            }
        }
    } else {
        if (!health_is_alive(&breakable->health)) {
            breakable->is_breaking = true;
            breakable->interactable.interact_type = INTERACT_TYPE_NONE;
            breakable->collider.collision_layers = 0;

            if (breakable->break_effect_mesh) {                
                renderable_set_mesh_direct(&breakable->renderable, breakable->break_effect_mesh);
                breakable->break_timer = SHARD_FLY_TIME;
                break_sound_args.pitch_shift = randomInRangef(0.8f, 1.2f);
                breakable->audio_id = breakable->break_sound ? 
                    audio_play_3d(
                        breakable->break_sound, 
                        &breakable->transform.position, 
                        NULL, 
                        &break_sound_args
                    ) : 0;
                breakable_launch_shards(breakable);
                dynamic_object_wake(&breakable->collider);
            }
        }
    }
}

void breakable_init(breakable_t* breakable, struct breakable_definition* definition, entity_id entity_id) {
    transformSaInit(&breakable->transform, &definition->position, &definition->rotation, 1.0f);
    
    assert(definition->breakable_type >= 0 && definition->breakable_type < BREAKABLE_TYPE_COUNT);
    breakable_type_def_t* breakable_def = &breakable_definitions[definition->breakable_type];

    breakable->mesh = tmesh_cache_load(breakable_def->mesh_name);
    breakable->break_effect_mesh = breakable_def->break_mesh ? tmesh_cache_load(breakable_def->break_mesh) : NULL;
    breakable->break_animations = breakable_def->break_animations ? animation_cache_load(breakable_def->break_animations) : NULL;
    render_scene_init_add_renderable(&breakable->renderable, &breakable->transform, breakable->mesh, 0.0f);
    animator_init(&breakable->animator, NULL);
    animator_set_pos(&breakable->animator, &breakable->transform.position, NULL);

    health_init(&breakable->health, entity_id, breakable_def->health);

    dynamic_object_init(
        entity_id, 
        &breakable->collider, 
        &breakable_def->collider, 
        COLLISION_LAYER_TANGIBLE | COLLISION_LAYER_DAMAGE_ENEMY, 
        &breakable->transform.position, 
        &breakable->transform.rotation
    );
    breakable->collider.weight_class = breakable_def->weight;

    collision_scene_add(&breakable->collider);

    update_add(breakable, breakable_update, UPDATE_PRIORITY_EFFECTS, UPDATE_LAYER_WORLD);

    breakable->is_breaking = false;
    breakable->shards = NULL;
    breakable->break_timer = 0.0f;
    breakable->break_sound = breakable_def ? wav_cache_load(breakable_def->break_sound) : NULL;
    breakable->audio_id = 0;

    interactable_init(&breakable->interactable, entity_id, breakable_def->can_pickup ? INTERACT_TYPE_PICKUP : INTERACTION_NONE, NULL, NULL);
}

void breakable_destroy(breakable_t* breakable, struct breakable_definition* definition) {
    render_scene_remove_renderable(&breakable->renderable);
    collision_scene_remove(&breakable->collider);
    health_destroy(&breakable->health);
    update_remove(breakable);
    animator_destroy(&breakable->animator);
    interactable_destroy(&breakable->interactable);

    tmesh_cache_release(breakable->mesh);

    if (breakable->break_effect_mesh) {
        tmesh_cache_release(breakable->break_effect_mesh);
    }
    
    if (breakable->break_animations) {
        animation_cache_release(breakable->break_animations);
    }

    if (breakable->shards) {
        free(breakable->shards);
        breakable->shards = NULL;
    }

    if (breakable->break_sound) {
        wav_cache_release(breakable->break_sound);
    }
}

void breakable_common_init() {

}

void breakable_common_destroy() {

}
