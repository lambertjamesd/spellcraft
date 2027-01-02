#include "audio.h"

#include <stdbool.h>
#include "reverb.h"
#include "../math/mathf.h"
#include "../time/time.h"

#define MAX_ACTIVE_SOUNDS       16
#define SPEED_OF_SOUND          343
#define OUTPUT_SAMPLE_RATE      44100

#define ACTUAL_BUFFER_DELAY     4

#define TOTAL_AUDIO_BUFFERS     (ACTUAL_BUFFER_DELAY)

#define DECADE_DISTANCE_REF     (3.1622776601683793319988935444327f - 1.0f)

struct active_sound {
    wav64_t* wav;
    bool is_3d;
    bool is_paused;
    int16_t priority;
    float volume;
    float frequency;
    float min_range;
    float falloff;
    struct Vector3 position;
    struct Vector3 velocity;
};

typedef struct active_sound active_sound_t;

struct audio_listener {
    struct Vector3 position;
    struct Vector3 right;
    struct Vector3 velocity;
};

static audio_id active_sound_ids[MAX_ACTIVE_SOUNDS];
static active_sound_t active_sounds[MAX_ACTIVE_SOUNDS];
static audio_id next_id = MAX_ACTIVE_SOUNDS;
static struct audio_listener listener = {
    .position = {0.0f, 0.0f, 0.0f},
    .right = {1.0f, 0.0f, 0.0f},
};

static wav64_t* target_music = NULL;

static const reverb_params_t default_reverb = {
    .decay_time = 2.0f,
    .damping = 0.1f,
    .wet = 0.5f,
};

static inline int audio_channel_from_id(audio_id id) {
    return id & (MAX_ACTIVE_SOUNDS - 1);
}

audio_id audio_next_id(int channel) {
    audio_id result = next_id + channel;

    next_id += MAX_ACTIVE_SOUNDS;
    if (next_id == 0) {
        next_id = MAX_ACTIVE_SOUNDS;
    }

    return result;
}

void audio_active_sound_init(active_sound_t* active_sound) {
    active_sound->wav = NULL;
    active_sound->is_3d = false;
    active_sound->is_paused = false;
    active_sound->priority = 0;
    active_sound->volume = 0;
    active_sound->position = gZeroVec;
    active_sound->velocity = gZeroVec;
    active_sound->frequency = 0.0f;
}

void audio_player_init() {
    audio_init(OUTPUT_SAMPLE_RATE, TOTAL_AUDIO_BUFFERS);
    mixer_init(MAX_ACTIVE_SOUNDS);
    reverb_init(audio_get_frequency(), &default_reverb);

    for (int i = 0; i < MAX_ACTIVE_SOUNDS; i += 1) {
        active_sound_ids[i] = 0;
        audio_active_sound_init(&active_sounds[i]);
    }
}

int audio_time_left(int ch) {
    active_sound_t* curr = &active_sounds[ch];

    return curr->wav->wave.len - (int)mixer_ch_get_pos(ch);
}

audio_id audio_find_available_sound(int16_t priority) {
    for (uint16_t* curr = &active_sound_ids[2]; curr < &active_sound_ids[MAX_ACTIVE_SOUNDS]; curr += 1) {
        if (*curr == 0) {
            return audio_next_id(curr - active_sound_ids);
        }
    }

    active_sound_t* best = NULL;
    int best_index = -1;

    for (int i = 2; i < MAX_ACTIVE_SOUNDS; i += 1) {
        active_sound_t* curr = &active_sounds[i];

        if (curr->priority > priority) {
            continue;
        }

        if (best == NULL || 
            curr->priority < best->priority || 
            audio_time_left(i) < audio_time_left(best_index)
        ) {
            best = curr;
            best_index = i;
        }
    }

    if (best_index == -1) {
        return 0;
    }

    return audio_next_id(best_index);
}

void audio_set_pan_volume(int channel, float volume, float pan) {
    mixer_ch_set_vol(
        channel,
        volume * clampf(1 - pan, 0.0f, 1.0f),
        volume * clampf(pan + 1, 0.0f, 1.0f)
    );
}

