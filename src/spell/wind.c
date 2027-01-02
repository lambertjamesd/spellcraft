#include "wind.h"

#include "../render/render_scene.h"
#include "../time/time.h"
#include "../collision/shapes/cylinder_horz.h"
#include "../collision/shapes/cylinder.h"
#include "../entity/entity_id.h"
#include "../collision/collision_scene.h"
#include "../resource/animation_cache.h"
#include "assets.h"

#define WIND_SPEED      16.0f
#define WIND_ACCEL      10.0f

static struct wind_definition wind_definitions[] = {
    [ELEMENT_TYPE_NONE] = {
        .push = {
            .acceleration = 10.0f,
            .top_speed = 16.0f,
            .time = 0.0f,
            .bursty = false,
        },
        .base_scale = 1.0f,
    },
    [ELEMENT_TYPE_FIRE] = {
        .push = {
            .acceleration = 16.0f,
            .top_speed = 10.0f,
            .time = 0.0f,
            .bursty = false,
        },
        .base_scale = 1.0f,
    },
    [ELEMENT_TYPE_WATER] = {
        .push = {
            .acceleration = 16.0f,
            .top_speed = 10.0f,
            .time = 0.0f,
            .bursty = false,
        },
        .base_scale = 1.0f,
        .pull = true,
    },
    [ELEMENT_TYPE_LIGHTNING] = {
        .push = {
            .acceleration = 0.0f,
            .top_speed = 100.0f,
            .time = 0.1f,
            .bursty = true,
            .lightning = true,
        },
        .base_scale = 1.0f,
        .lightning = true,
    },
};

static struct wind_definition wind_sphere_definitions[] = {
    [ELEMENT_TYPE_NONE] = {
        .push = {
            .acceleration = 10.0f,
            .top_speed = 16.0f,
            .time = 0.0f,
        },
        .base_scale = 1.0f,
        .sphere = true,
    },
    [ELEMENT_TYPE_FIRE] = {
        .push = {
            .acceleration = 0.0f,
            .top_speed = 10.0f,
            .time = 0.5f,
            .bursty = true,
        },
        .base_scale = 1.0f,
        .sphere = true,
    },
    [ELEMENT_TYPE_WATER] = {
        .push = {
            .acceleration = 16.0f,
            .top_speed = 10.0f,
            .time = 0.0f,
        },
        .base_scale = 1.0f,
        .sphere = true,
        .pull = true,
    },
    [ELEMENT_TYPE_LIGHTNING] = {
        .push = {
            .acceleration = 0.0f,
            .top_speed = 100.0f,
            .time = 0.1f,
            .bursty = true,
            .lightning = true,
        },
        .base_scale = 1.0f,
        .sphere = true,
        .lightning = true,
    },
};

static audio_3d_args_t wind_sound_args = {
    .max_volume = 0.25f,
    .min_range = 10.0f,
    .decade_distance = 10.0f,
    .pitch_shift = 1.0f,
    .priority = 1,
};

static struct dynamic_object_type wind_collider = {
    .minkowsi_sum = cylinder_horz_minkowski_sum,
    .bounding_box = cylinder_horz_bounding_box,
    .data = {
        .cylinder = {
            .radius = 1.0f,
            .half_height = 2.0f,
        }
    }
};

static struct dynamic_object_type wind_collider_sphere = {
    .minkowsi_sum = cylinder_minkowski_sum,
    .bounding_box = cylinder_bounding_box,
    .data = {
        .cylinder = {
            .radius = 2.0f,
            .half_height = 1.0f,
        }
    }
};

void wind_apply_transform(struct wind* wind) {
    if (wind->definition->sphere) {
        spell_data_source_apply_transform_sa(wind->data_source, SPELL_CAST_SOURCE_CENTER, &wind->transform);
    } else {
        spell_data_source_apply_transform_sa(wind->data_source, SPELL_CAST_SOURCE_STAFF, &wind->transform);
    }
}

void wind_activate(struct wind* wind) {
    assert(!wind->is_casting);
    wind->is_casting = true;

    wind_apply_transform(wind);
    renderable_single_axis_init(&wind->renderable, &wind->transform, wind->definition->sphere ? "rom:/meshes/spell/wind_sphere.tmesh" : "rom:/meshes/spell/wind.tmesh");

    render_scene_add_renderable(&wind->renderable, 0.0f);
    animator_init(&wind->animator, wind->renderable.mesh_render.armature.definition);
    animator_set_pos(&wind->animator, &wind->transform.position, NULL);
    renderable_set_animator(&wind->renderable, &wind->animator);

    wind->animations = wind->definition->sphere ? NULL : animation_cache_load("rom:/meshes/spell/wind.anim");

    animator_run_clip(&wind->animator, animation_set_find_clip(wind->animations, "alpha_fade_in"), 0.0f, false);

    dynamic_object_init(
        wind->id, 
        &wind->dynamic_object, 
        wind->definition->sphere ? &wind_collider_sphere : &wind_collider, 
        COLLISION_LAYER_DAMAGE_ENEMY | COLLISION_LAYER_TANGIBLE | COLLISION_LAYER_LIGHTING_TANGIBLE, 
        &wind->transform.position, 
        &wind->transform.rotation
    );
    dynamic_object_wake(&wind->dynamic_object);

    wind->dynamic_object.trigger_type = TRIGGER_TYPE_BASIC;
    wind->dynamic_object.collision_group = wind->data_source->target;

    if (!wind->definition->sphere) {
        wind->dynamic_object.type->center = (struct Vector3){
            .x = 0.0f,
            .y = 0.0f,
            .z = wind_collider.data.cylinder.half_height,
        };
    }

    dynamic_object_recalc_bb(&wind->dynamic_object);

    collision_scene_add(&wind->dynamic_object);
}

