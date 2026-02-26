#include "lilywarp_model.h"
#include <stddef.h>

/*
 * Placeholder model.
 * Run tools/lilywarp/train_lilywarp_hilily.py with your own recordings to generate
 * a trained replacement file containing real template features.
 */
const lilywarp_model_t g_lilywarp_hilily_model = {
    .version = 1,
    .feature_dim = LILYWARP_FEATURE_DIM,
    .num_templates = 0,
    .templates = NULL,
    .detect_threshold = 6.0f,
    .vad_on_db = -42.0f,
    .vad_off_db = -48.0f,
    .min_utt_frames = 18,
    .max_utt_frames = 96,
    .silence_to_end_frames = 10,
    .cooldown_frames = 45,
};
