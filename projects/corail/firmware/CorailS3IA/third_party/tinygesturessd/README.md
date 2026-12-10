# TinyGestureSSD — pinned model and reference

Authors: Youcef Harmouni, Abdelaziz Bellili, Walid Touzout (IGEE, 2026).
Source: https://github.com/XareDev/tinygesturessd
Commit: `cbae4ec0ca308719676b929b67e19916d81b7ba1`.
Paper: *Deploying Lightweight Vision Models on the ESP32-S3: A Case Study in the ESP-DL Inference Pipeline*.

The code in `reference/` is unmodified upstream source under MIT (complete
notice in `LICENSE`). The released model weights are under CC BY-NC-SA 4.0,
**not MIT** (complete terms in `LICENSE-DOCS`). Attribution, indication of
changes, non-commercial use and share-alike requirements apply to the material
covered by that licence. No HaGRID images or dataset are redistributed here.

The model is the pretrained width-1.0 QAT INT8 export, copied without changes
from `models/pretrained/gesture_ssdlite_qat.espdl` in the pinned repository.
Size: 658464 bytes. SHA256:
`1e7ade60dc7410f2fbb8b11d78b714640d09cd88969bfa2dca6fc829fd492619`.
`provenance.json` records URLs, lengths and hashes of every copied file.

Input: RGB NHWC INT8 `[1,128,128,3]`, exponent -7. The upstream host uses
Pillow BILINEAR RGB resize and `clip(rint(pixel/255*128),-128,127)`.
No ImageNet normalization, RGB/BGR swap or subtract-128 operation.
Output: `cls_logits` INT8 `[1,128,7]`, exponent -3, and `loc_preds`
INT8 `[1,128,4]`, exponent -3. Class channels are background, fist, palm,
like, ok, peace, point. Softmax includes all seven channels; choose the global
best foreground class before filtering supported actions.

Corail adaptations: on-board GC0308 capture replaces upstream USB image input;
the current RGB565BE-to-RGB888 converter is retained. The real classifier
maps only palm/fist to PALM/FIST. Background/low confidence/other classes/errors
produce NONE. Corail uses threshold0.60 instead of the upstream0.50 and rejects
results older than1 second. No speed or box-shape heuristic classifies gestures.
The model assumes one hand and does not count or reliably reject multiple hands.

The authors report macro-F1 83.94% and accuracy75.06% for this INT8 model on
their433-image validation split, and about469ms inference on their S3 setup.
These are upstream results, **not measurements or validation of this camera**.
No new training, modified weights or invented dataset was used for Corail.
