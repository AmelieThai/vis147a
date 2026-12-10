#pragma once
// TinyGestureSSD class order and seven-channel softmax follow the authors'
// MIT reference; see third_party/tinygesturessd/{LICENSE,provenance.json}.
// Resize/quantization implements the published Pillow RGB bilinear contract.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace corail {
constexpr int CAMERA_WIDTH = 320, CAMERA_HEIGHT = 240;
constexpr int MODEL_SIDE = 128, MODEL_CHANNELS = 3;
constexpr std::size_t INPUT_ELEMENTS = MODEL_SIDE * MODEL_SIDE * MODEL_CHANNELS;
constexpr std::size_t ANCHORS = 128, CLASSES_WITH_BACKGROUND = 7;
constexpr std::size_t CLASS_ELEMENTS = ANCHORS * CLASSES_WITH_BACKGROUND;
constexpr std::size_t RESIZE_SCRATCH_BYTES = MODEL_SIDE * CAMERA_HEIGHT * MODEL_CHANNELS;
constexpr int64_t RESULT_MAX_AGE_US = 1000000;
constexpr float MIN_CLASS_PROBABILITY = 0.60f;

enum class Gesture : uint8_t { NONE, PALM, FIST };
inline const char *gesture_name(Gesture gesture)
{
    return gesture == Gesture::PALM ? "PALM" : gesture == Gesture::FIST ? "FIST" : "NONE";
}
inline const char *category_name(int category)
{
    static constexpr const char *names[] = {"fist", "palm", "like", "ok", "peace", "point"};
    return category >= 0 && category < 6 ? names[category] : "none";
}
inline bool fresh(int64_t captured_at, int64_t now)
{
    return captured_at > 0 && now >= captured_at && now - captured_at <= RESULT_MAX_AGE_US;
}
struct Classification {
    Gesture gesture = Gesture::NONE;
    int score = 0;
    int category = -1; // six foreground classes; never background channel zero
    float probability = 0;
    bool valid = false;
};

inline Classification classify_logits(const int8_t *data, std::size_t size, int exponent,
                                     float threshold = MIN_CLASS_PROBABILITY)
{
    Classification out;
    if (!data || size != CLASS_ELEMENTS || exponent < -16 || exponent > 8 ||
        !std::isfinite(threshold) || threshold <= 0 || threshold > 1) return out;
    const float scale = std::ldexp(1.0f, exponent);
    float best = -1;
    for (std::size_t anchor = 0; anchor < ANCHORS; ++anchor) {
        const int8_t *row = data + anchor * CLASSES_WITH_BACKGROUND;
        float maximum = -INFINITY;
        for (std::size_t c = 0; c < CLASSES_WITH_BACKGROUND; ++c)
            maximum = std::max(maximum, row[c] * scale);
        float values[CLASSES_WITH_BACKGROUND], sum = 0;
        for (std::size_t c = 0; c < CLASSES_WITH_BACKGROUND; ++c) {
            values[c] = std::exp(row[c] * scale - maximum);
            sum += values[c];
        }
        // Find the global best of ALL six foreground classes before filtering.
        // A stronger 'like' must not be replaced by a weaker 'fist' elsewhere.
        for (std::size_t c = 1; c < CLASSES_WITH_BACKGROUND; ++c) {
            const float probability = values[c] / sum;
            if (probability > best) { best = probability; out.category = int(c) - 1; }
        }
    }
    out.valid = true;
    out.probability = best;
    // Compare the float BEFORE rounding the wire score (0.5996 is not 0.60).
    if (best >= threshold && (out.category == 0 || out.category == 1)) {
        out.gesture = out.category == 0 ? Gesture::FIST : Gesture::PALM;
        out.score = int(std::lround(best * 1000.0f));
    }
    return out;
}