void audio_process_3d(active_sound_t* sound, int channel) {
    struct Vector3 offset;
    vector3Sub(&sound->position, &listener.position, &offset);

    float mag_sqrd = vector3MagSqrd(&offset);

    if (mag_sqrd < 0.00001f) {
        // too close to have a direction to pan or shift the pitch with
        mixer_ch_set_vol(channel, sound->volume, sound->volume);
        mixer_ch_set_freq(channel, sound->frequency);
        return;
    }

    float volume = sound->volume;

    if (mag_sqrd > sound->min_range * sound->min_range) {
        float mag = sqrtf(mag_sqrd);

        float ref_distance = (mag - sound->min_range) * sound->falloff + 1.0f;
        volume = volume / (ref_distance * ref_distance);
    }

    if (volume < 0.0001f) {
        mixer_ch_set_vol(channel, 0.0f, 0.0f);
        return;
    }

    vector3Scale(&offset, &offset, 1.0f / sqrtf(mag_sqrd));

    float pan = vector3Dot(&offset, &listener.right);

    audio_set_pan_volume(channel, volume, pan);

    float sound_direction = vector3Dot(&sound->velocity, &offset);
    float listener_direction = vector3Dot(&listener.velocity, &offset);

    float factor = (sound_direction - listener_direction) > 0.0f ? 1.0f : -1.0f;

    float denominator = SPEED_OF_SOUND + sound_direction * factor;

    if (denominator > SPEED_OF_SOUND - 1.0f) {
        denominator = SPEED_OF_SOUND - 1.0f;
    }

    float final_freq = sound->frequency * (SPEED_OF_SOUND - listener_direction * factor) / denominator;

    if (final_freq > 44095) {
        final_freq = 44095;
    }

    mixer_ch_set_freq(channel, final_freq);
}

audio_id audio_play_2d(wav64_t* wav, float volume, float pan, float pitch_shift, int16_t priority) {
    assert(wav->wave.channels == 1);

    audio_id audio_id = audio_find_available_sound(priority);

    if (!audio_id) {
        return 0;
    }

    int channel = audio_channel_from_id(audio_id);
    active_sound_ids[channel] = audio_id;

    active_sound_t* sound = &active_sounds[channel];
    sound->priority = priority;
    sound->is_3d = false;
    sound->is_paused = false;
    sound->wav = wav;
    sound->frequency = pitch_shift;

    mixer_ch_play(channel, &wav->wave);
    audio_set_pan_volume(channel, volume, pan);
    mixer_ch_set_freq(channel, wav->wave.frequency * pitch_shift);

    return audio_id;
}

audio_id audio_play_3d(wav64_t* wav, struct Vector3* pos, struct Vector3* vel, audio_3d_args_t* args) {
    assert(wav->wave.channels == 1);

    audio_id audio_id = audio_find_available_sound(args->priority);

    if (!audio_id) {
        return 0;
    }
    
    int channel = audio_channel_from_id(audio_id);
    active_sound_ids[channel] = audio_id;

    active_sound_t* sound = &active_sounds[channel];
    sound->priority = args->priority;
    sound->is_3d = true;
    sound->is_paused = false;
    sound->wav = wav;
    sound->position = *pos;
    sound->velocity = vel ? *vel : gZeroVec;
    sound->volume = args->max_volume;
    sound->min_range = args->min_range;
    sound->falloff = DECADE_DISTANCE_REF / args->decade_distance;
    sound->frequency = args->pitch_shift * wav->wave.frequency;

    mixer_ch_play(channel, &wav->wave);
    audio_process_3d(sound, channel);
    
    return audio_id;
}

bool audio_is_playing(audio_id id) {
    int channel = audio_channel_from_id(id);
    return active_sound_ids[channel] == id;
}

void audio_stop(audio_id id) {
    int channel = audio_channel_from_id(id);

    if (active_sound_ids[channel] != id) {
        return;
    }

    mixer_ch_stop(channel);
    active_sound_ids[channel] = 0;
    active_sounds[channel].wav = NULL;
}

void audio_play_music(wav64_t* wav) {
    target_music = wav;
}

void audio_set_reverb(const reverb_params_t* params) {
    reverb_set_params(params);
}

void audio_player_mix() {
    if (!reverb_is_active()) {
        mixer_try_play();
        return;
    }

    // mixer_try_play hands buffers straight to the audio hardware while the
    // RSP is still mixing them. mixer_poll waits for the RSP to finish, so
    // there is something to apply the reverb to
    while (audio_can_write()) {
        short* buffer = audio_write_begin();
        int length = audio_get_buffer_length();
        mixer_poll(buffer, length);
        reverb_process(buffer, length);
        audio_write_end();
    }
}

