#include "material.h"

#include <t3d/t3d.h>
#include "../menu/rsp_menu.h"
#include "../resource/sprite_cache.h"
#include "../render/defs.h"
#include "../time/time.h"
#include "../config.h"
#include "../util/rspq.h"
#include "../ext/libdragon.h"
#include "../math/mathf.h"
#include "../util/lerp.h"
#include "render.h"

void material_init(struct material* material) {
    material->block = 0;
    material->microcode = MATERIAL_MICROCODE_T3D;

    material->tex0.sprite = NULL;
    material->tex0.texture_enabled = false;
    material->tex0.num_frames = 0;
    material->tex0.frames = NULL;
    material->tex0.use_placeholder = false;

    material->tex1.sprite = NULL;
    material->tex1.texture_enabled = false;
    material->tex1.num_frames = 0;
    material->tex1.frames = NULL;
    material->tex1.use_placeholder = false;

    material->sort_priority = MAT_SORT_OPAQUE;

    material->palette.tlut = 0;
    material->palette.idx = 0;
    material->palette.size = 0;
    material->flags = 0;
    material->use_obj_fog = false;
}

void material_destroy(struct material* material) {
    if (material->tex0.sprite) {
        sprite_cache_release_direct(material->tex0.sprite);
    }

    for (int i = 0; i < material->tex0.num_frames; i += 1) {
        sprite_cache_release_direct(material->tex0.frames[i]);
    }

    free(material->tex0.frames);

    if (material->tex1.sprite) {
        sprite_cache_release_direct(material->tex1.sprite);
    }

    for (int i = 0; i < material->tex1.num_frames; i += 1) {
        sprite_cache_release_direct(material->tex1.frames[i]);
    }

    free(material->tex1.frames);
    
    rspq_block_free(material->block);
    free(material->palette.tlut);
    material->palette.tlut = 0;
}

// MATR
#define EXPECTED_HEADER 0x4D415452

#define COMMAND_EOF         0x00
#define COMMAND_COMBINE     0x01
#define COMMAND_BLEND       0x02
#define COMMAND_ENV         0x03
#define COMMAND_PRIM        0x04
#define COMMAND_BLEND_COLOR 0x05
#define COMMAND_FLAGS       0x06
#define COMMAND_PALETTE     0x07
#define COMMAND_UV_GEN      0x08
#define COMMAND_FOG         0x09
#define COMMAND_FOG_COLOR   0x0A
#define COMMAND_FOG_RANGE   0x0B
#define COMMAND_LIGHT_COUNT 0x0C
#define COMMAND_YUV         0x0D

#define BIGGEST_MIN_VALUE   (int)(0x3FFF / WORLD_SCALE)

static GLenum material_filter_modes[] = {
    GL_NEAREST,
    GL_LINEAR,
};

void material_load_tex(struct material_tex* tex, FILE* file) {
    uint8_t texture_enabled;
    fread(&texture_enabled, 1, 1, file);

    if (!texture_enabled) {
        tex->texture_enabled = false;
        tex->num_frames = 0;
        tex->frames = NULL;
        return;
    }
    tex->texture_enabled = true;

    uint8_t filename_len;
    fread(&filename_len, 1, 1, file);

    char filename[filename_len + 1];
    fread(filename, 1, filename_len, file);
    filename[filename_len] = '\0';

    fread(&tex->params, sizeof(rdpq_tileparms_t), 1, file);

    fread(&tex->tmem_addr, 2, 1, file);
    fread(&tex->fmt, 2, 1, file);
    fread(&tex->s0, 2, 1, file);
    fread(&tex->t0, 2, 1, file);
    fread(&tex->s1, 2, 1, file);
    fread(&tex->t1, 2, 1, file);

    fread(&tex->width, 2, 1, file);
    fread(&tex->height, 2, 1, file);
    
    fread(&tex->num_frames, 2, 1, file);

    if (tex->num_frames) {
        tex->frames = malloc(sizeof(sprite_t*) * tex->num_frames);

        for (int i = 0; i < tex->num_frames; i += 1) {
            uint8_t frame_len;
            fread(&frame_len, 1, 1, file);

            char frame[frame_len + 1];
            fread(frame, 1, frame_len, file);
            frame[frame_len] = '\0';

            tex->frames[i] = sprite_cache_load(frame);
        }
    } else {
        tex->frames = NULL;
    }

    fread(&tex->use_placeholder, sizeof(bool), 1, file);

    fread(&tex->scroll_x, sizeof(material_scroll_t), 1, file);
    fread(&tex->scroll_y, sizeof(material_scroll_t), 1, file);

    if (filename_len) {
        tex->sprite = sprite_cache_load(filename);
    } else {
        tex->sprite = NULL;
    }
}

