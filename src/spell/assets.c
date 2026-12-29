#include "assets.h"

#include <string.h>

#include "../resource/tmesh_cache.h"
#include "../resource/material_cache.h"
#include "../resource/animation_cache.h"
#include "../resource/wav_cache.h"

static struct spell_assets assets;

void spell_assets_init() {
    assets.projectile_mesh = tmesh_cache_load("rom:/meshes/spell/rock.tmesh");
    assets.projectile_ice_mesh = tmesh_cache_load("rom:/meshes/spell/ice_ball.tmesh");
    assets.projectile_appear = tmesh_cache_load("rom:/meshes/spell/rock_spawn.tmesh");
    assets.sheild_mesh = tmesh_cache_load("rom:/meshes/spell/rock_shield.tmesh");

    assets.projectile_animations = animation_cache_load("rom:/meshes/spell/rock_spawn.anim");
    assets.projectile_appear_clip = animation_set_find_clip(assets.projectile_animations, "appear");

    assets.fire_particle_mesh = material_cache_load("rom:/materials/spell/fire_particle.mat");
    assets.ice_particle_mesh = material_cache_load("rom:/materials/spell/ice_particle.mat");
    assets.dash_trail_material = material_cache_load("rom:/materials/spell/dash_trail.mat");
    assets.sword_trail_material = material_cache_load("rom:/materials/spell/firetrail.mat");

    assets.ice_material = material_cache_load("rom:/materials/objects/ice.mat");

    assets.shock_material = material_cache_load("rom:/materials/objects/shock.mat");

    assets.fire_sword_sound[0] = wav_cache_load("rom:/sounds/spells/fire_sword_0.wav64");
    assets.fire_sword_sound[1] = wav_cache_load("rom:/sounds/spells/fire_sword_1.wav64");
    assets.fire_sword_sound[2] = wav_cache_load("rom:/sounds/spells/fire_sword_2.wav64");

    assets.fire_around_mesh = tmesh_cache_load("rom:/meshes/spell/fire_sphere.tmesh");
    assets.fire_sweep_mesh = tmesh_cache_load("rom:/meshes/spell/flame_sweep.tmesh");
    assets.fire_push_mesh = tmesh_cache_load("rom:/meshes/spell/fire.tmesh");

    assets.ice_around_mesh = tmesh_cache_load("rom:/meshes/spell/ice_sphere.tmesh");
    assets.ice_sweep_mesh = tmesh_cache_load("rom:/meshes/spell/ice_sweep.tmesh");
    assets.ice_push_mesh = tmesh_cache_load("rom:/meshes/spell/ice_push.tmesh");

    assets.flame_mesh = tmesh_cache_load("rom:/meshes/objects/torch_flame.tmesh");

    assets.lightning_around_mesh = tmesh_cache_load("rom:/meshes/spell/lightning_ball.tmesh");
    assets.lightning_mesh = tmesh_cache_load("rom:/meshes/spell/lightning.tmesh");
    assets.lightning_strike = tmesh_cache_load("rom:/meshes/spell/lightning-strike.tmesh");
    assets.lightning_cloud = tmesh_cache_load("rom:/meshes/spell/lightning-cloud.tmesh");
    assets.lightning_impact = tmesh_cache_load("rom:/meshes/spell/lightning-impact.tmesh");
    assets.thunder_cloud = material_cache_load("rom:/materials/spell/lightning_cloud.mat");

    assets.spell_symbols = material_cache_load("rom:/materials/spell/symbols.mat");

    assets.fire_sprite = tmesh_cache_load("rom:/meshes/spell/fire_sprite.tmesh");

    assets.water_around_mesh = tmesh_cache_load("rom:/meshes/spell/water_sphere.tmesh");

    assets.water_spray_mesh = tmesh_cache_load("rom:/meshes/spell/water_spray.tmesh");

    assets.heal_aoe_mesh = tmesh_cache_load("rom:/meshes/spell/heal_aeo.tmesh");
    assets.life_sprite = tmesh_cache_load("rom:/meshes/spell/life_sprite.tmesh");

    assets.fire_sword = tmesh_cache_load("rom:/meshes/spell/fire_sword.tmesh");
    assets.ice_sword = tmesh_cache_load("rom:/meshes/spell/ice_sword.tmesh");
}

void spell_assets_destroy() {
    tmesh_cache_release(assets.projectile_mesh);
    tmesh_cache_release(assets.projectile_ice_mesh);
    tmesh_cache_release(assets.projectile_appear);
    tmesh_cache_release(assets.sheild_mesh);

    animation_cache_release(assets.projectile_animations);

    material_cache_release(assets.fire_particle_mesh);
    material_cache_release(assets.ice_particle_mesh);
    material_cache_release(assets.dash_trail_material);
    material_cache_release(assets.sword_trail_material);

    material_cache_release(assets.ice_material);

    material_cache_release(assets.shock_material);

    wav_cache_release(assets.fire_sword_sound[0]);
    wav_cache_release(assets.fire_sword_sound[1]);
    wav_cache_release(assets.fire_sword_sound[2]);

    tmesh_cache_release(assets.fire_around_mesh);
    tmesh_cache_release(assets.fire_sweep_mesh);
    tmesh_cache_release(assets.fire_push_mesh);

    tmesh_cache_release(assets.ice_around_mesh);
    tmesh_cache_release(assets.ice_sweep_mesh);
    tmesh_cache_release(assets.ice_push_mesh);

    tmesh_cache_release(assets.flame_mesh);

    tmesh_cache_release(assets.lightning_around_mesh);
    tmesh_cache_release(assets.lightning_mesh);
    tmesh_cache_release(assets.lightning_strike);
    tmesh_cache_release(assets.lightning_cloud);
    tmesh_cache_release(assets.lightning_impact);
    material_cache_release(assets.thunder_cloud);

    material_cache_release(assets.spell_symbols);

    tmesh_cache_release(assets.fire_sprite);

    tmesh_cache_release(assets.water_around_mesh);

    tmesh_cache_release(assets.water_spray_mesh);

    tmesh_cache_release(assets.heal_aoe_mesh);
    tmesh_cache_release(assets.life_sprite);

    tmesh_cache_release(assets.fire_sword);
    tmesh_cache_release(assets.ice_sword);

    // don't leave dangling pointers behind
    memset(&assets, 0, sizeof(assets));
}

struct spell_assets* spell_assets_get() {
    return &assets;
}