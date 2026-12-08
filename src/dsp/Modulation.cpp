#include "Modulation.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace porto::dsp {
float Modulation::clean(float x) noexcept { return std::isfinite(x) ? std::clamp(x, -32.f, 32.f) : 0.f; }
float Modulation::bounded(float x, float lo, float hi, float fallback) noexcept {
    return std::isfinite(x) ? std::clamp(x, lo, hi) : fallback;
}
float Modulation::smooth(float x, float target) const noexcept {
    const float next = x + smoothing_ * (target - x);
    return std::abs(next - target) < 1e-6f ? target : next;
}
void Modulation::setParameters(ModulationParameters p) noexcept {
    type_ = std::clamp(static_cast<int>(p.type), 0, 8);
    target_ = {bounded(p.rateHz, 0.1f, 10.f, 1.f), bounded(p.depth, 0.f, 1.f, 0.5f),
               bounded(p.mix, 0.f, 1.f, 0.5f), bounded(p.feedback, 0.f, 0.85f, 0.2f),
               boostGains_[static_cast<std::size_t>(std::lround(bounded(p.boostDb, 0.f, 18.f, 6.f) * 10))]};
    wetTarget_ = p.enabled ? 1.f : 0.f;
}
void Modulation::prepare(double sampleRate, ModulationParameters p) {
    rate_ = std::isfinite(sampleRate) ? std::clamp(sampleRate, 8000., 384000.) : 48000.;
    smoothing_ = static_cast<float>(1 - std::exp(-1 / (0.020 * rate_)));
    attack_ = static_cast<float>(1 - std::exp(-1 / (0.005 * rate_)));
    release_ = static_cast<float>(1 - std::exp(-1 / (0.100 * rate_)));
    for (std::size_t i = 0; i < sine_.size(); ++i) {
        const double t = static_cast<double>(i) / 1024;
        sine_[i] = static_cast<float>(std::sin(2 * std::numbers::pi * t));
        const double pg = std::tan(std::numbers::pi * std::min(100 * std::pow(18., t), rate_ * 0.4) / rate_);
        phaserCoefficients_[i] = static_cast<float>((pg - 1) / (pg + 1));
        const double g = std::tan(std::numbers::pi * std::min(250 * std::pow(10., t), rate_ * 0.4) / rate_);
        const double a1 = 1 / (1 + g * (g + 1.4));
        wahCoefficients_[i] = {a1, g * a1, g * g * a1};
    }
    for (std::size_t i = 0; i < boostGains_.size(); ++i) boostGains_[i] = static_cast<float>(std::pow(10., static_cast<double>(i) / 200));
    for (auto& line : lines_) { line.data.assign(static_cast<std::size_t>(rate_ * 0.050) + 4, 0); line.position = 0; }
    phaserState_.fill(0); wahState1_ = wahState2_ = 0; phase_ = 0; envelope_ = 0;
    setParameters(p); current_ = target_; wet_ = wetTarget_;
    weights_.fill(0); weights_[static_cast<std::size_t>(type_)] = 1; prepared_ = true;
}
float Modulation::delay(Line& line, float input, float samples, float feedback) noexcept {
    double position = static_cast<double>(line.position) - samples;
    if (position < 0) position += static_cast<double>(line.data.size());
    const auto i = static_cast<std::size_t>(position);
    const float fraction = static_cast<float>(position - static_cast<double>(i));
    const float value = line.data[i] + fraction * (line.data[(i + 1) % line.data.size()] - line.data[i]);
    line.data[line.position] = clean(input + feedback * value);
    line.position = (line.position + 1) % line.data.size();
    return value;
}
float Modulation::processSample(float input) noexcept {
    const float x = clean(input);
    if (!prepared_) return x;
    for (std::size_t i = 0; i < current_.size(); ++i) current_[i] = smooth(current_[i], target_[i]);
    wet_ = smooth(wet_, wetTarget_);
    const double index = phase_ * 1024;
    const auto n = static_cast<std::size_t>(index);
    const float lfo = sine_[n] + static_cast<float>(index - static_cast<double>(n)) * (sine_[n+1] - sine_[n]);
    phase_ += current_[0] / rate_; if (phase_ >= 1) phase_ -= 1;
    const float depth = current_[1], mix = current_[2], feedback = current_[3];
    const float chorus = delay(lines_[0], x, static_cast<float>(rate_) * (0.018f + 0.008f * depth * lfo), 0);
    // Quadrature LFO comes from the prepared sine table, with no new coefficients.
    const double quadratureIndex = (phase_ < 0.75 ? phase_ + 0.25 : phase_ - 0.75) * 1024;
    const auto qi = static_cast<std::size_t>(quadratureIndex);
    const float quadrature = sine_[qi] + static_cast<float>(quadratureIndex - static_cast<double>(qi)) * (sine_[qi + 1] - sine_[qi]);
    const float ensembleA = delay(lines_[3], x, static_cast<float>(rate_) * (0.014f + 0.006f * depth * lfo), 0);
    const float ensembleB = delay(lines_[4], x, static_cast<float>(rate_) * (0.023f + 0.009f * depth * quadrature), 0);
    const float deep = delay(lines_[5], x, static_cast<float>(rate_) * (0.028f + 0.016f * depth * lfo), 0);
    const float flanger = delay(lines_[1], x, static_cast<float>(rate_) * (0.0025f + 0.002f * depth * lfo), feedback);
    const float vibrato = delay(lines_[2], x, static_cast<float>(rate_) * (0.010f + 0.008f * depth * lfo), 0);
    const auto sweep = static_cast<std::size_t>(std::clamp((0.5f + 0.5f * depth * lfo) * 1024, 0.f, 1024.f));
    const double a = phaserCoefficients_[sweep];
    double phased = x;
    for (auto& state : phaserState_) { const double y = a * phased + state; state = phased - a * y; phased = y; }
    const float magnitude = std::abs(x);
    envelope_ += (magnitude > envelope_ ? attack_ : release_) * (magnitude - envelope_);
    const float wahSweep = std::clamp(depth * (2 * envelope_ + 0.25f * (lfo + 1)), 0.f, 1.f);
    const auto c = wahCoefficients_[static_cast<std::size_t>(wahSweep * 1024)];
    constexpr double k = 1.4;
    const double v1 = c.a1 * wahState1_ + c.a2 * (x - wahState2_);
    const double v2 = wahState2_ + c.a2 * wahState1_ + c.a3 * (x - wahState2_);
    wahState1_ = 2 * v1 - wahState1_; wahState2_ = 2 * v2 - wahState2_;
    const std::array<float, 9> voices{0.5f * (x + chorus), 0.5f * (x + flanger),
        clean(static_cast<float>(0.5 * (x + phased))), x * (1 - depth * (0.5f + 0.5f * lfo)),
        vibrato, clean(static_cast<float>(k * v1)), clean(x * current_[4]),
        (x + ensembleA + ensembleB) / 3, 0.5f * (x + deep)};
    float effect = 0;
    for (std::size_t i = 0; i < weights_.size(); ++i) {
        weights_[i] = smooth(weights_[i], static_cast<int>(i) == type_ ? 1.f : 0.f);
        effect += weights_[i] * voices[i];
    }
    return clean(x + wet_ * mix * (effect - x));
}
void Modulation::process(std::span<float> buffer) noexcept { for (auto& x : buffer) x = processSample(x); }
}
