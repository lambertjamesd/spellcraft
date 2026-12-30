#ifndef __AUDIO_REVERB_H__
#define __AUDIO_REVERB_H__

#include <stdbool.h>
#include <stdint.h>

struct reverb_params {
    // seconds for the tail to fade by 60dB, bigger rooms ring for longer
    float decay_time;
    // 0 to 1, how quickly high frequencies are absorbed by the walls
    float damping;
    // 0 to 1, volume of the reverb. 0 turns the effect off
    float wet;
};

typedef struct reverb_params reverb_params_t;

// clears the tail and sets the parameters
void reverb_init(int sample_rate, const reverb_params_t* params);
// can be called while sounds are playing
void reverb_set_params(const reverb_params_t* params);
// true if reverb_process would have any effect
bool reverb_is_active();
// Adds reverb to interleaved 16 bit stereo samples in place.
// buffer must be 8 byte aligned and sample_count must be even
void reverb_process(int16_t* buffer, int sample_count);

#endif
