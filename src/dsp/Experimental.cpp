#include "Experimental.h"
#include <algorithm>
#include <cmath>
#include <numbers>
namespace porto::dsp {
float Experimental::clean(float x) noexcept { return std::isfinite(x) ? std::clamp(x, -32.f, 32.f) : 0.f; }
float Experimental::bound(float x, float lo, float hi, float fallback) noexcept { return std::isfinite(x) ? std::clamp(x, lo, hi) : fallback; }
float Experimental::smooth(float x, float target) const noexcept {
    const float y = x + smoothing_ * (target - x);
    return std::abs(y - target) < 1e-6f ? target : y;
}
void Experimental::setParameters(ExperimentalParameters p) noexcept {
    type_ = std::clamp(static_cast<int>(p.type), 0, 3);
    target_ = {bound(p.frequencyHz, 20, 2000, 220), bound(p.character, 0, 1, .5f),
               bound(p.mix, 0, 1, 1), bound(p.level, 0, 1, .5f)};
    routingTarget_ = p.enabled ? 1.f : 0.f;
}
void Experimental::prepare(double sampleRate, ExperimentalParameters p) {
    rate_ = std::isfinite(sampleRate) ? std::clamp(sampleRate, 8000., 384000.) : 48000.;
    smoothing_ = static_cast<float>(1 - std::exp(-1 / (.020 * rate_)));
    attack_ = static_cast<float>(1 - std::exp(-1 / (.005 * rate_)));
    release_ = static_cast<float>(1 - std::exp(-1 / (.100 * rate_)));
    for (std::size_t i = 0; i < sine_.size(); ++i) sine_[i] = static_cast<float>(std::sin(2 * std::numbers::pi * static_cast<double>(i) / 2048));
    for (std::size_t i = 0; i < quantization_.size(); ++i) quantization_[i] = static_cast<float>(std::pow(2., 12 - .1 * static_cast<double>(i)));
    phase_ = holdPhase_ = 0; held_ = envelope_ = 0;
    setParameters(p); current_ = target_; routing_ = routingTarget_;
    weights_.fill(0); weights_[static_cast<std::size_t>(type_)] = 1; prepared_ = true;
}
float Experimental::routeSample(float normal, float generated, float amount) noexcept {
    if (amount <= 0) return normal;
    if (amount >= 1) return generated;
    return clean(normal + amount * (generated - normal));
}
float Experimental::sine(double phase) const noexcept {
    phase -= std::floor(phase);
    const double index = phase * 2048;
    const auto i = static_cast<std::size_t>(index);
    return sine_[i] + static_cast<float>(index - static_cast<double>(i)) * (sine_[i+1] - sine_[i]);
}
float Experimental::processSample(float input) noexcept {
    const float x = clean(input);
    if (!prepared_) return x;
    for (std::size_t i = 0; i < current_.size(); ++i) current_[i] = smooth(current_[i], target_[i]);
    routing_ = smooth(routing_, routingTarget_);
    const float magnitude = std::min(std::abs(x), 1.f);
    envelope_ += (magnitude > envelope_ ? attack_ : release_) * (magnitude - envelope_);
    if (envelope_ < 1e-8f) envelope_ = 0;
    const float carrier = sine(phase_), character = current_[1];
    const float synth = envelope_ * ((1 - character) * carrier + character * static_cast<float>(2 * phase_ - 1));
    const float ring = clean(x * carrier * (1 + 3 * character));
    holdPhase_ += current_[0] / rate_;
    if (holdPhase_ >= 1) {
        holdPhase_ -= 1;
        const float levels = quantization_[static_cast<std::size_t>(character * 100)];
        held_ = std::round(std::clamp(x, -1.f, 1.f) * levels) / levels;
    }
    const float folded = sine(static_cast<double>(x) * (1 + 20 * character) + .2 * carrier * character);
    // Fold modulation is input-gated, so it cannot self-oscillate on silence.
    const std::array<float, 4> voices{synth, ring, held_, folded * std::min(1.f, envelope_ * 10)};
    phase_ += current_[0] / rate_; if (phase_ >= 1) phase_ -= 1;
    float effect = 0;
    for (std::size_t i = 0; i < voices.size(); ++i) {
        weights_[i] = smooth(weights_[i], static_cast<int>(i) == type_ ? 1.f : 0.f);
        effect += weights_[i] * voices[i];
    }
    return clean(current_[3] * (x + current_[2] * (effect - x)));
}
}
