#include "show_item.h"

#include "../time/time.h"
#include "../menu/menu_common.h"
#include "../math/mathf.h"
#include "../resource/material_cache.h"
#include "../player/inventory.h"
#include "../menu/menu_rendering.h"
#include "../effects/item_get_cutscene.h"
#include "../render/render_scene.h"

#define RUNE_SHOW_TIME              3.0f
#define RUNE_FADE_TIME              0.25f
#define RUNE_FLASH_TIME             2.0f

struct show_item {
    material_pair_t* item_material;
    sprite_t* item_sprite;
    uint16_t showing_item;
    uint16_t should_show;
    float show_item_timer;
};

typedef struct show_item show_item_t;

static show_item_t show_item;

static const char* tablet_images[] = {
    "rom:/images/menu/tablets/tablet_level_1.sprite",
    "rom:/images/menu/tablets/tablet_level_2.sprite",
    "rom:/images/menu/tablets/tablet_level_3.sprite",
    "rom:/images/menu/tablets/tablet_level_4.sprite",
    "rom:/images/menu/tablets/tablet_level_5.sprite",
};

static const char* symbol_material = "rom:/materials/spell/symbols.mat";

static const char* item_icon_materials[] = {
    [SPELL_SYMBOL_RECAST] = "rom:/materials/spell/symbols.mat",
    // SPELL_SYMBOL_PASS_DOWN,

    [ITEM_TYPE_STAFF_DEFAULT] = "rom:/materials/objects/icons/default_staff_icon.mat",
    [ITEM_TYPE_KEY_GEM] = "rom:/materials/objects/icons/key_gem.mat",
};


static const char* item_meshes[ITEM_TYPE_COUNT] = {
    [ITEM_TYPE_KEY_GEM] = "rom:/meshes/objects/pickups/lock_gem.tmesh",
};

struct spell_level_messages {
    const char* messages[5];
};

static struct spell_level_messages spell_level_message[] = {
    [SPELL_SYMBOL_FIRE] = {
        .messages = {
            "You got the fire rune tablet!\n\nPress C-right to activate it then A to cast flame sword",
            "You upgraded the fire rune tablet!\n\nPress C-right followed by a another C button to combine elements. Press A to cast the spell",
            "You upgraded the fire rune tablet!\n\nYou can now combine up to 2 additional elements with the fire rune.",
            "You upgraded the fire rune tablet!\n\nYou can now combine up to 3 elements with the fire rune.",
            "You mastered the fire rune tablet!\n\nYou can now combine all 4 additional elements and fire spells are stronger.",
        },
    },
    [SPELL_SYMBOL_WATER] = {
        .messages = {
            "You got the ice rune tablet!\n\nPress C-left to cast ice sword",
        },
    },
    [SPELL_SYMBOL_EARTH] = {
        .messages = {
            "You got the ice rune tablet!\n\nPress C-left to cast ice sword",
        },
    },
    [SPELL_SYMBOL_AIR] = {
        .messages = {
            "You got the ice rune tablet!\n\nPress C-left to cast ice sword",
        },
    },
    [SPELL_SYMBOL_LIFE] = {
        .messages = {
            "You got the ice rune tablet!\n\nPress C-left to cast ice sword",
        },
    },
};

static char* item_get_message[] = {
    [SPELL_SYMBOL_FIRE] = "You found the fire rune!\n\nWith it you can summon fire or imbue fire into chained runes",
    [SPELL_SYMBOL_EARTH] = "You found the projectile rune!\n\nUse it to damage enemies from afar or even chain into other runes on impact",
    [ITEM_TYPE_STAFF_DEFAULT] = "You got your fathers old staff",
    [ITEM_TYPE_KEY_GEM] = "You found a key gem. Use one or more of them to open doors. They are only usable in these trials",
};

