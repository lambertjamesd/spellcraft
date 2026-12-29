#ifndef __TEST_ENTITY_TEST_H__
#define __TEST_ENTITY_TEST_H__

#include "framework_test.h"
#include "../scene/scene_definition.h"

void test_entity_cleanup_raw(struct test_context* t, enum entity_type_id type, void* definition, const char* location);

// spawns an entity using definition, despawns it, and fails the test if
//  - any resource is still in a resource cache
//  - the heap usage isn't the same as it was before spawning
//  - the entity is still registered as an interactable or for collision
//
// the current test scene is unloaded and the resource caches are emptied first.
// Global assets, such as spell_assets, are not loaded while the entity exists
// but they are loaded again before this returns
#define test_entity_cleanup(t, type, definition) test_entity_cleanup_raw(t, type, definition, __FILE__ ":" STRINGIZE(__LINE__))

// for definitions that use SCENE_VARIABLE_FLAG. Unloads the current test scene
// and uses zeroed scene variables until the end of the test
void test_use_scene_variables(struct test_context* t);

#endif
