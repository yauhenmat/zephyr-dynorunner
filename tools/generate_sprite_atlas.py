#!/usr/bin/env python3

from pathlib import Path

from PIL import Image


project_root = Path(__file__).resolve().parents[1]
source_path = project_root / "third_party/dinorunner/demo/assets/100-offline-sprite.png"
output_path = project_root / "src/sprite_atlas_data.h"

image = Image.open(source_path).convert("L")
width, height = image.size
stride = (width + 7) // 8
pixels = image.load()
packed = bytearray(stride * height)

for y in range(height):
	for x in range(width):
		if pixels[x, y] != 0:
			packed[y * stride + x // 8] |= 1 << (7 - x % 8)

lines = [
	"/* SPDX-License-Identifier: GPL-3.0-or-later */",
	"/* Generated from the upstream 100-offline-sprite.png atlas. */",
	f"#define DINORUNNER_ATLAS_WIDTH {width}",
	f"#define DINORUNNER_ATLAS_HEIGHT {height}",
	f"#define DINORUNNER_ATLAS_STRIDE {stride}",
	"static const uint8_t dinorunner_atlas_bits[DINORUNNER_ATLAS_STRIDE * DINORUNNER_ATLAS_HEIGHT] = {",
]

for offset in range(0, len(packed), 16):
	values = ", ".join(f"0x{value:02x}" for value in packed[offset:offset + 16])
	lines.append(f"\t{values},")

lines.append("};")
output_path.write_text("\n".join(lines) + "\n", encoding="ascii")
print(f"Wrote {output_path.relative_to(project_root)} ({len(packed)} bytes)")