static const char image_offset_x[] = {
    [SPELL_SYMBOL_FIRE] = 0,
    [SPELL_SYMBOL_WATER] = 24,
    [SPELL_SYMBOL_EARTH] = 48,
    [SPELL_SYMBOL_AIR] = 96,
    [SPELL_SYMBOL_LIFE] = 120,

    [SPELL_SYMBOL_RECAST] = 144,
    // SPELL_SYMBOL_PASS_DOWN,

    [ITEM_TYPE_STAFF_DEFAULT] = 0,
};

static const char image_width_x[] = {
    [SPELL_SYMBOL_FIRE] = 24,
    [SPELL_SYMBOL_WATER] = 24,
    [SPELL_SYMBOL_EARTH] = 24,
    [SPELL_SYMBOL_AIR] = 24,
    [SPELL_SYMBOL_LIFE] = 24,

    [SPELL_SYMBOL_RECAST] = 24,
    // SPELL_SYMBOL_PASS_DOWN,

    [ITEM_TYPE_STAFF_DEFAULT] = 64,
    
    [ITEM_TYPE_KEY_GEM] = 32,
};

struct offset_rect {
    int8_t x, y;
    uint8_t w, h;
};

static const struct offset_rect level_offset_rects[] = {
    { 10, 11, 20, 20 },
    { 10, 11, 20, 20 },
    { 10, 13, 20, 20 },
    { 7, 7, 16, 16 },
    { 7, 7, 14, 14 },
};

bool show_item_is_spell(enum inventory_item_type type) {
    return type >= SPELL_SYMBOL_FIRE && type <= SPELL_SYMBOL_LIFE;
}

void show_item_render(void* data) {
    if (show_item.showing_item && show_item.show_item_timer) {
        material_pair_apply(solid_primitive_material, NULL);

        float alpha = show_item.show_item_timer * (1.0f / RUNE_FADE_TIME);

        if (alpha > 1.0f) {
            alpha = 1.0f;
        }

        color_t color = {0, 0, 0, (uint8_t)(alpha * 128.0f)};
        rdpq_set_prim_color(color);

        rdpq_texture_rectangle(TILE0, 0, 0, 320, 240, 0, 0);

        int size = (int)(32.0f * alpha);

        material_pair_apply(current_spell_icon, NULL);
        rdpq_texture_rectangle_scaled(
            TILE0, 
            160 - size, 80 - size,
            160 + size, 80 + size,
            0, 0,
            32, 32
        );

        bool is_showing = !show_item.showing_item || show_item.show_item_timer > RUNE_FADE_TIME;

        int x = 160 - 24;
        int y = 80 - 24;
        int w = 48;
        int h = 48;

        if (show_item.item_sprite && is_showing) {
            material_pair_apply(sprite_blit, NULL);
            rdpq_sprite_blit(show_item.item_sprite, 160 - 24, 80 - 24, NULL);

            int level = inventory_get_item_level(show_item.showing_item) - 1;

            if (level < 0) {
                level = 0;
            } else if (level >= 5) {
                level = 4;
            }

            const struct offset_rect* offsets = &level_offset_rects[level];

            x += offsets->x;
            y += offsets->y;
            w = offsets->w;
            h = offsets->h;
        }

        if (show_item.item_material && is_showing) {
            material_pair_apply(show_item.item_material, NULL);

            if (!show_item.showing_item) {
                color_t color = {255, 255, 255, (uint8_t)(alpha * 255.0f)};
                rdpq_set_prim_color(color);
            }

            int offset = image_offset_x[show_item.showing_item];
            int size = image_width_x[show_item.showing_item];

            rdpq_texture_rectangle_scaled(
                TILE0, 
                x, y,
                x + w, y + h,
                offset, 0,
                size + offset, show_item.item_material->apply.tex0.sprite->height
            );
        }

        float flash_time = show_item.show_item_timer - RUNE_FADE_TIME;

        if (flash_time > 0.0f && flash_time < RUNE_FLASH_TIME) {
            float alpha = 1.0f - (flash_time * (1.0f / RUNE_FLASH_TIME));
            alpha *= alpha;

            material_pair_apply(solid_primitive_material, NULL);
            color_t color = {255, 255, 255, (uint8_t)(alpha * 255.0f)};
            rdpq_set_prim_color(color);
            rdpq_texture_rectangle(TILE0, 0, 0, 320, 240, 0, 0);
        }
    }
}

