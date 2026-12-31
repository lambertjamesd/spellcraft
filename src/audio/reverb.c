#include "reverb.h"

#include <math.h>
#include <string.h>

// A Schroeder reverb. Parallel feedback comb filters build up the decaying
// tail, then allpass filters smear it so individual echos can't be heard.
//
// The wet signal is mono in, stereo out and runs at half the output sample
// rate. The damping removes the high frequencies anyway and it makes the
// effect cheap enough to run on the CPU.

#define COMB_COUNT      4
#define ALLPASS_COUNT   2

// delays are in half rate samples. They are prime so the echos of
// different filters don't line up, which would sound metallic
#define COMB_0          653
#define COMB_1          821
#define COMB_2          907
#define COMB_3          967

#define ALLPASS_L_0     113
#define ALLPASS_L_1     37
#define ALLPASS_R_0     127
#define ALLPASS_R_1     41

#define Q15(x)          ((int32_t)((x) * 32768.0f))
#define ALLPASS_GAIN    Q15(0.6f)

// How much of the sound is fed into the reverb. 2 is the average of the four
// samples in a pair, each step above that halves it. Lower is louder but
// saturates more on sustained loud sounds
#define INPUT_SHIFT     3

struct delay_line {
    int16_t* samples;
    int16_t length;
    int16_t position;
};

struct comb {
    struct delay_line line;
    int32_t feedback;
    int32_t low_pass;
};

struct reverb {
    struct comb combs[COMB_COUNT];
    struct delay_line allpass_l[ALLPASS_COUNT];
    struct delay_line allpass_r[ALLPASS_COUNT];
    int32_t damping;
    int32_t wet;
    int32_t prev_l;
    int32_t prev_r;
    int half_rate;
};

// two stereo samples. The audio buffers are uncached so
// it is a lot faster to access them 64 bits at a time
union sample_pair {
    uint64_t all;
    int16_t channels[4];
};

static int16_t delay_memory[
    COMB_0 + COMB_1 + COMB_2 + COMB_3 +
    ALLPASS_L_0 + ALLPASS_L_1 + ALLPASS_R_0 + ALLPASS_R_1
];

static struct reverb reverb;

// Rounds towards zero. A plain shift rounds down, which would
// leave the feedback loops stuck on a small negative value
static inline int32_t q15_mul(int32_t a, int32_t b) {
    int32_t product = a * b;
    return (product + ((product >> 31) & 0x7fff)) >> 15;
}

static inline int32_t clamp_sample(int32_t value) {
    if (value > 0x7fff) {
        return 0x7fff;
    }

    if (value < -0x7fff) {
        return -0x7fff;
    }

    return value;
}

static inline void delay_line_write(struct delay_line* line, int32_t value) {
    line->samples[line->position] = value;
    line->position += 1;

    if (line->position == line->length) {
        line->position = 0;
    }
}

static inline int32_t comb_process(struct comb* comb, int32_t input, int32_t damping) {
    int32_t output = comb->line.samples[comb->line.position];

    comb->low_pass = q15_mul(output, 0x8000 - damping) + q15_mul(comb->low_pass, damping);
    delay_line_write(&comb->line, clamp_sample(input + q15_mul(comb->low_pass, comb->feedback)));

    return output;
}

static inline int32_t allpass_process(struct delay_line* line, int32_t input) {
    int32_t delayed = line->samples[line->position];
    int32_t stored = clamp_sample(input + q15_mul(delayed, ALLPASS_GAIN));

    delay_line_write(line, stored);

    return clamp_sample(delayed - q15_mul(stored, ALLPASS_GAIN));
}

static int16_t* delay_line_init(struct delay_line* line, int16_t* memory, int length) {
    line->samples = memory;
    line->length = length;
    line->position = 0;
    return memory + length;
}

static float clamp_param(float value, float max) {
    if (value < 0.0f) {
        return 0.0f;
    }

    return value > max ? max : value;
}