int material_size_to_clamp(int size) {
    int clamp = 0;

    while (size) {
        clamp += 1;
        size >>= 1;
    }

    return clamp;
}

void material_upload_tex(rdpq_tile_t tile, struct material_tex* tex) {
    surface_t surf = sprite_get_pixels(tex->sprite);
    rdpq_texparms_t tex_parms = {
        .palette = tex->params.palette,
        .tmem_addr = tex->tmem_addr,
    };
    rdpq_tex_upload(tile, &surf, &tex_parms);
}

void material_upload_placeholder(rdpq_tile_t tile, struct material_tex* tex) {
    surface_t surf = surface_make_placeholder_linear(tile + 1, tex->fmt, tex->width, tex->height);
    rdpq_texparms_t tex_parms = {
        .palette = tex->params.palette,
        .tmem_addr = tex->tmem_addr,
    };
    rdpq_tex_upload(tile, &surf, &tex_parms);
}

void material_use_tex(rdpq_tile_t tile, struct material_tex* tex) {
    int pitch_shift = tex->fmt == FMT_RGBA32 ? 1 : 0;
    rdpq_set_tile(
        tile, 
        tex->fmt, 
        tex->tmem_addr, 
        ((TEX_FORMAT_PIX2BYTES(tex->fmt, tex->width) >> pitch_shift) + 0x7) & ~0x7, 
        &tex->params
    );

    rdpq_set_tile_size_fx(tile, tex->s0, tex->t0, tex->s1 + 4, tex->t1 + 4);
}

