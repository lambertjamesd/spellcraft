#ifndef __AUDIO_AUDIO_H__
#define __AUDIO_AUDIO_H__

#include <stdint.h>
#include <stdbool.h>
#include <libdragon.h>
#include "../math/vector3.h"
#include "reverb.h"

typedef uint16_t audio_id;

struct audio_3d_args {
    // the loudest the volume will get
    float max_volume;
    // no falloff of the audio until this range
    float min_range;
    // the distance it takes, after min_range, for the volume to drop by 1/10
    float decade_distance;
    float pitch_shift;
    int16_t priority;
};

typedef struct audio_3d_args audio_3d_args_t;

void audio_player_init();
void audio_player_update();
// Mixes any audio buffers that are ready to be filled. Use this
// instead of mixer_try_play, which would skip the reverb
void audio_player_mix();
void audio_set_reverb(const reverb_params_t* params);

audio_id audio_play_2d(wav64_t* wav, float volume, float pan, float pitch_shift, int16_t priority);
audio_id audio_play_3d(wav64_t* wav, struct Vector3* pos, struct Vector3* vel, audio_3d_args_t* args);
bool audio_is_playing(audio_id id);

void audio_stop(audio_id id);

void audio_play_music(wav64_t* wav);

void audio_cancel(wav64_t* wav);
void audio_update_position(audio_id id, struct Vector3* pos, struct Vector3* vel);
void audio_update_volume(audio_id id, float volume);
void audio_update_pitch(audio_id id, float pitch);
void audio_update_listener(struct Vector3* pos, struct Vector3* right);

void audio_pause_all();
void audio_unpause_all();

#endif