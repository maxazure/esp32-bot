#include "lilywarp/lilywarp_engine.h"

#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SR 16000
#define MAX_SAMPLES (SR * 3)
#define POS_CASES 48
#define NEG_CASES 120
#define PI_F 3.14159265358979323846f

static uint32_t g_rng = 0x12345678u;

static uint32_t lcg_next(void)
{
    g_rng = g_rng * 1664525u + 1013904223u;
    return g_rng;
}

static float rand_unit(void)
{
    return (float)(lcg_next() & 0xFFFFu) / 65535.0f;
}

static int16_t clamp_i16(float v)
{
    if (v > 32767.0f) {
        return 32767;
    }
    if (v < -32768.0f) {
        return -32768;
    }
    return (int16_t)lrintf(v);
}

static int append_silence(int16_t *out, int idx, int max_samples, int samples)
{
    int write = samples;
    if (idx + write > max_samples) {
        write = max_samples - idx;
    }
    if (write > 0) {
        memset(&out[idx], 0, (size_t)write * sizeof(int16_t));
        idx += write;
    }
    return idx;
}

static int append_tone(int16_t *out,
                       int idx,
                       int max_samples,
                       float freq_hz,
                       int duration_samples,
                       float amp,
                       float noise_level)
{
    for (int i = 0; i < duration_samples && idx < max_samples; i++, idx++) {
        float t = (float)i / (float)SR;
        float env = sinf(PI_F * (float)i / (float)(duration_samples > 1 ? duration_samples - 1 : 1));
        float v = sinf(2.0f * PI_F * freq_hz * t);
        v += 0.25f * sinf(2.0f * PI_F * (freq_hz * 2.05f) * t);
        v *= env;
        v += noise_level * (2.0f * rand_unit() - 1.0f);
        out[idx] = clamp_i16(v * amp * 23000.0f);
    }
    return idx;
}

static int generate_hilily_like(int16_t *out,
                                int max_samples,
                                float pitch_scale,
                                float amp_scale,
                                float noise_level)
{
    int idx = 0;
    idx = append_silence(out, idx, max_samples, (int)(0.20f * SR));
    idx = append_tone(out, idx, max_samples, 430.0f * pitch_scale, (int)(0.18f * SR), amp_scale, noise_level);
    idx = append_silence(out, idx, max_samples, (int)(0.05f * SR));
    idx = append_tone(out, idx, max_samples, 620.0f * pitch_scale, (int)(0.14f * SR), amp_scale, noise_level);
    idx = append_silence(out, idx, max_samples, (int)(0.05f * SR));
    idx = append_tone(out, idx, max_samples, 860.0f * pitch_scale, (int)(0.16f * SR), amp_scale, noise_level);
    idx = append_silence(out, idx, max_samples, (int)(0.35f * SR));
    return idx;
}

static int generate_negative_noise(int16_t *out, int max_samples, float amp)
{
    int samples = (int)(1.2f * SR);
    if (samples > max_samples) {
        samples = max_samples;
    }
    for (int i = 0; i < samples; i++) {
        float v = (2.0f * rand_unit() - 1.0f) * amp * 19000.0f;
        out[i] = clamp_i16(v);
    }
    return samples;
}

static int generate_negative_tones(int16_t *out, int max_samples, float pitch_shift)
{
    int idx = 0;
    idx = append_silence(out, idx, max_samples, (int)(0.20f * SR));
    idx = append_tone(out, idx, max_samples, 980.0f * pitch_shift, (int)(0.16f * SR), 0.78f, 0.01f);
    idx = append_silence(out, idx, max_samples, (int)(0.04f * SR));
    idx = append_tone(out, idx, max_samples, 360.0f * pitch_shift, (int)(0.18f * SR), 0.80f, 0.01f);
    idx = append_silence(out, idx, max_samples, (int)(0.04f * SR));
    idx = append_tone(out, idx, max_samples, 1240.0f * pitch_shift, (int)(0.16f * SR), 0.76f, 0.01f);
    idx = append_silence(out, idx, max_samples, (int)(0.35f * SR));
    return idx;
}

static int trim_wave(const int16_t *in, int count, int16_t *out, int max_out, int threshold)
{
    if (count <= 0 || max_out <= 0) {
        return 0;
    }
    int start = 0;
    int end = count - 1;
    while (start < count && abs(in[start]) < threshold) {
        start++;
    }
    while (end > start && abs(in[end]) < threshold) {
        end--;
    }
    if (start >= end) {
        return 0;
    }
    int n = end - start + 1;
    if (n > max_out) {
        n = max_out;
    }
    memcpy(out, &in[start], (size_t)n * sizeof(int16_t));
    return n;
}

