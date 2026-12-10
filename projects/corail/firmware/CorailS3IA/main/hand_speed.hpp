#pragma once
// Calcul partagé par le firmware et les tests hôte; aucune dépendance ESP-IDF.
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace corail {
enum class Motion : uint8_t { NONE, SLOW, FAST };

struct SpeedConfig {
    // Unités d'image normalisées par seconde, pas des cm/s.
    float fast_enter = 0.45f;
    float fast_exit = 0.20f;
    float smoothing_tau_s = 0.30f;
    float min_confidence = 0.60f;
    int64_t min_interval_us = 20000;
    int64_t max_interval_us = 750000;
    int64_t max_result_age_us = 1000000;
};

struct HandObservation {
    unsigned hand_count = 0;
    float confidence = 0;
    float x1 = 0, y1 = 0, x2 = 0, y2 = 0;
    int width = 0, height = 0;
    int64_t captured_at_us = 0;
};

struct SpeedResult {
    Motion motion = Motion::NONE;
    int score = 0; // Confiance HandDetect [0..1000], jamais la vitesse.
    float raw_speed = 0;
    float filtered_speed = 0;
    bool has_velocity = false;
};

class HandSpeedTracker {
public:
    explicit HandSpeedTracker(const SpeedConfig &config = {}) : config_(config) {}

    void reset()
    {
        anchored_ = false;
        has_speed_ = false;
        filtered_speed_ = 0;
        motion_ = Motion::NONE;
    }

    SpeedResult update(const HandObservation &hand, int64_t now_us)
    {
        if (!valid_config() || !valid_hand(hand, now_us)) {
            reset();
            return {};
        }
        const float cx = (hand.x1 + hand.x2) / (2.0f * hand.width);
        const float cy = (hand.y1 + hand.y2) / (2.0f * hand.height);
        if (!anchored_) {
            anchor(cx, cy, hand.captured_at_us);
            return {}; // Première image : vitesse encore inconnue.
        }
        const int64_t interval = hand.captured_at_us - previous_at_us_;
        if (interval < config_.min_interval_us || interval > config_.max_interval_us) {
            reset();
            anchor(cx, cy, hand.captured_at_us);
            return {}; // La nouvelle position sert seulement de nouvelle ancre.
        }
        const float dt = float(interval) * 1e-6f;
        const float raw = std::hypot(cx - previous_x_, cy - previous_y_) / dt;
        if (!std::isfinite(raw)) {
            reset();
            return {};
        }
        if (!has_speed_) filtered_speed_ = raw;
        else {
            const float alpha = 1.0f - std::exp(-dt / config_.smoothing_tau_s);
            filtered_speed_ += alpha * (raw - filtered_speed_);
        }
        has_speed_ = true;
        anchor(cx, cy, hand.captured_at_us);
        if (motion_ == Motion::FAST) {
            if (filtered_speed_ <= config_.fast_exit) motion_ = Motion::SLOW;
        } else {
            motion_ = filtered_speed_ >= config_.fast_enter ? Motion::FAST : Motion::SLOW;
        }
        return {motion_, int(std::lround(std::clamp(hand.confidence, 0.0f, 1.0f) * 1000.0f)),
                raw, filtered_speed_, true};
    }

private:
    SpeedConfig config_;
    bool anchored_ = false, has_speed_ = false;
    float previous_x_ = 0, previous_y_ = 0, filtered_speed_ = 0;
    int64_t previous_at_us_ = 0;
    Motion motion_ = Motion::NONE;

    void anchor(float x, float y, int64_t timestamp)
    {
        previous_x_ = x;
        previous_y_ = y;
        previous_at_us_ = timestamp;
        anchored_ = true;
    }

    bool valid_config() const
    {
        return std::isfinite(config_.fast_enter) && std::isfinite(config_.fast_exit) &&
               config_.fast_exit >= 0 && config_.fast_enter > config_.fast_exit &&
               std::isfinite(config_.smoothing_tau_s) && config_.smoothing_tau_s > 0 &&
               std::isfinite(config_.min_confidence) && config_.min_confidence >= 0 &&
               config_.min_confidence <= 1 && config_.min_interval_us > 0 &&
               config_.max_interval_us >= config_.min_interval_us && config_.max_result_age_us > 0;
    }

    bool valid_hand(const HandObservation &hand, int64_t now_us) const
    {
        return hand.hand_count == 1 && std::isfinite(hand.confidence) &&
               hand.confidence >= config_.min_confidence && hand.confidence <= 1 &&
               hand.width > 0 && hand.height > 0 &&
               std::isfinite(hand.x1) && std::isfinite(hand.y1) &&
               std::isfinite(hand.x2) && std::isfinite(hand.y2) &&
               hand.x1 >= 0 && hand.y1 >= 0 && hand.x2 <= hand.width && hand.y2 <= hand.height &&
               hand.x2 > hand.x1 && hand.y2 > hand.y1 &&
               hand.captured_at_us > 0 && now_us >= hand.captured_at_us &&
               now_us - hand.captured_at_us <= config_.max_result_age_us;
    }
};
} // namespace corail