void audio_player_update() {
    for (int i = 2; i < MAX_ACTIVE_SOUNDS; i += 1) {
        if (!active_sound_ids[i]) {
            continue;
        }

        if (!mixer_ch_playing(i)) {
            active_sound_ids[i] = 0;
            active_sounds[i].wav = NULL;
            continue;
        }
        
        active_sound_t* sound = &active_sounds[i];

        if (sound->is_3d && !sound->is_paused) {
            audio_process_3d(sound, i);
        }
    }

    audio_player_mix();

    if (active_sounds[0].wav && !mixer_ch_playing(0)) {
        active_sounds[0].wav = NULL;
    }

    if (target_music != active_sounds[0].wav) {
        if (active_sounds[0].wav) {
            active_sounds[0].volume = mathfMoveTowards(active_sounds[0].volume, 0.0f, 0.5f * fixed_time_step);

            if (active_sounds[0].volume > 0) {
                mixer_ch_set_vol(0, active_sounds[0].volume, active_sounds[0].volume);
            } else {
                mixer_ch_stop(0);
                active_sounds[0].wav = NULL;
            }
        } else {
            active_sounds[0] = (active_sound_t){
                .frequency = 1.0f,
                .is_3d = false,
                .volume = 1.0f,
                .wav = target_music,
            };

            if (target_music) {
                mixer_ch_play(0, &target_music->wave);
                mixer_ch_set_vol(0, 1, 1);
            }
        }
    }
}

void audio_update_position(audio_id id, struct Vector3* pos, struct Vector3* vel) {
    if (!id) {
        return;
    }

    int channel = audio_channel_from_id(id);

    if (active_sound_ids[channel] != id) {
        return;
    }

    
    active_sound_t* sound = &active_sounds[channel];

    if (!sound->is_3d) {
        return;
    }

    sound->position = *pos;
    sound->velocity = *vel;
}


void audio_update_volume(audio_id id, float volume) {
    if (!id) {
        return;
    }

    int channel = audio_channel_from_id(id);

    if (active_sound_ids[channel] != id) {
        return;
    }

    
    active_sound_t* sound = &active_sounds[channel];

    if (!sound->is_3d) {
        return;
    }

    sound->volume = volume;
}

void audio_update_pitch(audio_id id, float pitch) {
    if (!id) {
        return;
    }

    int channel = audio_channel_from_id(id);

    if (active_sound_ids[channel] != id) {
        return;
    }

    
    active_sound_t* sound = &active_sounds[channel];

    if (!sound->is_3d) {
        return;
    }

    sound->frequency = pitch * sound->wav->wave.frequency;
}

void audio_update_listener(struct Vector3* pos, struct Vector3* right) {
    vector3_t offset;
    vector3Sub(pos, &listener.position, &offset);

    listener.position = *pos;
    listener.right = *right;
    vector3Scale(&offset, &listener.velocity, scaled_time_step_inv);
}

void audio_cancel(wav64_t* wav) {
    for (int i = 0; i < MAX_ACTIVE_SOUNDS; i += 1) {
        active_sound_t* sound = &active_sounds[i];

        if (sound->wav == wav) {
            mixer_ch_stop(i);
            sound->wav = NULL;
        }
    }

    if (wav == target_music) {
        target_music = NULL;
    }
}

void audio_pause_all() {
    for (int i = 2; i < MAX_ACTIVE_SOUNDS; i += 1) {
        if (!active_sound_ids[i]) {
            continue;
        }

        if (!active_sounds[i].is_paused) {
            mixer_ch_set_freq(i, 0);
            active_sounds[i].is_paused = true;   
        }
    }
}

void audio_unpause_all() {
    for (int i = 2; i < MAX_ACTIVE_SOUNDS; i += 1) {
        if (!active_sound_ids[i]) {
            continue;
        }

        if (active_sounds[i].is_paused) {
            if (!active_sounds[i].is_3d) {
                mixer_ch_set_freq(i, active_sounds[i].wav->wave.frequency * active_sounds[i].frequency);
            }
            active_sounds[i].is_paused = false;   
        }
    }
}