void reverb_init(int sample_rate, const reverb_params_t* params) {
    static const int16_t comb_lengths[COMB_COUNT] = {COMB_0, COMB_1, COMB_2, COMB_3};

    memset(&reverb, 0, sizeof(reverb));
    memset(delay_memory, 0, sizeof(delay_memory));

    int16_t* memory = delay_memory;

    for (int i = 0; i < COMB_COUNT; i += 1) {
        memory = delay_line_init(&reverb.combs[i].line, memory, comb_lengths[i]);
    }

    memory = delay_line_init(&reverb.allpass_l[0], memory, ALLPASS_L_0);
    memory = delay_line_init(&reverb.allpass_l[1], memory, ALLPASS_L_1);
    memory = delay_line_init(&reverb.allpass_r[0], memory, ALLPASS_R_0);
    delay_line_init(&reverb.allpass_r[1], memory, ALLPASS_R_1);

    reverb.half_rate = sample_rate / 2;
    reverb_set_params(params);
}

void reverb_set_params(const reverb_params_t* params) {
    float wet = clamp_param(params->wet, 1.0f);

    if (wet > 0.0f && !reverb.wet) {
        // don't play the end of a tail from when the reverb was last on
        memset(delay_memory, 0, sizeof(delay_memory));
        reverb.prev_l = 0;
        reverb.prev_r = 0;

        for (int i = 0; i < COMB_COUNT; i += 1) {
            reverb.combs[i].low_pass = 0;
        }
    }

    reverb.wet = Q15(wet);
    reverb.damping = Q15(clamp_param(params->damping, 0.99f));

    for (int i = 0; i < COMB_COUNT; i += 1) {
        struct comb* comb = &reverb.combs[i];
        float feedback = 0.0f;

        if (params->decay_time > 0.0f) {
            // choose the gain so every comb fades by 60dB in the same time
            // even though they each have a different delay
            feedback = powf(10.0f, -3.0f * comb->line.length / (params->decay_time * reverb.half_rate));
        }

        comb->feedback = Q15(clamp_param(feedback, 0.98f));
    }
}

bool reverb_is_active() {
    return reverb.wet != 0;
}

void reverb_process(int16_t* buffer, int sample_count) {
    if (!reverb.wet) {
        return;
    }

    uint64_t* curr = (uint64_t*)buffer;
    uint64_t* end = curr + (sample_count >> 1);

    int32_t damping = reverb.damping;
    int32_t wet = reverb.wet;
    int32_t prev_l = reverb.prev_l;
    int32_t prev_r = reverb.prev_r;

    for (; curr < end; curr += 1) {
        union sample_pair pair;
        pair.all = *curr;

        int32_t input = (pair.channels[0] + pair.channels[1] + pair.channels[2] + pair.channels[3]) >> INPUT_SHIFT;

        int32_t a = comb_process(&reverb.combs[0], input, damping);
        int32_t b = comb_process(&reverb.combs[1], input, damping);
        int32_t c = comb_process(&reverb.combs[2], input, damping);
        int32_t d = comb_process(&reverb.combs[3], input, damping);

        // flipping the sign of half of the combs makes left and
        // right different enough for the reverb to sound wide
        int32_t left = clamp_sample(a + b + c + d);
        int32_t right = clamp_sample(a - b + c - d);

        for (int i = 0; i < ALLPASS_COUNT; i += 1) {
            left = allpass_process(&reverb.allpass_l[i], left);
            right = allpass_process(&reverb.allpass_r[i], right);
        }

        left = q15_mul(left, wet);
        right = q15_mul(right, wet);

        // interpolate back to the full sample rate
        pair.channels[0] = clamp_sample(pair.channels[0] + ((prev_l + left) >> 1));
        pair.channels[1] = clamp_sample(pair.channels[1] + ((prev_r + right) >> 1));
        pair.channels[2] = clamp_sample(pair.channels[2] + left);
        pair.channels[3] = clamp_sample(pair.channels[3] + right);

        prev_l = left;
        prev_r = right;

        *curr = pair.all;
    }

    reverb.prev_l = prev_l;
    reverb.prev_r = prev_r;
}
