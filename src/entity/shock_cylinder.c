#include "shock_cylinder.h"

#include "../collision/shapes/cylinder.h"

#define SHOCK_TIME          1.2f
#define DAMAGE_PER_SECOND   20.0f

static dynamic_object_type_t cylinder_shape = {
    CYLINDER_COLLIDER(1.0f, 1.0f),
};

void shock_cylinder_destroy(shock_cylinder_t* shock) {
    render_scene_remove(&shock->renderable);
    renderable_destroy(&shock->renderable);

    collision_scene_remove(&shock->collider);

    update_remove(shock);
}

void shock_cylinder_update(void* data) {
    shock_cylinder_t* shock = (shock_cylinder_t*)data;

    shock->timer -= scaled_time_step;

    if (shock->timer < 0.0f) {
        shock_cylinder_destroy(shock);
        return;
    }
    damage_source_t damage_source = {
        .type = DAMAGE_TYPE_LIGHTING,
        .amount = DAMAGE_PER_SECOND * scaled_time_step,
        .knockback_strength = 0.0f,
    };

    health_apply_contact_damage(shock->collider.active_contacts, &damage_source, NULL);
}

shock_cylinder_t* shock_cylinder_new(vector3_t* position, float scale, uint16_t collision_layers, uint16_t collision_group) {
    entity_id id = entity_id_new();

    shock_cylinder_t* result = malloc(sizeof(shock_cylinder_t));

    if (!result) {
        return NULL;
    }

    transformSaInit(&result->transform, position, &gRight2, scale);
    renderable_single_axis_init(&result->renderable, &result->transform, "rom:/meshes/enemies/shock_cylinder.tmesh");
    render_scene_add_renderable(&result->renderable, 0.0f);

    dynamic_object_init(id, &result->collider, &cylinder_shape, collision_layers, &result->transform.position, NULL);
    result->collider.is_fixed = true;
    result->collider.collision_group = collision_group;
    result->collider.scale = scale;
    dynamic_object_wake(&result->collider);

    collision_scene_add(&result->collider);

    update_add(result, shock_cylinder_update, UPDATE_PRIORITY_EFFECTS, UPDATE_LAYER_WORLD);

    result->timer = SHOCK_TIME;

    return result;
}