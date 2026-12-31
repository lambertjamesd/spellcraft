#include "wav.h"

#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// matches --wav-resample in the project Makefile
#define ASSET_SAMPLE_RATE   22050

#define FORMAT_PCM          1
#define FORMAT_FLOAT        3
#define FORMAT_EXTENSIBLE   0xFFFE

#define FILTER_ZERO_CROSSINGS   16
#define FILTER_PHASES           256

struct wav_format {
    int format;
    int channels;
    int sample_rate;
    int bytes_per_sample;
};

static uint32_t read_le(const uint8_t* data, int bytes) {
    uint32_t result = 0;

    for (int i = 0; i < bytes; i += 1) {
        result |= (uint32_t)data[i] << (8 * i);
    }

    return result;
}

static float read_sample(const uint8_t* data, const struct wav_format* format) {
    if (format->format == FORMAT_FLOAT) {
        uint32_t bits = read_le(data, 4);
        float result;
        memcpy(&result, &bits, sizeof(result));
        return result;
    }

    if (format->bytes_per_sample == 1) {
        // 8 bit wav files are unsigned
        return (data[0] - 128) / 128.0f;
    }

    // line the sample up with the top of the integer to get the sign right
    uint32_t bits = read_le(data, format->bytes_per_sample) << (32 - 8 * format->bytes_per_sample);
    return (int32_t)bits / 2147483648.0f;
}

static uint8_t* read_file(const char* filename, size_t* size) {
    FILE* file = fopen(filename, "rb");

    if (!file) {
        return NULL;
    }

    uint8_t* result = NULL;
    long length = -1;

    if (fseek(file, 0, SEEK_END) == 0) {
        length = ftell(file);
    }

    if (length > 0 && fseek(file, 0, SEEK_SET) == 0) {
        result = malloc(length);

        if (result && fread(result, 1, length, file) != (size_t)length) {
            free(result);
            result = NULL;
        }
    }

    fclose(file);
    *size = length;
    return result;
}

static const char* parse_wav(const uint8_t* file, size_t size, float** samples, int* sample_count, int* sample_rate) {
    if (size < 12 || memcmp(file, "RIFF", 4) != 0 || memcmp(file + 8, "WAVE", 4) != 0) {
        return "not a wav file";
    }

    struct wav_format format = {};
    const uint8_t* data = NULL;
    size_t data_size = 0;

    for (size_t at = 12; at + 8 <= size && !data;) {
        const uint8_t* chunk = file + at + 8;
        size_t chunk_size = read_le(file + at + 4, 4);
        size_t available = size - at - 8;

        if (chunk_size > available) {
            chunk_size = available;
        }

        if (memcmp(file + at, "fmt ", 4) == 0 && chunk_size >= 16) {
            format.format = read_le(chunk, 2);
            format.channels = read_le(chunk + 2, 2);
            format.sample_rate = read_le(chunk + 4, 4);
            format.bytes_per_sample = read_le(chunk + 14, 2) / 8;

            if (format.format == FORMAT_EXTENSIBLE && chunk_size >= 26) {
                format.format = read_le(chunk + 24, 2);
            }
        } else if (memcmp(file + at, "data", 4) == 0) {
            data = chunk;
            data_size = chunk_size;
        }

        // chunks are padded to an even size
        at += 8 + chunk_size + (chunk_size & 1);
    }

    bool is_supported =
        (format.format == FORMAT_PCM && format.bytes_per_sample >= 1 && format.bytes_per_sample <= 4) ||
        (format.format == FORMAT_FLOAT && format.bytes_per_sample == 4);

    if (!is_supported || format.channels < 1 || format.sample_rate < 1000 || format.sample_rate > 384000) {
        return "unsupported wav format";
    }

    int frame_size = format.channels * format.bytes_per_sample;
    int count = data_size / frame_size;

    if (!data || count == 0) {
        return "file has no audio";
    }

    float* result = malloc(sizeof(float) * count);

    if (!result) {
        return "out of memory";
    }

    for (int i = 0; i < count; i += 1) {
        float total = 0.0f;

        for (int channel = 0; channel < format.channels; channel += 1) {
            total += read_sample(data + i * (size_t)frame_size + channel * format.bytes_per_sample, &format);
        }

        result[i] = total / format.channels;
    }

    *samples = result;
    *sample_count = count;
    *sample_rate = format.sample_rate;
    return NULL;
}

