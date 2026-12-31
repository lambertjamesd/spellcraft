#include "player.h"

#include <pthread.h>
#include <string.h>
#include <pulse/error.h>
#include <pulse/simple.h>

// the size of the buffers in the game
#define BLOCK_SIZE          896
// Low enough for the sliders to feel responsive
#define LATENCY_BLOCKS      4
// needs to be longer than the largest delay in the reverb
#define SILENT_BLOCKS       10

// everything in here is guarded by lock
struct player {
    pthread_mutex_t lock;
    pthread_cond_t wake;
    pthread_t thread;

    struct sound sound;
    int position;
    int silent_blocks;
    reverb_params_t params;

    bool is_playing;
    bool loop;
    bool params_changed;
    // set to discard the sound and reverb left over from before
    bool restart;
    bool quit;
    const char* error;
};

static struct player player = {
    .lock = PTHREAD_MUTEX_INITIALIZER,
    .wake = PTHREAD_COND_INITIALIZER,
};

static pa_simple* stream;

static void player_fill(int16_t* block) {
    for (int i = 0; i < BLOCK_SIZE; i += 1) {
        if (player.loop && player.position >= player.sound.sample_count) {
            player.position = 0;
        }

        int16_t sample = 0;

        if (player.position < player.sound.sample_count) {
            sample = player.sound.samples[player.position];
            player.position += 1;
        }

        block[i * 2] = sample;
        block[i * 2 + 1] = sample;
    }
}

static bool is_silent(const int16_t* block) {
    for (int i = 0; i < BLOCK_SIZE * 2; i += 1) {
        if (block[i]) {
            return false;
        }
    }

    return true;
}

// the reverb is only ever used from this thread
static void* player_thread(void* data) {
    // reverb_process needs 8 byte alignment
    static int16_t block[BLOCK_SIZE * 2] __attribute__((aligned(8)));

    pthread_mutex_lock(&player.lock);

    while (!player.quit) {
        if (player.restart) {
            player.restart = false;
            player.params_changed = false;
            reverb_init(OUTPUT_SAMPLE_RATE, &player.params);
            pa_simple_flush(stream, NULL);
        }

        if (!player.is_playing) {
            pthread_cond_wait(&player.wake, &player.lock);
            continue;
        }

        if (player.params_changed) {
            player.params_changed = false;
            reverb_set_params(&player.params);
        }

        player_fill(block);
        reverb_process(block, BLOCK_SIZE);

        bool is_finished = player.position >= player.sound.sample_count && !player.loop;
        player.silent_blocks = is_finished && is_silent(block) ? player.silent_blocks + 1 : 0;

        if (player.silent_blocks >= SILENT_BLOCKS) {
            player.is_playing = false;
        }

        // this blocks until there is room, don't make the UI wait for it
        pthread_mutex_unlock(&player.lock);
        int error = 0;
        bool did_write = pa_simple_write(stream, block, sizeof(block), &error) >= 0;
        pthread_mutex_lock(&player.lock);

        if (!did_write) {
            player.is_playing = false;
            player.error = pa_strerror(error);
        }
    }

    pthread_mutex_unlock(&player.lock);
    return NULL;
}

const char* player_init(const reverb_params_t* params) {
    pa_sample_spec format = {
        .format = PA_SAMPLE_S16NE,
        .rate = OUTPUT_SAMPLE_RATE,
        .channels = 2,
    };

    uint32_t block_bytes = BLOCK_SIZE * 2 * sizeof(int16_t);

    pa_buffer_attr buffering = {
        .maxlength = (uint32_t)-1,
        .tlength = block_bytes * LATENCY_BLOCKS,
        .prebuf = block_bytes,
        .minreq = (uint32_t)-1,
        .fragsize = (uint32_t)-1,
    };

    int error = 0;
    stream = pa_simple_new(NULL, "Reverb preview", PA_STREAM_PLAYBACK, NULL, "Preview", &format, NULL, &buffering, &error);

    if (!stream) {
        return pa_strerror(error);
    }

    player.params = *params;
    player.restart = true;

    if (pthread_create(&player.thread, NULL, player_thread, NULL) != 0) {
        pa_simple_free(stream);
        stream = NULL;
        return "could not start the audio thread";
    }

    return NULL;
}

void player_destroy() {
    if (!stream) {
        return;
    }

    pthread_mutex_lock(&player.lock);
    player.quit = true;
    pthread_cond_signal(&player.wake);
    pthread_mutex_unlock(&player.lock);

    pthread_join(player.thread, NULL);
    pa_simple_free(stream);
    stream = NULL;
    sound_free(&player.sound);
}

void player_play(struct sound* sound) {
    pthread_mutex_lock(&player.lock);
    sound_free(&player.sound);
    player.sound = *sound;
    player.position = 0;
    player.silent_blocks = 0;
    player.is_playing = true;
    player.restart = true;
    player.error = NULL;
    pthread_cond_signal(&player.wake);
    pthread_mutex_unlock(&player.lock);
}

void player_stop() {
    pthread_mutex_lock(&player.lock);
    player.is_playing = false;
    player.restart = true;
    pthread_cond_signal(&player.wake);
    pthread_mutex_unlock(&player.lock);
}

void player_set_params(const reverb_params_t* params) {
    pthread_mutex_lock(&player.lock);
    player.params = *params;
    player.params_changed = true;
    pthread_mutex_unlock(&player.lock);
}

void player_set_loop(bool loop) {
    pthread_mutex_lock(&player.lock);
    player.loop = loop;
    pthread_mutex_unlock(&player.lock);
}

bool player_is_playing() {
    pthread_mutex_lock(&player.lock);
    bool result = player.is_playing;
    pthread_mutex_unlock(&player.lock);
    return result;
}

const char* player_get_error() {
    pthread_mutex_lock(&player.lock);
    const char* result = player.error;
    pthread_mutex_unlock(&player.lock);
    return result;
}
