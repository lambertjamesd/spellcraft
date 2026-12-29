#include "../test/entity_test.h"

TEST(test_npc_cleanup) {
    struct npc_definition definition = {
        .position = {0.0f, 0.0f, 0.0f},
        .rotation = {1.0f, 0.0f},
        .npc_type = NPC_TYPE_MENTOR,
        .dialog = "",
    };
    test_entity_cleanup(t, ENTITY_TYPE_npc, &definition);
}

// an npc with dialog also loads a cutscene and can be interacted with
TEST(test_npc_dialog_cleanup) {
    struct npc_definition definition = {
        .position = {0.0f, 0.0f, 0.0f},
        .rotation = {1.0f, 0.0f},
        .npc_type = NPC_TYPE_MENTOR,
        .dialog = "rom:/scripts/test/fn_call_test.script",
    };
    test_entity_cleanup(t, ENTITY_TYPE_npc, &definition);
}
