#ifndef __REVERB_TOOL_WAV_H__
#define __REVERB_TOOL_WAV_H__

#include <stdint.h>

#define OUTPUT_SAMPLE_RATE  44100

struct sound {
    // mono samples at OUTPUT_SAMPLE_RATE
    int16_t* samples;
    int sample_count;
};

// Loads a .wav file the way the game would hear it. The result is mono
// and has been through the 22050hz sample rate used by the asset build.
// Returns NULL on success or a message describing what went wrong
const char* sound_load(struct sound* sound, const char* filename);
void sound_free(struct sound* sound);

#endif
