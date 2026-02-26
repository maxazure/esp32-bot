#include "lilywarp_engine.h"

#include <math.h>
#include <string.h>

#define LILYWARP_INF 1e30f
#define LILYWARP_EPS 1e-8f
#define LILYWARP_PI 3.14159265358979323846f

static const float s_band_freqs[8] = {
    280.0f, 430.0f, 620.0f, 820.0f,
    1100.0f, 1450.0f, 1900.0f, 2500.0f,
};

static float s_band_coeffs[8];
static bool s_coeffs_ready = false;

static float clampf(float v, float lo, float hi)
{
    if (v < lo) {
        return lo;
    }
    if (v > hi) {
        return hi;
    }
    return v;
}

static int min_int(int a, int b)
{
    return a < b ? a : b;
}

static float min3f(float a, float b, float c)
{
    float m = a < b ? a : b;
    return m < c ? m : c;
}

static void ensure_band_coeffs(void)
{
    if (s_coeffs_ready) {
        return;
    }
    for (int i = 0; i < 8; i++) {
        float omega = 2.0f * LILYWARP_PI * s_band_freqs[i] / (float)LILYWARP_SAMPLE_RATE;
        s_band_coeffs[i] = 2.0f * cosf(omega);
    }
    s_coeffs_ready = true;
}

static void compute_frame_features(const int16_t *frame, float *out_features)
{
    ensure_band_coeffs();

    float energy_sum = 0.0f;
    int zcr = 0;
    int prev_sign = 0;

    for (int i = 0; i < LILYWARP_FRAME_LEN; i++) {
        float x = (float)frame[i] / 32768.0f;
        energy_sum += x * x;

        int sign = (frame[i] >= 0) ? 1 : -1;
        if (i > 0 && sign != prev_sign) {
            zcr++;
        }
        prev_sign = sign;
    }

    float rms = sqrtf(energy_sum / (float)LILYWARP_FRAME_LEN);
    float energy_db = 20.0f * log10f(rms + LILYWARP_EPS);
    energy_db = clampf(energy_db, -120.0f, 20.0f);

    out_features[0] = energy_db;
    out_features[1] = (float)zcr / (float)LILYWARP_FRAME_LEN;

    for (int b = 0; b < 8; b++) {
        float q0 = 0.0f;
        float q1 = 0.0f;
        float q2 = 0.0f;
        float coeff = s_band_coeffs[b];
        for (int i = 0; i < LILYWARP_FRAME_LEN; i++) {
            float x = (float)frame[i] / 32768.0f;
            q0 = coeff * q1 - q2 + x;
            q2 = q1;
            q1 = q0;
        }
        float power = q1 * q1 + q2 * q2 - coeff * q1 * q2;
        out_features[2 + b] = logf(power + LILYWARP_EPS);
    }
}

static float frame_distance(const float *a, const float *b)
{
    float dist = 0.0f;
    float diff = a[0] - b[0];
    dist += 0.25f * diff * diff;

    diff = a[1] - b[1];
    dist += 0.75f * diff * diff;

    for (int d = 2; d < LILYWARP_FEATURE_DIM; d++) {
        diff = a[d] - b[d];
        dist += diff * diff;
    }
    return dist;
}

static float dtw_distance(const float *templ,
                          int templ_frames,
                          const float *input,
                          int input_frames,
                          float *prev,
                          float *curr)
{
    if (templ_frames <= 0 || input_frames <= 0) {
        return LILYWARP_INF;
    }
    if (templ_frames > LILYWARP_MAX_TEMPLATE_FRAMES || input_frames > LILYWARP_MAX_UTT_FRAMES) {
        return LILYWARP_INF;
    }

    prev[0] = 0.0f;
    for (int j = 1; j <= templ_frames; j++) {
        prev[j] = LILYWARP_INF;
    }

    int window = templ_frames / 5;
    if (window < 3) {
        window = 3;
    }

    for (int i = 1; i <= input_frames; i++) {
        for (int j = 0; j <= templ_frames; j++) {
            curr[j] = LILYWARP_INF;
        }
        const float *input_frame = input + (size_t)(i - 1) * LILYWARP_FEATURE_DIM;
        int center = (i * templ_frames) / input_frames;
        int j_start = center - window;
        int j_end = center + window;
        if (j_start < 1) {
            j_start = 1;
        }
        if (j_end > templ_frames) {
            j_end = templ_frames;
        }

        for (int j = j_start; j <= j_end; j++) {
            const float *templ_frame = templ + (size_t)(j - 1) * LILYWARP_FEATURE_DIM;
            float cost = frame_distance(input_frame, templ_frame);
            curr[j] = cost + min3f(prev[j], curr[j - 1], prev[j - 1]);
        }
        float *tmp = prev;
        prev = curr;
        curr = tmp;
    }

    float base = prev[templ_frames] / (float)(templ_frames + input_frames);
    float ratio = (templ_frames > input_frames)
                      ? ((float)templ_frames / (float)input_frames)
                      : ((float)input_frames / (float)templ_frames);
    float length_penalty = 1.0f + 1.5f * (ratio - 1.0f);
    return base * length_penalty;
}

