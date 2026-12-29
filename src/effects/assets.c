#include "assets.h"

#include "../resource/tmesh_cache.h"

static struct effect_assets assets;

void effect_assets_init() {
    assets.drop_shadow = tmesh_cache_load("rom:/meshes/effects/drop-shadow.tmesh");

    assets.hit_effect = tmesh_cache_load("rom:/meshes/effects/hit_effect.tmesh");
}

void effect_assets_destroy() {
    tmesh_cache_release(assets.drop_shadow);
    tmesh_cache_release(assets.hit_effect);

    assets = (struct effect_assets){};
}

struct effect_assets* effect_assets_get() {
    return &assets;
}