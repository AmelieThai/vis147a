#pragma once
#include <cstddef>
#include <cstdint>

namespace corail {
// Mounting correction for this board: fingers pointing left become upright.
// Change this compile-time constant only after checking a real SNAP image.
constexpr int MODEL_INPUT_ROTATION_CW_DEGREES = 90;
static_assert(MODEL_INPUT_ROTATION_CW_DEGREES == 0 || MODEL_INPUT_ROTATION_CW_DEGREES == 90 ||
              MODEL_INPUT_ROTATION_CW_DEGREES == 180 || MODEL_INPUT_ROTATION_CW_DEGREES == 270);

inline bool rotate_model_input_cw(int8_t *data, std::size_t size,
                                 int width, int height, int channels,
                                 int degrees = MODEL_INPUT_ROTATION_CW_DEGREES)
{
    // This model accepts exactly one square NHWC128x128RGB image.
    if (!data || width != 128 || height != 128 || channels != 3 || size != 128 * 128 * 3 ||
        (degrees != 0 && degrees != 90 && degrees != 180 && degrees != 270)) return false;
    // Four-pixel cycles preserve each RGB triplet; no extra image allocation.
    for (int turn = 0; turn < degrees / 90; ++turn) {
        for (int layer = 0; layer < width / 2; ++layer) {
            const int last = width - 1 - layer;
            for (int x = layer; x < last; ++x) {
                const int offset = x - layer;
                const int top = (layer * width + x) * channels;
                const int right = (x * width + last) * channels;
                const int bottom = (last * width + last - offset) * channels;
                const int left = ((last - offset) * width + layer) * channels;
                for (int channel = 0; channel < channels; ++channel) {
                    const int8_t value = data[top + channel];
                    data[top + channel] = data[left + channel];
                    data[left + channel] = data[bottom + channel];
                    data[bottom + channel] = data[right + channel];
                    data[right + channel] = value;
                }
            }
        }
    }
    return true;
}
} // namespace corail