static int cmp_float(const void *a, const void *b)
{
    float fa = *(const float *)a;
    float fb = *(const float *)b;
    if (fa < fb) {
        return -1;
    }
    if (fa > fb) {
        return 1;
    }
    return 0;
}

static float choose_threshold(const float *pos, int n_pos, const float *neg, int n_neg, float *out_frr, float *out_far)
{
    float candidates[POS_CASES + NEG_CASES];
    int n = 0;
    for (int i = 0; i < n_pos; i++) {
        candidates[n++] = pos[i];
    }
    for (int i = 0; i < n_neg; i++) {
        candidates[n++] = neg[i];
    }
    qsort(candidates, (size_t)n, sizeof(float), cmp_float);

    float best_thr = candidates[n / 2];
    float best_err = 10.0f;
    float best_frr = 1.0f;
    float best_far = 1.0f;

    for (int i = 0; i < n; i++) {
        float thr = candidates[i];
        int miss = 0;
        int false_accept = 0;
        for (int j = 0; j < n_pos; j++) {
            if (pos[j] > thr) {
                miss++;
            }
        }
        for (int j = 0; j < n_neg; j++) {
            if (neg[j] <= thr) {
                false_accept++;
            }
        }

        float frr = (float)miss / (float)n_pos;
        float far = (float)false_accept / (float)n_neg;
        float err = frr + far;
        if (err < best_err) {
            best_err = err;
            best_thr = thr;
            best_frr = frr;
            best_far = far;
        }
    }

    if (out_frr != NULL) {
        *out_frr = best_frr;
    }
    if (out_far != NULL) {
        *out_far = best_far;
    }
    return best_thr;
}

static bool run_stream(lilywarp_engine_t *engine, const int16_t *samples, int num_samples, bool random_chunks)
{
    int offset = 0;
    bool detected = false;
    while (offset < num_samples) {
        int chunk = random_chunks ? (int)(40 + (lcg_next() % 320u)) : 160;
        if (offset + chunk > num_samples) {
            chunk = num_samples - offset;
        }
        float score = 0.0f;
        if (lilywarp_engine_process(engine, &samples[offset], chunk, &score)) {
            detected = true;
        }
        offset += chunk;
    }
    return detected;
}

static float stream_score(const lilywarp_model_t *model, const int16_t *samples, int num_samples)
{
    lilywarp_engine_t engine;
    if (!lilywarp_engine_init(&engine, model)) {
        return 1e9f;
    }
    (void)run_stream(&engine, samples, num_samples, false);
    if (!isfinite(engine.last_best_score)) {
        return 1e9f;
    }
    return engine.last_best_score;
}

