#ifndef LILYWARP_ENGINE_H
#define LILYWARP_ENGINE_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define LILYWARP_SAMPLE_RATE 16000
#define LILYWARP_FRAME_LEN 320
#define LILYWARP_HOP_LEN 160
#define LILYWARP_FEATURE_DIM 10
#define LILYWARP_MAX_TEMPLATES 4
#define LILYWARP_MAX_TEMPLATE_FRAMES 128
#define LILYWARP_MAX_UTT_FRAMES 140
#define LILYWARP_SAMPLE_FIFO_CAPACITY 2048

typedef struct {
    int num_frames;
    const float *features;
} lilywarp_template_t;

typedef struct {
    int version;
    int feature_dim;
    int num_templates;
    const lilywarp_template_t *templates;

    float detect_threshold;
    float vad_on_db;
    float vad_off_db;

    int min_utt_frames;
    int max_utt_frames;
    int silence_to_end_frames;
    int cooldown_frames;
} lilywarp_model_t;

typedef struct {
    const lilywarp_model_t *model;
    int16_t sample_fifo[LILYWARP_SAMPLE_FIFO_CAPACITY];
    int fifo_count;

    bool in_speech;
    int silence_frames;
    int cooldown_remaining;
    int utt_frames;

    float utt_features[LILYWARP_MAX_UTT_FRAMES * LILYWARP_FEATURE_DIM];
    float dtw_prev[LILYWARP_MAX_TEMPLATE_FRAMES + 1];
    float dtw_curr[LILYWARP_MAX_TEMPLATE_FRAMES + 1];

    float last_best_score;
    float last_energy_db;
} lilywarp_engine_t;

bool lilywarp_model_valid(const lilywarp_model_t *model);
bool lilywarp_engine_init(lilywarp_engine_t *engine, const lilywarp_model_t *model);
void lilywarp_engine_reset(lilywarp_engine_t *engine);

bool lilywarp_engine_process(lilywarp_engine_t *engine, const int16_t *samples, int num_samples, float *out_best_score);

int lilywarp_extract_features(const int16_t *samples, int num_samples, float *out_features, int max_frames);
float lilywarp_model_score(const lilywarp_model_t *model, const float *features, int num_frames);

#ifdef __cplusplus
}
#endif

#endif
