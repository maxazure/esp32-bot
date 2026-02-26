#!/usr/bin/env python3
"""
Train a template-based "hilily" wake model for LilyWarp.

Usage:
  python3 tools/lilywarp/train_lilywarp_hilily.py \
    --positive-dir data/hilily/positive \
    --negative-dir data/hilily/negative \
    --output-c main/lilywarp/lilywarp_model_hilily.c \
    --report notes/hilily_train_report.json
"""

from __future__ import annotations

import argparse
import json
import math
import statistics
import struct
import sys
import wave
from pathlib import Path
from typing import Iterable, List, Sequence, Tuple

SAMPLE_RATE = 16000
FRAME_LEN = 320
HOP_LEN = 160
FEATURE_DIM = 10
BAND_FREQS = [280.0, 430.0, 620.0, 820.0, 1100.0, 1450.0, 1900.0, 2500.0]


def list_wavs(directory: Path) -> List[Path]:
    return sorted([p for p in directory.rglob("*.wav") if p.is_file()])


def read_wav_mono_int16(path: Path) -> Tuple[List[int], int]:
    with wave.open(str(path), "rb") as wf:
        n_channels = wf.getnchannels()
        sample_width = wf.getsampwidth()
        sample_rate = wf.getframerate()
        n_frames = wf.getnframes()
        raw = wf.readframes(n_frames)

    if sample_width != 2:
        raise ValueError(f"{path}: only 16-bit PCM WAV is supported")

    total_samples = n_frames * n_channels
    samples = list(struct.unpack("<" + "h" * total_samples, raw))
    if n_channels == 1:
        mono = samples
    else:
        mono = []
        for i in range(0, len(samples), n_channels):
            mono.append(int(sum(samples[i : i + n_channels]) / n_channels))

    return mono, sample_rate


def resample_linear(samples: Sequence[int], src_rate: int, dst_rate: int) -> List[int]:
    if src_rate == dst_rate:
        return list(samples)
    if not samples:
        return []

    ratio = dst_rate / src_rate
    out_len = max(1, int(round(len(samples) * ratio)))
    out = [0] * out_len
    for i in range(out_len):
        src_pos = i / ratio
        lo = int(src_pos)
        hi = min(lo + 1, len(samples) - 1)
        frac = src_pos - lo
        value = samples[lo] * (1.0 - frac) + samples[hi] * frac
        out[i] = int(round(value))
    return out


def trim_silence(samples: Sequence[int], threshold: int = 400) -> List[int]:
    if not samples:
        return []

    start = 0
    end = len(samples) - 1
    while start < len(samples) and abs(samples[start]) < threshold:
        start += 1
    while end > start and abs(samples[end]) < threshold:
        end -= 1

    if start >= end:
        return []
    return list(samples[start : end + 1])


def clamp(v: float, lo: float, hi: float) -> float:
    return max(lo, min(hi, v))


def frame_features(frame: Sequence[int]) -> List[float]:
    assert len(frame) == FRAME_LEN

    energy_sum = 0.0
    zcr = 0
    prev_sign = 0
    for i, s in enumerate(frame):
        x = s / 32768.0
        energy_sum += x * x
        sign = 1 if s >= 0 else -1
        if i > 0 and sign != prev_sign:
            zcr += 1
        prev_sign = sign

    rms = math.sqrt(energy_sum / FRAME_LEN)
    energy_db = 20.0 * math.log10(rms + 1e-8)
    energy_db = clamp(energy_db, -120.0, 20.0)
    features = [energy_db, zcr / FRAME_LEN]

    band_logs = []
    for freq in BAND_FREQS:
        coeff = 2.0 * math.cos(2.0 * math.pi * freq / SAMPLE_RATE)
        q0 = q1 = q2 = 0.0
        for s in frame:
            x = s / 32768.0
            q0 = coeff * q1 - q2 + x
            q2 = q1
            q1 = q0
        power = q1 * q1 + q2 * q2 - coeff * q1 * q2
        band_logs.append(math.log(power + 1e-8))

    features.extend(band_logs)
    return features


def extract_features(samples: Sequence[int]) -> List[List[float]]:
    if len(samples) < FRAME_LEN:
        return []
    seq = []
    for off in range(0, len(samples) - FRAME_LEN + 1, HOP_LEN):
        seq.append(frame_features(samples[off : off + FRAME_LEN]))
    return seq