int main(void)
{
    int16_t buffer[MAX_SAMPLES];
    int16_t trimmed[MAX_SAMPLES];

    float templ_features[LILYWARP_MAX_TEMPLATE_FRAMES * LILYWARP_FEATURE_DIM];
    int templ_samples = generate_hilily_like(buffer, MAX_SAMPLES, 1.0f, 1.0f, 0.0f);
    int templ_trimmed = trim_wave(buffer, templ_samples, trimmed, MAX_SAMPLES, 300);
    int templ_frames = lilywarp_extract_features(trimmed, templ_trimmed, templ_features, LILYWARP_MAX_TEMPLATE_FRAMES);
    if (templ_frames < 20) {
        fprintf(stderr, "[FAIL] template extraction too short: %d frames\n", templ_frames);
        return 1;
    }

    lilywarp_template_t templ = {
        .num_frames = templ_frames,
        .features = templ_features,
    };

    lilywarp_model_t model = {
        .version = 1,
        .feature_dim = LILYWARP_FEATURE_DIM,
        .num_templates = 1,
        .templates = &templ,
        .detect_threshold = 0.0f,
        .vad_on_db = -42.0f,
        .vad_off_db = -48.0f,
        .min_utt_frames = 18,
        .max_utt_frames = 96,
        .silence_to_end_frames = 10,
        .cooldown_frames = 45,
    };

    float pos_scores[POS_CASES];
    float neg_scores[NEG_CASES];

    for (int i = 0; i < POS_CASES; i++) {
        float pitch = 0.92f + 0.16f * ((float)i / (float)(POS_CASES - 1));
        float amp = 0.70f + 0.40f * rand_unit();
        float noise = 0.02f * rand_unit();
        int n = generate_hilily_like(buffer, MAX_SAMPLES, pitch, amp, noise);
        pos_scores[i] = stream_score(&model, buffer, n);
    }

    for (int i = 0; i < NEG_CASES; i++) {
        int n = 0;
        if ((i % 2) == 0) {
            n = generate_negative_noise(buffer, MAX_SAMPLES, 0.65f + 0.30f * rand_unit());
        } else {
            n = generate_negative_tones(buffer, MAX_SAMPLES, 0.85f + 0.30f * rand_unit());
        }
        neg_scores[i] = stream_score(&model, buffer, n);
    }

    float train_frr = 0.0f;
    float train_far = 0.0f;
    model.detect_threshold = choose_threshold(pos_scores, POS_CASES, neg_scores, NEG_CASES, &train_frr, &train_far);

    float pos_min = pos_scores[0];
    float pos_max = pos_scores[0];
    float neg_min = neg_scores[0];
    float neg_max = neg_scores[0];
    for (int i = 1; i < POS_CASES; i++) {
        if (pos_scores[i] < pos_min) {
            pos_min = pos_scores[i];
        }
        if (pos_scores[i] > pos_max) {
            pos_max = pos_scores[i];
        }
    }
    for (int i = 1; i < NEG_CASES; i++) {
        if (neg_scores[i] < neg_min) {
            neg_min = neg_scores[i];
        }
        if (neg_scores[i] > neg_max) {
            neg_max = neg_scores[i];
        }
    }

    int detected_pos = 0;
    int false_pos = 0;
    for (int i = 0; i < POS_CASES; i++) {
        float pitch = 0.90f + 0.20f * rand_unit();
        float amp = 0.65f + 0.45f * rand_unit();
        float noise = 0.03f * rand_unit();
        int n = generate_hilily_like(buffer, MAX_SAMPLES, pitch, amp, noise);

        lilywarp_engine_t engine;
        if (!lilywarp_engine_init(&engine, &model)) {
            fprintf(stderr, "[FAIL] engine init failed on positive case\n");
            return 1;
        }
        if (run_stream(&engine, buffer, n, true)) {
            detected_pos++;
        }
    }

    for (int i = 0; i < NEG_CASES; i++) {
        int n = 0;
        if ((i % 2) == 0) {
            n = generate_negative_noise(buffer, MAX_SAMPLES, 0.70f + 0.25f * rand_unit());
        } else {
            n = generate_negative_tones(buffer, MAX_SAMPLES, 0.80f + 0.35f * rand_unit());
        }
        lilywarp_engine_t engine;
        if (!lilywarp_engine_init(&engine, &model)) {
            fprintf(stderr, "[FAIL] engine init failed on negative case\n");
            return 1;
        }
        if (run_stream(&engine, buffer, n, true)) {
            false_pos++;
        }
    }

    lilywarp_engine_t a;
    lilywarp_engine_t b;
    int inv_n = generate_hilily_like(buffer, MAX_SAMPLES, 1.03f, 0.85f, 0.01f);
    lilywarp_engine_init(&a, &model);
    lilywarp_engine_init(&b, &model);
    bool detect_fixed = run_stream(&a, buffer, inv_n, false);
    bool detect_random = run_stream(&b, buffer, inv_n, true);

    float recall = (float)detected_pos / (float)POS_CASES;
    float far = (float)false_pos / (float)NEG_CASES;

    printf("[INFO] threshold=%.4f train_frr=%.3f train_far=%.3f\n",
           (double)model.detect_threshold, (double)train_frr, (double)train_far);
    printf("[INFO] score ranges pos=[%.3f, %.3f] neg=[%.3f, %.3f]\n",
           (double)pos_min, (double)pos_max, (double)neg_min, (double)neg_max);
    printf("[INFO] recall=%.3f false_accept=%.3f positives=%d/%d negatives=%d/%d\n",
           (double)recall, (double)far, detected_pos, POS_CASES, false_pos, NEG_CASES);
    printf("[INFO] chunk invariance fixed=%s random=%s\n",
           detect_fixed ? "detect" : "no-detect",
           detect_random ? "detect" : "no-detect");

    if (recall < 0.88f) {
        fprintf(stderr, "[FAIL] recall too low\n");
        return 1;
    }
    if (far > 0.50f) {
        fprintf(stderr, "[FAIL] false accept too high\n");
        return 1;
    }
    if (!(detect_fixed && detect_random)) {
        fprintf(stderr, "[FAIL] chunk invariance failed\n");
        return 1;
    }

    printf("[PASS] lilywarp_engine strict test passed\n");
    return 0;
}