void wind_init(struct wind* wind, struct spell_data_source* source, struct spell_event_options event_options, struct wind_definition* effect_definition) {
    wind->id = entity_id_new();
    wind->definition = effect_definition;
    wind->push_timer = effect_definition->push.time;
    wind->did_burst = false;
    wind->is_casting = false;
    wind->data_source = spell_data_source_retain(source);

    wind->renderable.mesh_render.armature.bone_count = 0;
    
    wind->loop_sound = audio_play_3d(spell_assets_get()->spell_sounds[SPELL_SOUND_WIND_PUSH_LOOP], &wind->data_source->position, NULL, &wind_sound_args);

    animator_init(&wind->animator, NULL);
    wind->animations = NULL;

    if (!spell_data_source_request_animation(source, SPELL_ANIMATION_CAST_FORWARD, false)) {
        wind_activate(wind);
    }
}

void wind_apply_push_velocity_with_dir(struct wind_definition* definition, struct dynamic_object* obj, struct Vector3* wind_direction)  {
    if (definition->pull) {
        vector3Negate(wind_direction, wind_direction);
    }

    single_push_apply_velocity_with_dir(&definition->push, obj, wind_direction);
    dynamic_object_wake(obj);

    // if (!definition->lightning && obj->has_gravity) {
    //     obj->velocity.y -= fixed_time_step * GRAVITY_CONSTANT;
    // }
}

void wind_apply_push_velocity(struct wind* wind) {
    struct Vector3 wind_direction;
    vector2ToLookDir(&wind->transform.rotation, &wind_direction);

    for (
        struct contact* contact = wind->dynamic_object.active_contacts; 
        contact; 
        contact = contact->next) {
        struct dynamic_object* obj = collision_scene_find_object(contact->other_object);

        if (!obj) {
            continue;
        }

        wind_apply_push_velocity_with_dir(wind->definition, obj, &wind_direction);
    }
}

void wind_apply_sphere_push_velocity(struct wind* wind) {
    for (
        struct contact* contact = wind->dynamic_object.active_contacts; 
        contact; 
        contact = contact->next) {
        struct dynamic_object* obj = collision_scene_find_object(contact->other_object);

        if (!obj) {
            continue;
        }
        struct Vector3 wind_direction;
        vector3Sub(obj->position, &wind->transform.position, &wind_direction);
        wind_direction.y = 0.0f;
        vector3Normalize(&wind_direction, &wind_direction);

        wind_apply_push_velocity_with_dir(wind->definition, obj, &wind_direction);
    }
}

void wind_destroy(struct wind* wind) {
    spell_data_source_cancel_animation(wind->data_source);
    spell_data_source_release(wind->data_source);
    animator_destroy(&wind->animator);

    if (wind->is_casting) {
        renderable_destroy(&wind->renderable);
        render_scene_remove(&wind->renderable);
        collision_scene_remove(&wind->dynamic_object);
    }
    
    if (wind->animations) {
        animation_cache_release(wind->animations);
    }

    if (wind->loop_sound) {
        audio_stop(wind->loop_sound);
        audio_play_3d(spell_assets_get()->spell_sounds[SPELL_SOUND_WIND_PUSH_FINISH], &wind->data_source->position, NULL, &wind_sound_args);
    }
}

bool wind_update_burst(struct wind* wind, struct spell_event_listener* event_listener, struct spell_sources* spell_sources) {
    if (!wind->did_burst) {
        struct contact* contact = wind->dynamic_object.active_contacts;

        if (contact) {
            wind->did_burst = true;

            struct Vector3 wind_direction;
            if (!wind->definition->sphere) {
                vector2ToLookDir(&wind->transform.rotation, &wind_direction);
            }
    
            for (; contact; contact = contact->next) {
                if (wind->definition->sphere) {
                    struct dynamic_object* obj = collision_scene_find_object(contact->other_object);

                    if (!obj) {
                        continue;
                    }

                    vector3Sub(obj->position, &wind->transform.position, &wind_direction);
                    wind_direction.y = 0.0f;
                    vector3Normalize(&wind_direction, &wind_direction);
                }

                single_push_new(contact->other_object, &wind_direction, &wind->definition->push);
            }
        }
    }

    wind->push_timer -= fixed_time_step;

    return wind->push_timer > 0.0f || wind->data_source->flags.cast_held;
}

bool wind_update_persistant(struct wind* wind, struct spell_event_listener* event_listener, struct spell_sources* spell_sources) {
    if (wind->definition->sphere) {
        wind_apply_sphere_push_velocity(wind);
    } else {
        wind_apply_push_velocity(wind);
    }

    if (wind->data_source->flags.cast_held) {
        spell_data_source_request_animation(wind->data_source, SPELL_ANIMATION_CAST_FORWARD_HOLD, false);
    } else {
        spell_data_source_cancel_animation(wind->data_source);
    }

    return wind->data_source->flags.cast_held;
}

bool wind_update(struct wind* wind, struct spell_event_listener* event_listener, struct spell_sources* spell_sources) {
    animator_update(&wind->animator, scaled_time_step);

    if (!wind->is_casting) {
        if (wind->data_source->flags.cast_state == SPELL_CAST_STATE_ACTIVE) {
            wind_activate(wind);
        }

        return wind->data_source->flags.is_animating;
    }
    dynamic_object_wake(&wind->dynamic_object);

    if (wind->definition->push.bursty) {
        return wind_update_burst(wind, event_listener, spell_sources);
    } else {
        return wind_update_persistant(wind, event_listener, spell_sources);
    }
}

struct wind_definition* wind_lookup_definition(enum element_type element, bool has_ground) {
    return has_ground ? &wind_sphere_definitions[element] : &wind_definitions[element];
}