void material_load(struct material* into, FILE* material_file) {
    int header;
    fread(&header, 1, 4, material_file);
    assert(header == EXPECTED_HEADER);

    bool has_more = true;

    material_init(into);
    fread(&into->sort_priority, sizeof(int16_t), 1, material_file);

    fread(&into->microcode, 1, 1, material_file);

    material_load_tex(&into->tex0, material_file);
    material_load_tex(&into->tex1, material_file);

    rspq_block_begin();
    rdpq_sync_pipe();

    bool has_palette = false;

    while (has_more) {
        uint8_t nextCommand;
        fread(&nextCommand, 1, 1, material_file);

        switch (nextCommand) {
            case COMMAND_EOF:
                has_more = false;
                break;
            case COMMAND_COMBINE:
                {
                    rdpq_combiner_t combine_mode;
                    fread(&combine_mode, sizeof(rdpq_combiner_t), 1, material_file);
                    rdpq_set_combiner_raw(combine_mode);
                }
                break;
            case COMMAND_BLEND:
                {
                    uint64_t other_modes;
                    fread(&other_modes, 8, 1, material_file);

                    rdpq_set_other_modes_unsafe(other_modes);

                    if (other_modes & SOM_Z_COMPARE) {
                        into->flags |= MATERIAL_FLAGS_Z_READ;
                    }                  

                    if (other_modes & SOM_Z_WRITE) {
                        into->flags |= MATERIAL_FLAGS_Z_WRITE;
                    }

                    if ((other_modes & (0x3 << 24)) == (_RDPQ_SOM_BLEND1_B1_FOG_ALPHA << 24) || 
                        (other_modes & (0x3 << 26)) == (_RDPQ_SOM_BLEND1_B1_FOG_ALPHA << 26)
                    ) {
                        into->use_obj_fog = true;
                    }
                }
                break;
            case COMMAND_ENV:
                {
                    color_t color;
                    fread(&color, sizeof(color_t), 1, material_file);
                    rdpq_set_env_color(color);
                }
                break;
            case COMMAND_PRIM:
                {
                    color_t color;
                    fread(&color, sizeof(color_t), 1, material_file);
                    rdpq_set_prim_register_raw(color, 0, 0);
                }
                break;
            case COMMAND_BLEND_COLOR:
                {
                    color_t color;
                    fread(&color, sizeof(color_t), 1, material_file);
                    rdpq_set_blend_color(color);
                }
                break;
            case COMMAND_FLAGS:
                {
                    uint16_t flags;
                    fread(&flags, 2, 1, material_file);
                    switch (into->microcode) {
                        case MATERIAL_MICROCODE_T3D:
                            t3d_state_set_drawflags(flags);
                            break;
                        case MATERIAL_MICROCODE_MENU:
                            menu_set_attr_flags(flags & (MENU_FLAGS_SHADE | MENU_FLAGS_TEX));
                            break;
                    }
                }
                break;
            case COMMAND_PALETTE:
                {
                    fread(&into->palette.idx, 2, 1, material_file);
                    fread(&into->palette.size, 2, 1, material_file);
                    into->palette.tlut = malloc(sizeof(uint16_t) * into->palette.size);
                    fread(into->palette.tlut, sizeof(uint16_t), into->palette.size, material_file);
                    data_cache_index_writeback_invalidate(into->palette.tlut, sizeof(uint16_t) * into->palette.size);
                    rdpq_tex_upload_tlut_raw(into->palette.tlut, into->palette.idx, into->palette.size);
                    has_palette = true;
                }
                break;
            case COMMAND_UV_GEN:
                {
                    uint8_t fn;
                    fread(&fn, 1, 1, material_file);

                    if (into->microcode != MATERIAL_MICROCODE_T3D) {
                        break;
                    }

                    switch (fn) {
                        case T3D_VERTEX_FX_NONE:
                            t3d_state_set_vertex_fx(T3D_VERTEX_FX_NONE, 1, 1);
                            break;
                        case T3D_VERTEX_FX_SPHERICAL_UV: {
                            uint8_t width, height;
                            fread(&width, 1, 1, material_file);
                            fread(&height, 1, 1, material_file);
                            t3d_state_set_vertex_fx(T3D_VERTEX_FX_SPHERICAL_UV, width, height);
                            break;
                        }
                    }
                }
                break;
            case COMMAND_FOG:
                {
                    uint8_t enabled;
                    fread(&enabled, 1, 1, material_file);

                    if (into->microcode != MATERIAL_MICROCODE_T3D) {
                        break;
                    }

                    t3d_fog_set_enabled(enabled);
                }
                break;
            case COMMAND_FOG_COLOR:
                {   
                    color_t color;
                    fread(&color, sizeof(color_t), 1, material_file);
                    
                    if (into->microcode != MATERIAL_MICROCODE_T3D) {
                        break;
                    }

                    rdpq_set_fog_color(color);
                }
                break;
            case COMMAND_FOG_RANGE:
                {
                    uint16_t min;
                    uint16_t max;
                    fread(&min, sizeof(min), 1, material_file);
                    fread(&max, sizeof(max), 1, material_file);

                    // higher than this crashes
                    if (min > BIGGEST_MIN_VALUE) {
                        min = BIGGEST_MIN_VALUE;
                    }

                    if (into->microcode != MATERIAL_MICROCODE_T3D) {
                        break;
                    }

                    t3d_fog_set_range(min * WORLD_SCALE, max * WORLD_SCALE);
                }
                break;
            case COMMAND_LIGHT_COUNT:
                {
                    uint8_t light_count;
                    fread(&light_count, 1, 1, material_file);
                    
                    if (into->microcode != MATERIAL_MICROCODE_T3D) {
                        break;
                    }

                    t3d_light_set_count(light_count);
                }
                break;
            case COMMAND_YUV:
                {
                    uint16_t k[6];
                    fread(k, sizeof(uint16_t), 6, material_file);
                    rdpq_set_yuv_parms(k[0], k[1], k[2], k[3], k[4], k[5]);
                }
                break;
        }
    }

    if (into->tex0.texture_enabled) {
        if (into->tex0.sprite) {
            material_upload_tex(TILE0, &into->tex0);
        } else if (into->tex0.num_frames || into->tex0.use_placeholder) {
            material_upload_placeholder(TILE0, &into->tex0);
        }

        material_use_tex(TILE0, &into->tex0);
    }
    if (into->tex1.texture_enabled) {
        if (into->tex1.sprite) {
            material_upload_tex(TILE1, &into->tex1);
        } else if (into->tex1.num_frames || into->tex0.use_placeholder) {
            material_upload_placeholder(TILE1, &into->tex1);
        }

        material_use_tex(TILE1, &into->tex1);
    }

    into->block = rspq_block_end();
}