void show_item_start(enum inventory_item_type item, bool should_show) {
    show_item.should_show = should_show;

    if (should_show) {
        const char* filename;

        if (show_item_is_spell(item)) {
            int level = inventory_get_item_level(item) - 1;

            if (level < 0) {
                level = 0;
            } else if (level >= 5) {
                level = 4;
            }

            show_item.showing_item = item;
            show_item.show_item_timer = 0.0f;
            filename = symbol_material;
            show_item.item_sprite = sprite_load(tablet_images[level]);

        } else {
            show_item.showing_item = item;
            show_item.show_item_timer = 0.0f;
            filename = item_icon_materials[show_item.showing_item];
            show_item.item_sprite = NULL;
        }
        show_item.item_material = material_cache_load(filename);

        menu_add_callback(show_item_render, &show_item, MENU_PRIORITY_OVERLAY);
    } else {
        show_item.show_item_timer = RUNE_FADE_TIME;
    }
}

void show_item_cleanup() {
    if (show_item.item_material) {
        material_cache_release(show_item.item_material);
        menu_remove_callback(&show_item);
    }
    show_item.item_material = NULL;
    if (show_item.item_sprite) {
        sprite_free(show_item.item_sprite);
    }
}

bool show_item_update() {
    float target = show_item.should_show ? RUNE_SHOW_TIME : 0.0f;
    show_item.show_item_timer = mathfMoveTowards(show_item.show_item_timer, target, fixed_time_step);

    joypad_buttons_t buttons = joypad_get_buttons_pressed(0);

    if (buttons.start) {
        show_item.show_item_timer = target;
    }

    bool result = show_item.show_item_timer == target;

    if (result && target == 0) {
        show_item_cleanup();
    }

    return result;
}

void show_item_in_cutscene(struct cutscene_builder* cutscene_builder, enum inventory_item_type item) {
    cutscene_builder_pause(cutscene_builder, true, true);
    cutscene_builder_show_item(cutscene_builder, item, true);

    const char* message = NULL;

    if (show_item_is_spell(item)) {
        message = spell_level_message[item].messages[inventory_get_item_level(item)];
    } else {
        message = item_get_message[item];
    }
    
    if (message) {
        cutscene_builder_dialog(cutscene_builder, message);
    }

    cutscene_builder_show_item(cutscene_builder, item, false);
    cutscene_builder_pause(cutscene_builder, false, true);
}

typedef struct {
    transform_sa_t transform;
    renderable_t renderable;
} show_item_renderable_t;

void show_item_hide_mesh(void* data) {
    show_item_renderable_t* item = (show_item_renderable_t*)data;

    item->renderable.hide = true;
    render_scene_remove(&item->renderable);
    rdpq_call_deferred(free, item);
}

void show_item_with_var_in_cutscene(struct cutscene_builder* cutscene_builder, any_variable item) {
    inventory_item_type_t type = inventory_item_from_var(item);

    if (type == ITEM_TYPE_NONE) {
        cutscene_builder_pause(cutscene_builder, false, true);
        return;
    }

    if (item_meshes[type]) {
        show_item_renderable_t* item = malloc(sizeof(show_item_renderable_t));

        transformSaInitIdentity(&item->transform);
        renderable_single_axis_init(&item->renderable, &item->transform, item_meshes[type]);
        render_scene_add_renderable(&item->renderable, 0.0f);

        item_get_cutscene_run(cutscene_builder, item_get_message[type], &item->renderable, show_item_hide_mesh, item);

        cutscene_builder_pause(cutscene_builder, false, false);

        return;
    }

    show_item_in_cutscene(cutscene_builder, type);
}