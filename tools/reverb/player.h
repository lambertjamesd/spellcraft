#ifndef __REVERB_TOOL_PLAYER_H__
#define __REVERB_TOOL_PLAYER_H__

#include <stdbool.h>
#include "reverb.h"
#include "wav.h"

// Returns NULL on success or a message describing what went wrong
const char* player_init(const reverb_params_t* params);
void player_destroy();

// takes ownership of the samples in sound
void player_play(struct sound* sound);
void player_stop();

// these apply to the sound that is already playing
void player_set_params(const reverb_params_t* params);
void player_set_loop(bool loop);

// stays true until the reverb has faded out
bool player_is_playing();
// message for a playback error or NULL
const char* player_get_error();

#endif
