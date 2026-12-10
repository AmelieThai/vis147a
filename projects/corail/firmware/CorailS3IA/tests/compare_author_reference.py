#!/usr/bin/env python3
"""Independent Pillow/NumPy golden checks of the real compiled C++ helper.

No inference or physical recognition is simulated or claimed. Test images and
logits exercise deterministic resize/quantization and the author's decoder.
"""
import hashlib
import json
from pathlib import Path
import subprocess
import sys

import numpy as np
from PIL import Image, __version__ as pillow_version

project = Path(__file__).resolve().parents[1]
binary = sys.argv[1]
vendor = project / "third_party/tinygesturessd"
provenance = json.loads((vendor / "provenance.json").read_text())
for name, record in provenance["files"].items():
    data = (vendor / name).read_bytes()
    assert len(data) == record["bytes"]
    assert hashlib.sha256(data).hexdigest() == record["sha256"], name

# Same contract as the archived upstream host's quantize_image(), using Pillow
# and NumPy rather than the implementation's separable integer resize.
def reference_input(rgb):
    image = Image.fromarray(rgb).resize((128, 128), Image.Resampling.BILINEAR)
    arr = np.asarray(image, dtype=np.float32) / 255.0
    return np.clip(np.rint(arr * 128.0), -128, 127).astype(np.int8).tobytes()

rng = np.random.default_rng(147)
y, x = np.indices((240, 320))
images = []
for channel in range(3):
    image = np.zeros((240, 320, 3), dtype=np.uint8)
    image[:, :, channel] = 255
    images.append(image)
images += [np.stack((x % 256, y % 256, (x + y) % 256), axis=2).astype(np.uint8),
           np.repeat((((x + y) % 2) * 255)[:, :, None], 3, axis=2).astype(np.uint8)]
images += [rng.integers(0, 256, (240, 320, 3), dtype=np.uint8) for _ in range(8)]
for index, image in enumerate(images):
    actual = subprocess.check_output([binary, "preprocess"], input=image.tobytes())
    golden = reference_input(image)
    assert actual == golden, ("Pillow bilinear/RGB/int8 mismatch", index,
                              sum(a != b for a, b in zip(actual, golden)))
    rotated = subprocess.check_output([binary, "preprocess_rotate"], input=image.tobytes())
    rotation_golden = np.rot90(np.frombuffer(golden, dtype=np.int8).reshape(128, 128, 3), k=-1).tobytes()
    assert rotated == rotation_golden, ("Clockwise90/model RGB triplet mismatch", index)

# Independent float64 vectorized reference of the upstream seven-way softmax.
def reference_output(logits):
    scaled = logits.astype(np.float64) * 0.125
    probabilities = np.exp(scaled - scaled.max(axis=1, keepdims=True))
    probabilities /= probabilities.sum(axis=1, keepdims=True)
    foreground = probabilities[:, 1:]
    anchor, category = np.unravel_index(np.argmax(foreground), foreground.shape)
    probability = float(foreground[anchor, category])
    gesture = ("FIST", "PALM")[category] if category < 2 and probability >= .60 else "NONE"
    score = int(np.floor(probability * 1000 + .5)) if gesture != "NONE" else 0
    return category, probability, gesture, score

cases = [np.zeros((128, 7), dtype=np.int8)]
for row in ([0, 40, 0, 0, 0, 0, 0], [0, 0, 40, 0, 0, 0, 0],
            [40, 32, 0, 0, 0, 0, 0], [0, 17, 0, 0, 0, 0, 0],
            [0, 18, 0, 0, 0, 0, 0], [60, 100, 60, 60, 60, 60, 60]):
    data = np.zeros((128, 7), dtype=np.int8); data[-1] = row; cases.append(data)
data = np.zeros((128, 7), dtype=np.int8)
data[0, 1] = 32; data[-1, 3] = 40; cases.append(data)
data = np.zeros((128, 7), dtype=np.int8)
data[:, 0] = 80; data[-1] = [0, 0, 40, 0, 0, 0, 0]; cases.append(data)
cases += [rng.integers(-32, 33, (128, 7), dtype=np.int8) for _ in range(64)]
for index, data in enumerate(cases):
    category, probability, gesture, score = subprocess.check_output(
        [binary, "classify"], input=data.tobytes(), text=False).decode().split()
    actual = (int(category), float(probability), gesture, int(score))
    expected = reference_output(data)
    assert actual[0] == expected[0] and actual[2:] == expected[2:], (index, actual, expected)
    assert abs(actual[1] - expected[1]) < 3e-7, (index, actual, expected)
print(f"PASS {len(images)} full-frame Pillow {pillow_version}/NumPy input goldens (49152 bytes each), "
      f"{len(images)} clockwise90 np.rot90(k=-1) goldens, "
      f"{len(cases)} seven-channel decoder goldens; model/source/license SHA verified")
