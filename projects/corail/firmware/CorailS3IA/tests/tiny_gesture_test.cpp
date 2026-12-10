#include "tiny_gesture.hpp"
#include "input_rotation.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>

int main(int argc, char **argv)
{
    if (argc == 2 && (!std::strcmp(argv[1], "preprocess") || !std::strcmp(argv[1], "preprocess_rotate"))) {
        std::vector<uint8_t> rgb(corail::CAMERA_WIDTH * corail::CAMERA_HEIGHT * 3);
        std::vector<uint8_t> scratch(corail::RESIZE_SCRATCH_BYTES);
        std::vector<int8_t> output(corail::INPUT_ELEMENTS);
        assert(std::fread(rgb.data(), 1, rgb.size(), stdin) == rgb.size());
        corail::Bilinear128 plan; assert(plan.init());
        assert(plan.transform(rgb.data(), rgb.size(), output.data(), output.size(), scratch.data(), scratch.size()));
        if (!std::strcmp(argv[1], "preprocess_rotate"))
            assert(corail::rotate_model_input_cw(output.data(), output.size(), 128, 128, 3));
        assert(std::fwrite(output.data(), 1, output.size(), stdout) == output.size());
        return 0;
    }
    if (argc == 2 && !std::strcmp(argv[1], "classify")) {
        std::vector<int8_t> logits(corail::CLASS_ELEMENTS);
        assert(std::fread(logits.data(), 1, logits.size(), stdin) == logits.size());
        const auto result = corail::classify_logits(logits.data(), logits.size(), -3);
        std::printf("%d %.9f %s %d\n", result.category, double(result.probability),
                    corail::gesture_name(result.gesture), result.score);
        return 0;
    }
    using corail::Gesture;
    assert(!corail::fresh(0, 100));
    assert(!corail::fresh(100, 99));
    assert(corail::fresh(100, 100));
    assert(corail::fresh(100, 1000100));
    assert(!corail::fresh(100, 1000101));
    assert(!corail::classify_logits(nullptr, 896, -3).valid);
    std::array<int8_t, corail::CLASS_ELEMENTS> values{};
    assert(!corail::classify_logits(values.data(), 895, -3).valid);
    assert(!corail::classify_logits(values.data(), 896, 9).valid);
    assert(!corail::classify_logits(values.data(), 896, -3, NAN).valid);
    const auto blank = corail::classify_logits(values.data(), values.size(), -3);
    assert(blank.valid && blank.gesture == Gesture::NONE && blank.score == 0);
    assert(std::abs(blank.probability - 1.f / 7.f) < 1e-7f);
    // Confidence comparison precedes score rounding: 0.5996 must stay neutral.
    const float boundary = 1.f / (1.f + 6.f * std::exp(-2.25f));
    values[1] = 18;
    assert(corail::classify_logits(values.data(), values.size(), -3, boundary + .00001f).gesture == Gesture::NONE);
    assert(corail::classify_logits(values.data(), values.size(), -3, boundary - .00001f).gesture == Gesture::FIST);
    corail::Bilinear128 plan;
    assert(!plan.transform(nullptr, 0, nullptr, 0, nullptr, 0));
    std::vector<int8_t> image(corail::INPUT_ELEMENTS, 7);
    const auto before_rotation = image;
    assert(!corail::rotate_model_input_cw(nullptr, image.size(), 128, 128, 3));
    assert(!corail::rotate_model_input_cw(image.data(), image.size() - 1, 128, 128, 3));
    assert(!corail::rotate_model_input_cw(image.data(), image.size(), 127, 128, 3));
    assert(!corail::rotate_model_input_cw(image.data(), image.size(), 128, 127, 3));
    assert(!corail::rotate_model_input_cw(image.data(), image.size(), 128, 128, 1));
    assert(!corail::rotate_model_input_cw(image.data(), image.size(), 128, 128, 3, 45));
    assert(image == before_rotation); // rejection precedes any mutation
    assert(corail::rotate_model_input_cw(image.data(), image.size(), 128, 128, 3, 0));
    assert(image == before_rotation);
    assert(plan.init());
    assert(!plan.transform(nullptr, 0, nullptr, 0, nullptr, 0));
    std::puts("PASS freshness, invalid tensors/configuration, neutral fallback, confidence boundary and buffer guards");
}
