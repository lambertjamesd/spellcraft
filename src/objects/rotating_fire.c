#include "rotating_fire.h"

#include "../render/render_scene.h"
#include "../collision/shapes/box.h"
#include "../collision/collision_scene.h"

void rotating_fire_update(void* data) {
	rotating_fire_t* fire = (rotating_fire_t*)data;

	vector2ComplexFromAngle(game_time * 2.0f, &fire->transform.rotation);
};

void rotating_fire_init(rotating_fire_t* fire, struct rotating_fire_definition* fire_definition, entity_id entity_id) {
    transformSaInit(&fire->transform, &fire_definition->position, &fire_definition->rotation, 1.0f);
    renderable_single_axis_init(&fire->renderable, &fire->transform, "rom:/meshes/objects/rotating_fire.tmesh");
	
    render_scene_add_renderable(&fire->renderable, 1.0f);

    update_add(fire, rotating_fire_update, UPDATE_PRIORITY_PHYICS, UPDATE_LAYER_WORLD);
}

void rotating_fire_destroy(rotating_fire_t* rotating_fire) {
    renderable_destroy(&rotating_fire->renderable);
    render_scene_remove(&rotating_fire->renderable);
    collision_scene_remove(&rotating_fire->dynamic_object);
	update_remove(rotating_fire);
}

void rotating_fire_common_init() {

}

void rotating_fire_common_destroy() {

}