bool lilywarp_model_valid(const lilywarp_model_t *model)
{
    if (model == NULL) {
        return false;
    }
    if (model->feature_dim != LILYWARP_FEATURE_DIM) {
        return false;
    }
    if (model->num_templates <= 0 || model->num_templates > LILYWARP_MAX_TEMPLATES) {
        return false;
    }
    if (model->templates == NULL) {
        return false;
    }
    if (model->min_utt_frames <= 0 || model->max_utt_frames <= 0) {
        return false;
    }
    if (model->min_utt_frames > model->max_utt_frames || model->max_utt_frames > LILYWARP_MAX_UTT_FRAMES) {
        return false;
    }
    if (model->silence_to_end_frames <= 0) {
        return false;
    }

    for (int i = 0; i < model->num_templates; i++) {
        const lilywarp_template_t *templ = &model->templates[i];
        if (templ->features == NULL) {
            return false;
        }
        if (templ->num_frames <= 0 || templ->num_frames > LILYWARP_MAX_TEMPLATE_FRAMES) {
            return false;
        }
    }

    return true;
}

bool lilywarp_engine_init(lilywarp_engine_t *engine, const lilywarp_model_t *model)
{
    if (engine == NULL || !lilywarp_model_valid(model)) {
        return false;
    }
    memset(engine, 0, sizeof(*engine));
    engine->model = model;
    engine->last_best_score = LILYWARP_INF;
    engine->last_energy_db = -120.0f;
    return true;
}

void lilywarp_engine_reset(lilywarp_engine_t *engine)
{
    if (engine == NULL) {
        return;
    }
    engine->fifo_count = 0;
    engine->in_speech = false;
    engine->silence_frames = 0;
    engine->cooldown_remaining = 0;
    engine->utt_frames = 0;
    engine->last_best_score = LILYWARP_INF;
    engine->last_energy_db = -120.0f;
}

static void fifo_push(lilywarp_engine_t *engine, const int16_t *samples, int count)
{
    int offset = 0;
    while (offset < count) {
        if (engine->fifo_count >= LILYWARP_SAMPLE_FIFO_CAPACITY) {
            int drop = min_int(LILYWARP_HOP_LEN, engine->fifo_count);
            if (drop > 0) {
                memmove(engine->sample_fifo, &engine->sample_fifo[drop],
                        (size_t)(engine->fifo_count - drop) * sizeof(int16_t));
                engine->fifo_count -= drop;
            }
        }

        int space = LILYWARP_SAMPLE_FIFO_CAPACITY - engine->fifo_count;
        int copy = min_int(space, count - offset);
        if (copy <= 0) {
            break;
        }
        memcpy(&engine->sample_fifo[engine->fifo_count], &samples[offset], (size_t)copy * sizeof(int16_t));
        engine->fifo_count += copy;
        offset += copy;
    }
}

static void append_utt_frame(lilywarp_engine_t *engine, const float *frame_features)
{
    if (engine->utt_frames >= engine->model->max_utt_frames || engine->utt_frames >= LILYWARP_MAX_UTT_FRAMES) {
        return;
    }
    float *dst = &engine->utt_features[(size_t)engine->utt_frames * LILYWARP_FEATURE_DIM];
    memcpy(dst, frame_features, (size_t)LILYWARP_FEATURE_DIM * sizeof(float));
    engine->utt_frames++;
}

