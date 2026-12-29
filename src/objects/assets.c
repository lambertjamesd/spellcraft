#include "assets.h"

#include "../resource/tmesh_cache.h"

static struct object_assets object_assets;

void object_assets_init() {
    object_assets.mana_gem_mesh = tmesh_cache_load("rom:/meshes/objects/mana_gem.tmesh");
}

void object_assets_destroy() {
    tmesh_cache_release(object_assets.mana_gem_mesh);

    object_assets = (struct object_assets){};
}

struct object_assets* object_assets_get() {
    return &object_assets;
}