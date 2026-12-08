#include "ToneEQ.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace porto::dsp {
std::size_t ToneEQ::index(float db) noexcept {
    const float bounded = std::isfinite(db) ? std::clamp(db, -12.0f, 12.0f) : 0;
    return static_cast<std::size_t>(std::lround((bounded + 12.0f) * 10.0f));
}
ToneEQ::Coefficients ToneEQ::coefficients(int band, double rate, double db) noexcept {
    // RBJ biquads: https://www.w3.org/TR/audio-eq-cookbook/
    const double frequency = std::min(band == 0 ? 120.0 : band == 1 ? 750.0 : 4000.0, rate * 0.4);
    const double omega = 2 * std::numbers::pi * frequency / rate;
    const double cosine = std::cos(omega), sine = std::sin(omega);
    const double a = std::pow(10.0, db / 40.0);
    double b0, b1, b2, a0, a1, a2;
    if (band == 1) {
        const double alpha = sine / (2 * 0.7);
        b0 = 1 + alpha * a; b1 = -2 * cosine; b2 = 1 - alpha * a;
        a0 = 1 + alpha / a; a1 = -2 * cosine; a2 = 1 - alpha / a;
    } else {
        // Shelf slope S = 1 => alpha = sin(omega) / sqrt(2).
        const double beta = 2 * std::sqrt(a) * sine / std::sqrt(2.0);
        if (band == 0) {
            b0 = a * ((a + 1) - (a - 1) * cosine + beta);
            b1 = 2 * a * ((a - 1) - (a + 1) * cosine);
            b2 = a * ((a + 1) - (a - 1) * cosine - beta);
            a0 = (a + 1) + (a - 1) * cosine + beta;
            a1 = -2 * ((a - 1) + (a + 1) * cosine);
            a2 = (a + 1) + (a - 1) * cosine - beta;
        } else {
            b0 = a * ((a + 1) + (a - 1) * cosine + beta);
            b1 = -2 * a * ((a - 1) + (a + 1) * cosine);
            b2 = a * ((a + 1) + (a - 1) * cosine - beta);
            a0 = (a + 1) - (a - 1) * cosine + beta;
            a1 = 2 * ((a - 1) - (a + 1) * cosine);
            a2 = (a + 1) - (a - 1) * cosine - beta;
        }
    }
    return {b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0};
}
void ToneEQ::prepare(double rate, ToneParameters initial) noexcept {
    if (!std::isfinite(rate) || rate < 8000 || rate > 384000) rate = 48000;
    smoothing_ = 1.0 - std::exp(-1.0 / (0.020 * rate));
    for (std::size_t band = 0; band < bands_.size(); ++band) {
        auto& state = bands_[band];
        for (std::size_t i = 0; i < state.table.size(); ++i)
            state.table[i] = coefficients(static_cast<int>(band), rate, static_cast<double>(i) * 0.1 - 12);
        state.x1 = state.x2 = state.y1 = state.y2 = 0;
    }
    prepared_ = true;
    setParameters(initial);
    for (auto& band : bands_) band.current = band.target;
}
void ToneEQ::setParameters(ToneParameters parameters) noexcept {
    if (!prepared_) return;
    bands_[0].target = bands_[0].table[index(parameters.bassDb)];
    bands_[1].target = bands_[1].table[index(parameters.midDb)];
    bands_[2].target = bands_[2].table[index(parameters.trebleDb)];
}
float ToneEQ::processSample(float input) noexcept {
    double sample = std::isfinite(input) ? std::clamp(input, -32.0f, 32.0f) : 0;
    if (!prepared_) return static_cast<float>(sample);
    for (auto& band : bands_) {
        for (std::size_t i = 0; i < band.current.size(); ++i) {
            const double delta = band.target[i] - band.current[i];
            band.current[i] = std::abs(delta) < 1e-12 ? band.target[i] : band.current[i] + smoothing_ * delta;
        }
        const auto& c = band.current;
        double y = c[0] * sample + c[1] * band.x1 + c[2] * band.x2 - c[3] * band.y1 - c[4] * band.y2;
        if (!std::isfinite(y)) y = 0;
        if (std::abs(y) < 1e-25) y = 0;
        band.x2 = band.x1; band.x1 = sample; band.y2 = band.y1; band.y1 = y;
        sample = y;
    }
    return static_cast<float>(sample);
}
void ToneEQ::process(std::span<float> samples) noexcept {
    for (float& sample : samples) sample = processSample(sample);
}
} // namespace porto::dsp
