#include "crate.h"

#include "../collision/collision_scene.h"
#include "../collision/shapes/box.h"
#include "../render/render_scene.h"
#include "../time/time.h"
#include "../entity/entity_spawner.h"
#include "../scene/scene.h"
#include "line_mesh.h"
#include "../resource/wav_cache.h"

static wav64_t* slide_sound;
static wav64_t* impact_sound;

static audio_3d_args_t slide_sound_args = {
    .max_volume = 0.4f,
    .min_range = 5.0f,
    .decade_distance = 30.0f,
    .pitch_shift = 1.0f,
    .priority = 1,
};

static audio_3d_args_t impact_sound_args = {
    .max_volume = 1.0f,
    .min_range = 20.0f,
    .decade_distance = 50.0f,
    .pitch_shift = 1.0f,
    .priority = 1,
};

#define SLIDE_SOUND_THRESHOLD 0.1f
#define IMPACT_SOUND_TRESHOLD 0.5f

static struct dynamic_object_type crate_collision_type = {
    .minkowsi_sum = box_minkowski_sum,
    .bounding_box = box_bounding_box,
    .data = {
        .box = {
            .half_size = {0.5f, 0.5f, 0.5f},
        }
    },
    .friction = 0.75f,
    .bounce = 0.0f,
};

void create_snap_to_path(struct crate* crate) {
    if (crate->line_path_spawner == ENTITY_SPAWNER_UNLINKED) {
        return;
    }    

    if (!crate->line_path_id) {
        entity_id id = scene_lookup_entity(current_scene, crate->line_path_spawner);

        if (!id) {
            return;
        }

        crate->line_path_id = id;
    }

    line_mesh_t* mesh = line_mesh_lookup(crate->line_path_id); 

    if (!mesh) {
        crate->line_path_id = 0;
        crate->current_edge = NO_EDGE;
        return;
    }

    line_mesh_constrain_to_mesh(mesh, &crate->transform.position, &crate->dynamic_object.velocity, &crate->current_edge);
}

void crate_update(struct crate* crate) {
    vector3_t last_vel = crate->dynamic_object.velocity;

    create_snap_to_path(crate);

    float prev_horz_mag = vector3MagSqrd2D(&last_vel);
    float horz_mag = vector3MagSqrd2D(&crate->dynamic_object.velocity);

    if (horz_mag > SLIDE_SOUND_THRESHOLD) {
        if (!crate->slide_sound) {
            crate->slide_sound = audio_play_3d(
                slide_sound,
                &crate->transform.position,
                &crate->dynamic_object.velocity,
                &slide_sound_args
            );
        } else {
            audio_update_position(crate->slide_sound, &crate->transform.position, &crate->dynamic_object.velocity);
        }
    } else {
        if (crate->slide_sound) {
            audio_stop(crate->slide_sound);
            crate->slide_sound = 0;
        }

        if (prev_horz_mag > IMPACT_SOUND_TRESHOLD) {
            audio_play_3d(
                impact_sound,
                &crate->transform.position,
                &crate->dynamic_object.velocity,
                &impact_sound_args
            );
        }
    }
}

void crate_init(struct crate* crate, struct crate_definition* definition, entity_id id) {
    transformSaInit(&crate->transform, &definition->position, &definition->rotation, definition->scale);

    renderable_single_axis_init(&crate->renderable, &crate->transform, "rom:/meshes/objects/crate.tmesh");
    dynamic_object_init(
        id, 
        &crate->dynamic_object, 
        &crate_collision_type, 
        COLLISION_LAYER_TANGIBLE | COLLISION_LAYER_LIGHTING_TANGIBLE | COLLISION_LAYER_DAMAGE_ENEMY | COLLISION_LAYER_Z_TARGET,
        &crate->transform.position, 
        &crate->transform.rotation
    );
    crate->dynamic_object.scale = definition->scale;
    crate->dynamic_object.weight_class = WEIGHT_CLASS_HEAVY;
    crate->dynamic_object.skip_mesh_collision = true;

    update_add(crate, (update_callback)crate_update, UPDATE_PRIORITY_SPELLS, UPDATE_LAYER_WORLD);

    render_scene_add_renderable(&crate->renderable, 1.73f);
    collision_scene_add(&crate->dynamic_object);

    crate->line_path_spawner = definition->line_mesh;
    crate->line_path_id = 0;
    crate->current_edge = NO_EDGE;
    crate->slide_sound = 0;
}

void crate_destroy(struct crate* crate) {
    render_scene_remove(&crate->renderable);
    renderable_destroy(&crate->renderable);
    collision_scene_remove(&crate->dynamic_object);
    update_remove(crate);

    if (crate->slide_sound) {
        audio_stop(crate->slide_sound);
    }
}

void crate_common_init() {
    slide_sound = wav_cache_load("rom:/sounds/objects/crate_slide.wav64");
    impact_sound = wav_cache_load("rom:/sounds/objects/crate_impact.wav64");
}

void crate_common_destroy() {
    wav_cache_release(slide_sound);
    wav_cache_release(impact_sound);
}