void material_load_file(struct material* into, const char* filename) {
    FILE* material_file = asset_fopen(filename, NULL);
    material_load(into, material_file);
    material_debug(into, filename);
    fclose(material_file);
}

void material_release(struct material* material) {
    material_destroy(material);
}

int material_calc_offset(material_scroll_t* scroll, float anim_time) {
    if (scroll->type == MATERIAL_SCROLL_NONE || scroll->time == 0.0f) {
        return 0;
    }

    float time = fmodf(anim_time / scroll->time + (1.0f / 255.0f) * scroll->phase_shift, scroll->pingpong ? 2.0f : 1.0f);

    if (scroll->pingpong && time > 1.0f) {
        time = 2.0f - time;
    }

    switch (scroll->type) {
        case MATERIAL_SCROLL_EASE_IN:
            time = lerp_ease_in(time);
            break;
        case MATERIAL_SCROLL_EASE_OUT:
            time = lerp_ease_out(time);
            break;
        case MATERIAL_SCROLL_EASE_IN_OUT:
            time = lerp_ease_in_out(time);
            break;
        default:
            break;
    }

    int result = (int)mathfLerp(scroll->start, scroll->end, time);

    if (scroll->mask_bits) {
        result &= -1 << scroll->mask_bits;
    }

    return result;
}

void material_check_texture_scroll(int tile, struct material_tex* tex, float anim_time) {
    if (!tex->texture_enabled || (!tex->scroll_x.type && !tex->scroll_y.type)) {
        return;
    }

    int x_offset =  material_calc_offset(&tex->scroll_x, anim_time);
    int y_offset =  material_calc_offset(&tex->scroll_y, anim_time);

    rdpq_set_tile_size_fx(
        tile, 
        x_offset + tex->s0, y_offset + tex->t0, 
        x_offset + tex->s1 + 4, y_offset + tex->t1 + 4
    );
}

void material_apply(struct material* material) {
    rspq_block_run(material->block);

    material_check_texture_scroll(TILE0, &material->tex0, scene_time);
    material_check_texture_scroll(TILE1, &material->tex1, scene_time);
}

void material_apply_scroll(struct material* material, float anim_time) {
    material_check_texture_scroll(TILE0, &material->tex0, anim_time);
    material_check_texture_scroll(TILE1, &material->tex1, anim_time);
}

void material_debug(struct material* material, const char* name) {
#if DEBUG_MATERIALS
    uint32_t overlay;
    debugf("checking mat %s ", name);
    uint32_t switch_count = rspq_count_overlay_switches(material->block, &overlay);
    debugf( " switch %d overlay %x\n", (int)switch_count, (int)overlay);
#endif
}


void material_placeholder_block_init(material_placeholder_block_t* placeholder, material_placeholder_block_definition_t* def) {
    memcpy(placeholder, def, sizeof(material_placeholder_block_definition_t));

    for (int block_idx = 0; block_idx < 2; block_idx += 1) {
        rspq_block_begin();
        if (placeholder->has_prim) {
            rdpq_set_prim_register_raw((color_t){}, 0, 0);
        }
        if (placeholder->has_env) {
            rdpq_set_env_color((color_t){});
        }
        if (placeholder->tex0_width) {
            rdpq_set_tile_size_fx(TILE0, 0, 0, 0, 0);
        }
        if (placeholder->tex1_width) {
            rdpq_set_tile_size_fx(TILE1, 0, 0, 0, 0);
        }
        placeholder->blocks[block_idx] = rspq_block_end();
    }
}

void material_placeholder_block_destroy(material_placeholder_block_t* placeholder) {
    rspq_block_free(placeholder->blocks[0]);
    rspq_block_free(placeholder->blocks[1]);
}