float lilywarp_model_score(const lilywarp_model_t *model, const float *features, int num_frames)
{
    if (!lilywarp_model_valid(model) || features == NULL) {
        return LILYWARP_INF;
    }
    if (num_frames <= 0 || num_frames > LILYWARP_MAX_UTT_FRAMES) {
        return LILYWARP_INF;
    }

    float prev[LILYWARP_MAX_TEMPLATE_FRAMES + 1];
    float curr[LILYWARP_MAX_TEMPLATE_FRAMES + 1];
    float best = LILYWARP_INF;

    for (int i = 0; i < model->num_templates; i++) {
        const lilywarp_template_t *templ = &model->templates[i];
        float score = dtw_distance(templ->features, templ->num_frames, features, num_frames, prev, curr);
        if (score < best) {
            best = score;
        }
    }
    return best;
}

static bool finalize_utterance(lilywarp_engine_t *engine)
{
    bool detected = false;

    if (engine->utt_frames >= engine->model->min_utt_frames) {
        float best = LILYWARP_INF;
        for (int i = 0; i < engine->model->num_templates; i++) {
            const lilywarp_template_t *templ = &engine->model->templates[i];
            float score = dtw_distance(templ->features, templ->num_frames,
                                       engine->utt_features, engine->utt_frames,
                                       engine->dtw_prev, engine->dtw_curr);
            if (score < best) {
                best = score;
            }
        }
        engine->last_best_score = best;
        if (best <= engine->model->detect_threshold) {
            detected = true;
            engine->cooldown_remaining = engine->model->cooldown_frames;
        }
    }

    engine->in_speech = false;
    engine->silence_frames = 0;
    engine->utt_frames = 0;
    return detected;
}

static bool process_frame(lilywarp_engine_t *engine, const float *features)
{
    bool detected = false;
    float energy_db = features[0];
    engine->last_energy_db = energy_db;

    if (engine->cooldown_remaining > 0) {
        engine->cooldown_remaining--;
    }

    if (!engine->in_speech) {
        if (energy_db >= engine->model->vad_on_db && engine->cooldown_remaining == 0) {
            engine->in_speech = true;
            engine->silence_frames = 0;
            engine->utt_frames = 0;
            append_utt_frame(engine, features);
        }
        return false;
    }

    append_utt_frame(engine, features);

    if (energy_db < engine->model->vad_off_db) {
        engine->silence_frames++;
    } else {
        engine->silence_frames = 0;
    }

    if (engine->silence_frames >= engine->model->silence_to_end_frames ||
        engine->utt_frames >= engine->model->max_utt_frames) {
        detected = finalize_utterance(engine);
    }

    return detected;
}

bool lilywarp_engine_process(lilywarp_engine_t *engine, const int16_t *samples, int num_samples, float *out_best_score)
{
    if (engine == NULL || engine->model == NULL || samples == NULL || num_samples <= 0) {
        if (out_best_score != NULL && engine != NULL) {
            *out_best_score = engine->last_best_score;
        }
        return false;
    }

    bool detected = false;
    fifo_push(engine, samples, num_samples);

    while (engine->fifo_count >= LILYWARP_FRAME_LEN) {
        float features[LILYWARP_FEATURE_DIM];
        compute_frame_features(engine->sample_fifo, features);
        if (process_frame(engine, features)) {
            detected = true;
        }

        memmove(engine->sample_fifo, &engine->sample_fifo[LILYWARP_HOP_LEN],
                (size_t)(engine->fifo_count - LILYWARP_HOP_LEN) * sizeof(int16_t));
        engine->fifo_count -= LILYWARP_HOP_LEN;
    }

    if (out_best_score != NULL) {
        *out_best_score = engine->last_best_score;
    }

    return detected;
}

int lilywarp_extract_features(const int16_t *samples, int num_samples, float *out_features, int max_frames)
{
    if (samples == NULL || out_features == NULL || num_samples < LILYWARP_FRAME_LEN || max_frames <= 0) {
        return 0;
    }

    int frames = 0;
    for (int offset = 0; offset + LILYWARP_FRAME_LEN <= num_samples && frames < max_frames; offset += LILYWARP_HOP_LEN) {
        float *dst = &out_features[(size_t)frames * LILYWARP_FEATURE_DIM];
        compute_frame_features(&samples[offset], dst);
        frames++;
    }
    return frames;
}
