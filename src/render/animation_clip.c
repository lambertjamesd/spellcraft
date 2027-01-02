#include "animation_clip.h"

#include <string.h>
#include <malloc.h>
#include <libdragon.h>

#include "../resource/wav_cache.h"

struct animation_set_header {
    uint16_t clip_count;
    uint16_t name_buffer_length;
    uint16_t bone_count;
};

struct animation_clip_header {
    uint16_t frame_count;
    uint16_t frames_per_second;
    uint16_t frame_size;

    uint16_t has_events: 1;
    uint16_t has_image_frames: 1;
    uint16_t has_prim_color: 1;
    uint16_t has_env_color: 1;
    uint16_t placecholders_size: 8;
};

#define EXPECTED_HEADER 0x414E494D

// dma_read_raw_async
// dfs_rom_addr

void animation_set_load_sounds(animation_set_t* result, int file) {
    dfs_read(&result->sound_count, 2, 1, file);
    result->sounds = result->sound_count ? malloc(sizeof(animation_sound_t) * result->sound_count) : NULL;

    for (int i = 0; i < result->sound_count; i += 1) {
        uint8_t filename_len;
        dfs_read(&filename_len, 1, 1, file);
        char filename[filename_len + 1];
        dfs_read(filename, filename_len, 1, file);
        filename[filename_len] = '\0';

        result->sounds[i].wav = wav_cache_load(filename);
        dfs_read(&result->sounds[i].args, sizeof(audio_3d_args_t), 1, file);
    }
}

void animation_set_load_triggers(animation_set_t* result, int file) {
    for (int clip_index = 0; clip_index < result->clip_count; clip_index += 1) {
        animation_clip_t* clip = &result->clips[clip_index];
        dfs_read(&clip->trigger_count, 2, 1, file);

        clip->triggers = clip->trigger_count ? malloc(sizeof(animation_trigger_t) * clip->trigger_count) : NULL;

        for (int trig_index = 0; trig_index < clip->trigger_count; trig_index += 1) {
            animation_trigger_t* trig = &clip->triggers[trig_index];

            dfs_read(&trig->frame, 2, 1, file);
            dfs_read(&trig->type, 2, 1, file);

            switch (trig->type) {
                case ANIMATION_TRIGGER_SOUND:
                    {
                        uint16_t sound_index;
                        dfs_read(&sound_index, 2, 1, file);
                        trig->sound = &result->sounds[sound_index];
                    }
                    break;
            }
        }
    }
}

struct animation_set* animation_set_load(const char* filename) {
    struct animation_set* result = malloc(sizeof(struct animation_set));

    assert(strncmp(filename, "rom:/", 5) == 0);
    filename += 5;

    int file = dfs_open(filename);

    struct animation_set_header header;

    uint32_t anim;
    dfs_read(&anim, sizeof(uint32_t), 1, file);
    assert(anim == EXPECTED_HEADER);

    dfs_read(&header, sizeof(struct animation_set_header), 1, file);

    result->clip_count = header.clip_count;
    result->bone_count = header.bone_count;
    result->sound_count = 0;
    result->sounds = NULL;

    if (result->clip_count == 0) {
        result->clips = NULL;
        dfs_close(file);
        return result;
    }

    struct animation_clip_header clip_headers[header.clip_count];
    dfs_read(clip_headers, sizeof(struct animation_clip_header), header.clip_count, file);

    result->clips = malloc(sizeof(struct animation_clip) * header.clip_count);

    int attibute_buffer_size = sizeof(struct animation_used_attributes) * header.bone_count * header.clip_count;
    struct animation_used_attributes* attributes_buffer = malloc(attibute_buffer_size);
    dfs_read(attributes_buffer, attibute_buffer_size, 1, file);
    
    char* text_buffer = malloc(header.name_buffer_length);
    dfs_read(text_buffer, header.name_buffer_length, 1, file);

    animation_set_load_sounds(result, file);
    animation_set_load_triggers(result, file);

    uint32_t start_address = dfs_rom_addr(filename);
    assert(start_address);

    uint32_t address_offset = dfs_tell(file);
    address_offset = (address_offset + 1) & ~1;

    for (int i = 0; i < header.clip_count; i += 1) {
        // align to 2 bytes
        address_offset = (address_offset + 1) & ~1;

        struct animation_clip* clip = &result->clips[i];

        clip->name = text_buffer;

        clip->bone_count = header.bone_count;
        clip->frame_count = clip_headers[i].frame_count;
        clip->frames_per_second = clip_headers[i].frames_per_second;
        clip->frame_size = clip_headers[i].frame_size;
        clip->has_events = clip_headers[i].has_events;
        clip->has_image_frames = clip_headers[i].has_image_frames;
        clip->has_prim_color = clip_headers[i].has_prim_color;
        clip->has_env_color = clip_headers[i].has_env_color;
        clip->placecholders_size = clip_headers[i].placecholders_size;
        clip->frames_rom_address = start_address + address_offset;

        clip->used_bone_attributes = attributes_buffer;

        // advance to next string
        text_buffer += strlen(text_buffer) + 1;
        attributes_buffer += header.bone_count;
        address_offset += clip_headers[i].frame_size * clip_headers[i].frame_count;
    }

    dfs_close(file);

    return result;
}

void annotation_clip_set_free(struct animation_set* animation_set) {
    if (!animation_set) {
        return;
    }

    if (animation_set->clip_count > 0) {
        free(animation_set->clips[0].name);
        free(animation_set->clips[0].used_bone_attributes);

        for (int i = 0; i < animation_set->clip_count; i += 1) {
            free(animation_set->clips[i].triggers);
        }

        free(animation_set->clips);
    }

    for (int i = 0; i < animation_set->sound_count; i += 1) {
        wav_cache_release(animation_set->sounds[i].wav);
    }

    free(animation_set->sounds);

    free(animation_set);
}

struct animation_clip* animation_set_find_clip(struct animation_set* set, const char* clip_name) {
    if (!set) {
        return NULL;
    }

    for (int i = 0; i < set->clip_count; i += 1) {
        if (strcmp(set->clips[i].name, clip_name) == 0) {
            return &set->clips[i];
        }
    }

    return NULL;
}

float animation_clip_get_duration(struct animation_clip* clip) {
    if (!clip) {
        return 0.0f;
    }

    return (float)clip->frame_count / (float)clip->frames_per_second;
}