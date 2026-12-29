#include "generic_actor.h"

#include "../entities/entity_deps.h"
#include "../collision/shapes/sphere.h"

void generic_actor_init(generic_actor_t* generic_actor, struct generic_actor_definition* definition, entity_id entity_id) {
    transformSaInit(&generic_actor->actor.transform, &definition->position, &definition->rotation, 1.0f);

    renderable_single_axis_init(&generic_actor->renderable, &generic_actor->actor.transform, definition->mesh);

    render_scene_add_renderable(&generic_actor->renderable, 3.0f);

    bool has_animations = generic_actor->renderable.mesh_render.armature.bone_count > 0;

    char anim_name[64];
    if (has_animations) {
        filename_replace_ext(anim_name, definition->mesh, ".anim");
    }

    generic_actor->actor_def.eye_level = 1.0f;
    generic_actor->actor_def.move_speed = 1.0f;
    generic_actor->actor_def.run_speed = 2.0f;
    generic_actor->actor_def.run_threshold = 1.5f;
    generic_actor->actor_def.rotate_speed = 1.5f;
    dynamic_object_type_from_shape(&generic_actor->actor_def.collider, &definition->collider);
    generic_actor->actor_def.collision_layers = COLLISION_LAYER_TANGIBLE;
    generic_actor->actor_def.collision_group = 0;

    cutscene_actor_init(
        &generic_actor->actor, 
        &generic_actor->actor_def, 
        entity_id, 
        &generic_actor->actor.transform, 
        &generic_actor->renderable.mesh_render.armature,
        has_animations ? anim_name : NULL
    );
}

void generic_actor_destroy(generic_actor_t* generic_actor, struct generic_actor_definition* definition) {
    cutscene_actor_destroy(&generic_actor->actor);
    render_scene_remove(&generic_actor->renderable);
    renderable_destroy(&generic_actor->renderable);
}

void generic_actor_common_init() {

}

void generic_actor_common_destroy() {

}