inline int8_t quantize_byte(uint8_t value)
{
    // All released weights use exponent -7. There are no half-integer ties
    // for integer RGB bytes divided by255, so this matches numpy.rint exactly.
    return int8_t(std::min(127, (int(value) * 128 + 127) / 255));
}

// Separable triangular filtering, half-pixel centres, scaled support on
// downsampling and 22-bit coefficients match Pillow's RGB BILINEAR resize.
// The intermediate uint8 rounding is intentional, before the vertical pass.
class Bilinear128 {
    static constexpr int COEFF_BITS = 22, MAX_TAPS = 8;
    struct Coefficients { int first = 0, count = 0; int32_t weight[MAX_TAPS]{}; };
    std::array<Coefficients, MODEL_SIDE> horizontal_, vertical_;
    bool ready_ = false;

    static bool axis(int input, std::array<Coefficients, MODEL_SIDE> &plan)
    {
        const double scale = double(input) / MODEL_SIDE;
        const double filter_scale = std::max(1.0, scale);
        for (int out = 0; out < MODEL_SIDE; ++out) {
            const double centre = (out + .5) * scale;
            const int first = std::max(0, int(centre - filter_scale + .5));
            const int end = std::min(input, int(centre + filter_scale + .5));
            auto &c = plan[out]; c.first = first; c.count = end - first;
            if (c.count <= 0 || c.count > MAX_TAPS) return false;
            double weights[MAX_TAPS], sum = 0;
            for (int k = 0; k < c.count; ++k) {
                weights[k] = std::max(0.0, 1.0 - std::abs((first + k - centre + .5) / filter_scale));
                sum += weights[k];
            }
            if (sum <= 0) return false;
            for (int k = 0; k < c.count; ++k)
                c.weight[k] = int32_t(.5 + weights[k] / sum * (1 << COEFF_BITS));
        }
        return true;
    }
    static uint8_t pixel(int64_t sum)
    {
        return uint8_t(std::clamp<int64_t>(sum >> COEFF_BITS, 0, 255));
    }
public:
    bool init() { ready_ = axis(CAMERA_WIDTH, horizontal_) && axis(CAMERA_HEIGHT, vertical_); return ready_; }
    bool transform(const uint8_t *rgb, std::size_t rgb_size, int8_t *output,
                   std::size_t output_size, uint8_t *scratch, std::size_t scratch_size) const
    {
        if (!ready_ || !rgb || !output || !scratch ||
            rgb_size != CAMERA_WIDTH * CAMERA_HEIGHT * MODEL_CHANNELS ||
            output_size != INPUT_ELEMENTS || scratch_size < RESIZE_SCRATCH_BYTES) return false;
        for (int y = 0; y < CAMERA_HEIGHT; ++y) for (int x = 0; x < MODEL_SIDE; ++x) {
            const auto &c = horizontal_[x];
            for (int channel = 0; channel < MODEL_CHANNELS; ++channel) {
                int64_t sum = int64_t(1) << (COEFF_BITS - 1);
                for (int k = 0; k < c.count; ++k)
                    sum += int64_t(rgb[(y * CAMERA_WIDTH + c.first + k) * MODEL_CHANNELS + channel]) * c.weight[k];
                scratch[(y * MODEL_SIDE + x) * MODEL_CHANNELS + channel] = pixel(sum);
            }
        }
        for (int y = 0; y < MODEL_SIDE; ++y) for (int x = 0; x < MODEL_SIDE; ++x) {
            const auto &c = vertical_[y];
            for (int channel = 0; channel < MODEL_CHANNELS; ++channel) {
                int64_t sum = int64_t(1) << (COEFF_BITS - 1);
                for (int k = 0; k < c.count; ++k)
                    sum += int64_t(scratch[((c.first + k) * MODEL_SIDE + x) * MODEL_CHANNELS + channel]) * c.weight[k];
                output[(y * MODEL_SIDE + x) * MODEL_CHANNELS + channel] = quantize_byte(pixel(sum));
            }
        }
        return true;
    }
};
} // namespace corail
