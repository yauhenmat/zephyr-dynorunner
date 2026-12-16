#!/usr/bin/env python3

import math
import struct
import wave
from pathlib import Path


PROJECT_ROOT = Path(__file__).resolve().parents[1]
SOUND_DIRECTORY = PROJECT_ROOT / "third_party/dinorunner/demo/assets"
OUTPUT_PATH = PROJECT_ROOT / "src/sound_samples.h"
SAMPLE_RATE = 22050
TARGET_RMS = 6000
PEAK_LIMIT = 28000


def load_mono_samples(filename):
	path = SOUND_DIRECTORY / filename
	with wave.open(str(path), "rb") as wav:
		if wav.getnchannels() != 2 or wav.getsampwidth() != 2 or wav.getframerate() != 44100:
			raise ValueError(f"Unsupported WAV format: {path}")

		frames = list(struct.iter_unpack("<hh", wav.readframes(wav.getnframes())))

	mono_samples = []
	for index in range(0, len(frames) - 1, 2):
		left_a, right_a = frames[index]
		left_b, right_b = frames[index + 1]
		mono_samples.append((left_a + right_a + left_b + right_b) // 4)

	rms = math.sqrt(sum(sample * sample for sample in mono_samples) / len(mono_samples))
	peak = max(abs(sample) for sample in mono_samples)
	gain = min(TARGET_RMS / rms, PEAK_LIMIT / peak)
	samples = [
		max(0, min(255, (round(sample * gain) + 32896) >> 8))
		for sample in mono_samples
	]

	return samples


clips = {
	"jump": load_mono_samples("jump.wav"),
	"score": load_mono_samples("point.wav"),
	"hit": load_mono_samples("die.wav"),
}

lines = [
	"/* SPDX-License-Identifier: GPL-3.0-or-later */",
	"/* Generated from the pinned Dinorunner demo WAV assets. */",
	"#ifndef DINORUNNER_SOUND_SAMPLES_H_",
	"#define DINORUNNER_SOUND_SAMPLES_H_",
	"",
	"#include <stdint.h>",
	"",
	f"#define SOUND_SAMPLE_RATE {SAMPLE_RATE}",
	f"#define SOUND_MAX_SAMPLE_COUNT {max(map(len, clips.values()))}",
]

for name, samples in clips.items():
	lines.append(f"static const uint8_t sound_{name}_samples[] = {{")
	for offset in range(0, len(samples), 16):
		values = ", ".join(str(value) for value in samples[offset:offset + 16])
		lines.append(f"\t{values},")
	lines.append("};")
	lines.append(f"#define SOUND_{name.upper()}_SAMPLE_COUNT \\")
	lines.append(f"\t(sizeof(sound_{name}_samples) / sizeof(sound_{name}_samples[0]))")
	lines.append("")

lines.append("#endif")
OUTPUT_PATH.write_text("\n".join(lines) + "\n", encoding="ascii")

for name, samples in clips.items():
	print(f"{name}: {len(samples)} samples")
print(f"Wrote {OUTPUT_PATH.relative_to(PROJECT_ROOT)}")