// resamples using a windowed sinc filter
static float* resample(const float* input, int input_count, int input_rate, int output_rate, int* output_count) {
    double step = (double)input_rate / output_rate;
    // when lowering the sample rate, remove what the new rate can't represent
    double cutoff = step > 1.0 ? 1.0 / step : 1.0;
    int radius = (int)ceil(FILTER_ZERO_CROSSINGS / cutoff);
    int taps = radius * 2;

    int count = (int)(input_count / step);

    if (count < 1) {
        count = 1;
    }

    float* output = malloc(sizeof(float) * count);
    float* filter = malloc(sizeof(float) * taps * FILTER_PHASES);

    if (!output || !filter) {
        free(output);
        free(filter);
        return NULL;
    }

    for (int phase = 0; phase < FILTER_PHASES; phase += 1) {
        float* row = filter + phase * taps;
        double total = 0.0;

        for (int i = 0; i < taps; i += 1) {
            double x = i - (radius - 1) - (double)phase / FILTER_PHASES;
            double angle = M_PI * x * cutoff;
            double sinc = fabs(angle) < 1e-9 ? 1.0 : sin(angle) / angle;
            double window = 0.5 + 0.5 * cos(M_PI * x / radius);
            row[i] = sinc * window;
            total += row[i];
        }

        for (int i = 0; i < taps; i += 1) {
            row[i] /= total;
        }
    }

    for (int i = 0; i < count; i += 1) {
        double position = i * step;
        int base = (int)position;
        const float* row = filter + (int)((position - base) * FILTER_PHASES) * taps;
        float total = 0.0f;

        for (int tap = 0; tap < taps; tap += 1) {
            int index = base + tap - (radius - 1);

            if (index >= 0 && index < input_count) {
                total += input[index] * row[tap];
            }
        }

        output[i] = total;
    }

    free(filter);
    *output_count = count;
    return output;
}

static int16_t to_int16(float value) {
    float scaled = roundf(value * 32768.0f);

    if (scaled > 32767.0f) {
        return 32767;
    }

    if (scaled < -32768.0f) {
        return -32768;
    }

    return (int16_t)scaled;
}

const char* sound_load(struct sound* sound, const char* filename) {
    size_t file_size;
    uint8_t* file = read_file(filename, &file_size);

    if (!file) {
        return "could not read file";
    }

    float* original;
    int original_count;
    int original_rate;
    const char* error = parse_wav(file, file_size, &original, &original_count, &original_rate);
    free(file);

    if (error) {
        return error;
    }

    int asset_count;
    float* asset = resample(original, original_count, original_rate, ASSET_SAMPLE_RATE, &asset_count);
    free(original);

    if (!asset) {
        return "out of memory";
    }

    int upsample = OUTPUT_SAMPLE_RATE / ASSET_SAMPLE_RATE;
    int16_t* samples = malloc(sizeof(int16_t) * asset_count * upsample);

    if (!samples) {
        free(asset);
        return "out of memory";
    }

    // the mixer in the game interpolates linearly
    for (int i = 0; i < asset_count; i += 1) {
        float next = i + 1 < asset_count ? asset[i + 1] : 0.0f;

        for (int j = 0; j < upsample; j += 1) {
            samples[i * upsample + j] = to_int16(asset[i] + (next - asset[i]) * j / upsample);
        }
    }

    free(asset);

    sound->samples = samples;
    sound->sample_count = asset_count * upsample;
    return NULL;
}

void sound_free(struct sound* sound) {
    free(sound->samples);
    sound->samples = NULL;
    sound->sample_count = 0;
}