def interp_sequence(seq: Sequence[Sequence[float]], target_len: int) -> List[List[float]]:
    if not seq:
        return []
    if len(seq) == target_len:
        return [list(v) for v in seq]
    if target_len <= 1:
        return [list(seq[0])]

    out = []
    src_max = len(seq) - 1
    for i in range(target_len):
        pos = i * src_max / (target_len - 1)
        lo = int(math.floor(pos))
        hi = min(lo + 1, src_max)
        frac = pos - lo
        vec = []
        for d in range(FEATURE_DIM):
            v = seq[lo][d] * (1.0 - frac) + seq[hi][d] * frac
            vec.append(v)
        out.append(vec)
    return out


def dtw_frame_dist(a: Sequence[float], b: Sequence[float]) -> float:
    dist = 0.25 * (a[0] - b[0]) ** 2
    dist += 0.75 * (a[1] - b[1]) ** 2
    for d in range(2, FEATURE_DIM):
        dist += (a[d] - b[d]) ** 2
    return dist


def dtw_distance(templ: Sequence[Sequence[float]], inp: Sequence[Sequence[float]]) -> float:
    if not templ or not inp:
        return float("inf")
    t_len = len(templ)
    i_len = len(inp)
    prev = [float("inf")] * (t_len + 1)
    curr = [float("inf")] * (t_len + 1)
    prev[0] = 0.0

    window = max(3, t_len // 5)

    for i in range(1, i_len + 1):
        for j in range(t_len + 1):
            curr[j] = float("inf")
        in_vec = inp[i - 1]
        center = (i * t_len) // i_len
        j_start = max(1, center - window)
        j_end = min(t_len, center + window)
        for j in range(j_start, j_end + 1):
            cost = dtw_frame_dist(in_vec, templ[j - 1])
            curr[j] = cost + min(prev[j], curr[j - 1], prev[j - 1])
        prev, curr = curr, prev

    base = prev[t_len] / (t_len + i_len)
    ratio = max(t_len, i_len) / max(1, min(t_len, i_len))
    length_penalty = 1.0 + 1.5 * (ratio - 1.0)
    return base * length_penalty


def percentile(values: Sequence[float], pct: float) -> float:
    if not values:
        return float("nan")
    if len(values) == 1:
        return values[0]
    v = sorted(values)
    pos = (len(v) - 1) * pct
    lo = int(math.floor(pos))
    hi = int(math.ceil(pos))
    if lo == hi:
        return v[lo]
    frac = pos - lo
    return v[lo] * (1.0 - frac) + v[hi] * frac


def choose_threshold(pos_scores: Sequence[float], neg_scores: Sequence[float]) -> Tuple[float, dict]:
    if not pos_scores:
        return 6.0, {"reason": "no_positive_scores"}

    candidates = sorted(set(pos_scores + list(neg_scores)))
    if not candidates:
        return 6.0, {"reason": "no_candidates"}

    best_thr = candidates[len(candidates) // 2]
    best_err = float("inf")
    best_frr = 1.0
    best_far = 1.0

    for thr in candidates:
        false_reject = sum(1 for s in pos_scores if s > thr) / max(1, len(pos_scores))
        false_accept = sum(1 for s in neg_scores if s <= thr) / max(1, len(neg_scores))
        err = false_reject + false_accept
        if err < best_err:
            best_err = err
            best_thr = thr
            best_frr = false_reject
            best_far = false_accept

    return best_thr, {"frr": best_frr, "far": best_far, "combined_error": best_err}


def flatten(seq: Sequence[Sequence[float]]) -> List[float]:
    out: List[float] = []
    for row in seq:
        out.extend(row)
    return out


def write_model_c(path: Path,
                  template_seq: Sequence[Sequence[float]],
                  threshold: float,
                  word: str,
                  stats: dict) -> None:
    flat = flatten(template_seq)
    lines = []
    lines.append('#include "lilywarp_model.h"')
    lines.append("")
    lines.append("/*")
    lines.append(f" * Auto-generated by tools/lilywarp/train_lilywarp_hilily.py for wake word: {word}")
    lines.append(f" * Template frames: {len(template_seq)}")
    lines.append(f" * Threshold: {threshold:.6f}")
    lines.append(" */")
    lines.append("")
    lines.append("static const float s_hilily_template_0[] = {")
    for i in range(0, len(flat), FEATURE_DIM):
        row = ", ".join(f"{x:.6f}f" for x in flat[i : i + FEATURE_DIM])
        lines.append(f"    {row},")
    lines.append("};")
    lines.append("")
    lines.append("static const lilywarp_template_t s_hilily_templates[] = {")
    lines.append("    {")
    lines.append(f"        .num_frames = {len(template_seq)},")
    lines.append("        .features = s_hilily_template_0,")
    lines.append("    },")
    lines.append("};")
    lines.append("")
    lines.append("const lilywarp_model_t g_lilywarp_hilily_model = {")
    lines.append("    .version = 1,")
    lines.append("    .feature_dim = LILYWARP_FEATURE_DIM,")
    lines.append("    .num_templates = 1,")
    lines.append("    .templates = s_hilily_templates,")
    lines.append(f"    .detect_threshold = {threshold:.6f}f,")
    lines.append("    .vad_on_db = -42.0f,")
    lines.append("    .vad_off_db = -48.0f,")
    lines.append("    .min_utt_frames = 18,")
    lines.append("    .max_utt_frames = 96,")
    lines.append("    .silence_to_end_frames = 10,")
    lines.append("    .cooldown_frames = 45,")
    lines.append("};")
    lines.append("")
    lines.append("/*")
    lines.append(f" * Training stats: {json.dumps(stats, ensure_ascii=True)}")
    lines.append(" */")

    path.write_text("\n".join(lines), encoding="utf-8")


def load_feature_sequences(paths: Iterable[Path]) -> List[List[List[float]]]:
    sequences = []
    for wav_path in paths:
        try:
            samples, sr = read_wav_mono_int16(wav_path)
            samples = resample_linear(samples, sr, SAMPLE_RATE)
            samples = trim_silence(samples)
            seq = extract_features(samples)
            if len(seq) >= 12:
                sequences.append(seq)
            else:
                print(f"[WARN] skip short sample: {wav_path} ({len(seq)} frames)")
        except Exception as exc:
            print(f"[WARN] skip {wav_path}: {exc}")
    return sequences


def main() -> int:
    parser = argparse.ArgumentParser(description="Train template-based hilily wake model")
    parser.add_argument("--positive-dir", required=True, type=Path, help="Directory containing positive hilily wavs")
    parser.add_argument("--negative-dir", type=Path, default=None, help="Directory containing negative wavs")
    parser.add_argument("--output-c", type=Path, default=Path("main/lilywarp/lilywarp_model_hilily.c"))
    parser.add_argument("--report", type=Path, default=None, help="Optional JSON report output path")
    parser.add_argument("--word", default="hilily")
    args = parser.parse_args()

    if not args.positive_dir.exists():
        print(f"[ERR] positive dir not found: {args.positive_dir}")
        return 2

    pos_files = list_wavs(args.positive_dir)
    if len(pos_files) < 3:
        print("[ERR] need at least 3 positive WAV files")
        return 2

    print(f"[INFO] positive files: {len(pos_files)}")
    pos_sequences = load_feature_sequences(pos_files)
    if len(pos_sequences) < 3:
        print("[ERR] not enough usable positive samples after preprocessing")
        return 2

    lengths = [len(s) for s in pos_sequences]
    target_len = int(statistics.median(lengths))
    target_len = max(24, min(80, target_len))

    aligned = [interp_sequence(seq, target_len) for seq in pos_sequences]
    template = []
    for f in range(target_len):
        row = []
        for d in range(FEATURE_DIM):
            row.append(sum(seq[f][d] for seq in aligned) / len(aligned))
        template.append(row)

    pos_scores = [dtw_distance(template, seq) for seq in pos_sequences]

    neg_scores: List[float] = []
    neg_used = 0
    if args.negative_dir and args.negative_dir.exists():
        neg_files = list_wavs(args.negative_dir)
        print(f"[INFO] negative files: {len(neg_files)}")
        neg_sequences = load_feature_sequences(neg_files)
        neg_scores = [dtw_distance(template, seq) for seq in neg_sequences]
        neg_used = len(neg_scores)

    threshold, decision = choose_threshold(pos_scores, neg_scores)

    stats = {
        "positive_files": len(pos_files),
        "positive_used": len(pos_sequences),
        "negative_used": neg_used,
        "template_frames": target_len,
        "pos_score_min": min(pos_scores),
        "pos_score_p95": percentile(pos_scores, 0.95),
        "pos_score_max": max(pos_scores),
        "neg_score_min": min(neg_scores) if neg_scores else None,
        "neg_score_p05": percentile(neg_scores, 0.05) if neg_scores else None,
        "neg_score_max": max(neg_scores) if neg_scores else None,
        "threshold": threshold,
        "decision": decision,
    }

    args.output_c.parent.mkdir(parents=True, exist_ok=True)
    write_model_c(args.output_c, template, threshold, args.word, stats)
    print(f"[OK] model written: {args.output_c}")
    print(json.dumps(stats, ensure_ascii=True, indent=2))

    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(stats, ensure_ascii=True, indent=2), encoding="utf-8")
        print(f"[OK] report written: {args.report}")

    return 0


if __name__ == "__main__":
    sys.exit(main())