#define UNPACK(value, offset, size)        (((value) >> offset) & ((1 << (size)) - 1))
#define PACK(value, offset, size)   (((uint32_t)(value) & ((1 << (size)) - 1)) << (offset))

void material_placeholder_set_prim(material_placeholder_block_t* placeholder, color_t color) {
    if (!placeholder->has_prim) {
        return;
    }

    uint32_t* cmd = rsqp_get_rdp_cmds(placeholder->blocks[render_parity]);
    
    // skip pipe sync
    if (UNPACK(cmd[0], 24, 6) == RDPQ_CMD_SYNC_PIPE) {
        cmd += 2;
    }
    
    assert(UNPACK(cmd[0], 24, 6) == RDPQ_CMD_SET_PRIM_COLOR);
    cmd[1] = *(uint32_t*)&color;
}

void material_placeholder_set_env(material_placeholder_block_t* placeholder, color_t color) {
    if (!placeholder->has_env) {
        return;
    }

    uint32_t* cmd = rsqp_get_rdp_cmds(placeholder->blocks[render_parity]);
    
    // skip pipe sync
    if (UNPACK(cmd[0], 24, 6) == RDPQ_CMD_SYNC_PIPE) {
        cmd += 2;
    }

    if (placeholder->has_prim) {
        cmd += 2;
    }

    assert(UNPACK(cmd[0], 24, 6) == RDPQ_CMD_SET_ENV_COLOR);
    cmd[1] = *(uint32_t*)&color;
}

static inline void material_placeholder_write_tile_size(uint32_t* block, rdpq_tile_t tile, uint16_t s0, uint16_t t0, uint16_t s1, uint16_t t1) {
    assert(UNPACK(block[0], 24, 6) == RDPQ_CMD_SET_TILE_SIZE);
    block[0] = PACK(3, 30, 2) | PACK(RDPQ_CMD_SET_TILE_SIZE, 24, 6) | PACK(s0, 12, 12) | PACK(t0, 0, 12);
    block[1] = PACK(tile, 24, 3) | PACK(s1, 12, 12) | PACK(t1, 0, 12);
}

void material_placeholder_set_scroll0(material_placeholder_block_t* placeholder, uint16_t s0, uint16_t t0) {
    if (!placeholder->tex0_width) {
        return;
    }

    uint32_t* cmd = rsqp_get_rdp_cmds(placeholder->blocks[render_parity]);

    if (UNPACK(cmd[0], 24, 6) == RDPQ_CMD_SYNC_PIPE) {
        cmd += 2;
    }

    if (placeholder->has_prim) {
        cmd += 2;
    }
    
    if (placeholder->has_env) {
        cmd += 2;
    }
    
    // skip tile sync
    if (UNPACK(cmd[0], 24, 6) == RDPQ_CMD_SYNC_TILE) {
        cmd += 2;
    }

    material_placeholder_write_tile_size(
        cmd, 
        TILE0, 
        s0, 
        t0, 
        s0 + (placeholder->tex0_width << 2) - 4,
        t0 + (placeholder->tex0_height << 2) - 4
    );
}

void material_placeholder_set_scroll1(material_placeholder_block_t* placeholder, uint16_t s0, uint16_t t0) {
    if (!placeholder->tex1_width) {
        return;
    }

    uint32_t* cmd = rsqp_get_rdp_cmds(placeholder->blocks[render_parity]);
    
    if (UNPACK(cmd[0], 24, 6) == RDPQ_CMD_SYNC_PIPE) {
        cmd += 2;
    }

    if (placeholder->has_prim) {
        cmd += 2;
    }
    
    if (placeholder->has_env) {
        cmd += 2;
    }

    // skip tile sync
    if (UNPACK(cmd[0], 24, 6) == RDPQ_CMD_SYNC_TILE) {
        cmd += 2;
    }
    
    if (placeholder->tex0_width) {
        cmd += 2;
    }

    material_placeholder_write_tile_size(
        cmd, 
        TILE1, 
        s0, 
        t0, 
        s0 + (placeholder->tex1_width << 2) - 4,
        t0 + (placeholder->tex1_height << 2) - 4
    );
}