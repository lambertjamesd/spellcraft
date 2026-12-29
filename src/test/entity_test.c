#include "entity_test.h"

#include <stdio.h>
#include <string.h>
#include "../collision/collision_scene.h"
#include "../cutscene/expression_evaluate.h"
#include "../effects/assets.h"
#include "../entity/entity_spawner.h"
#include "../entity/interactable.h"
#include "../menu/menu_common.h"
#include "../objects/assets.h"
#include "../resource/resource_cache.h"
#include "../spell/assets.h"

extern struct resource_cache tmesh_resource_cache;
extern struct resource_cache material_resource_cache;
extern struct resource_cache sprite_resource_cache;
extern struct resource_cache animation_resource_cache;
extern struct resource_cache wav_resource_cache;

struct test_named_cache {
    const char* name;
    resource_cache_t* cache;
};

// caches that hold references to resources in other caches come first
static struct test_named_cache test_resource_caches[] = {
    {"tmesh", &tmesh_resource_cache},
    {"material", &material_resource_cache},
    {"sprite", &sprite_resource_cache},
    {"animation", &animation_resource_cache},
    {"wav", &wav_resource_cache},
};

#define RESOURCE_CACHE_COUNT    (sizeof(test_resource_caches) / sizeof(*test_resource_caches))

static void test_global_assets_init() {
    spell_assets_init();
    effect_assets_init();
    object_assets_init();
    menu_common_init();
}

static void test_global_assets_destroy() {
    spell_assets_destroy();
    effect_assets_destroy();
    object_assets_destroy();
    menu_common_destroy();
}

// returns the number of resources that are still loaded
static int test_report_loaded_resources() {
    int result = 0;

    // released resources stay in the cache until the RSP is done with them
    resource_cache_flush();

    for (int i = 0; i < RESOURCE_CACHE_COUNT; i += 1) {
        resource_cache_t* cache = test_resource_caches[i].cache;

        for (int entry = 0; entry < cache->entry_count; entry += 1) {
            test_logf(
                "    %s still loaded %s references %d\n", 
                test_resource_caches[i].name, 
                cache->entries[entry].filename, 
                cache->entries[entry].reference_count
            );
        }

        result += cache->entry_count;
    }

    return result;
}

static void test_reset_resource_caches() {
    for (int i = 0; i < RESOURCE_CACHE_COUNT; i += 1) {
        resource_cache_reset(test_resource_caches[i].cache);
    }

    // run any frees that were deferred while resetting
    rspq_wait();
}

static int test_heap_used() {
    heap_stats_t stats;
    sys_get_heap_stats(&stats);
    return stats.used;
}

static void test_clear_scene_variables(void* data) {
    expression_set_scene_variables(NULL);
}

void test_use_scene_variables(struct test_context* t) {
    static uint32_t scene_variables[4];
    memset(scene_variables, 0, sizeof(scene_variables));

    // unloading a scene clears the scene variables, so do that first
    test_unload_scene();
    test_defer_call(t, test_clear_scene_variables, NULL);
    expression_set_scene_variables(scene_variables);
}

void test_entity_cleanup_raw(struct test_context* t, enum entity_type_id type, void* definition, const char* location) {
    test_unload_scene();
    test_global_assets_destroy();

    if (test_report_loaded_resources()) {
        test_logf("    the resources above were leaked before this test\n");
    }

    // the first time an entity is spawned can allocate memory that is kept 
    // around on purpose, such as growing the list of update callbacks
    entity_despawn(entity_spawn(type, definition));
    test_reset_resource_caches();

    int heap_before = test_heap_used();

    entity_id id = entity_spawn(type, definition);
    bool did_spawn = entity_get(id) != NULL;
    bool did_despawn = entity_despawn(id);

    bool has_interactable = interactable_get(id) != NULL;
    bool has_collider = collision_scene_find_object(id) != NULL || collision_scene_find_trigger(id) != NULL;
    int loaded_resources = test_report_loaded_resources();

    test_reset_resource_caches();

    int leaked_bytes = test_heap_used() - heap_before;

    // don't let pointers to the freed entity break the tests that run after
    // this one
    if (has_interactable) {
        interactable_reset();
    }
    if (has_collider) {
        collision_scene_reset();
    }

    // failing a test jumps out of this function so
    // put everything back before checking the results
    test_global_assets_init();

    const char* name = entity_def_get(type)->name;

    if (!did_spawn || !did_despawn) {
        test_logf("    %s could not be spawned and despawned\n", name);
    }
    if (loaded_resources) {
        test_logf("    %s did not release %d resources\n", name, loaded_resources);
    }
    if (leaked_bytes) {
        test_logf("    %s leaked %d bytes\n", name, leaked_bytes);
    }
    if (has_interactable) {
        test_logf("    %s did not call interactable_destroy\n", name);
    }
    if (has_collider) {
        test_logf("    %s is still in the collision scene\n", name);
    }

    if (!did_spawn || !did_despawn || loaded_resources || leaked_bytes || has_interactable || has_collider) {
        test_fatal_raw(t, "entity did not clean up", location);
    }
}
