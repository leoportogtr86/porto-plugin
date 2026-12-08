#include "GraphicEQ.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace porto::dsp {
namespace {
constexpr std::array<int, 4> counts{3, 7, 15, 31};
constexpr std::array<std::array<float, 31>, 4> frequencies{{
    {100, 1000, 10000},
    {63, 160, 400, 1000, 2500, 6300, 16000},
    {25, 40, 63, 100, 160, 250, 400, 630, 1000, 1600, 2500, 4000, 6300, 10000, 16000},
    {20, 25, 31.5f, 40, 50, 63, 80, 100, 125, 160, 200, 250, 315, 400, 500, 630,
     800, 1000, 1250, 1600, 2000, 2500, 3150, 4000, 5000, 6300, 8000, 10000, 12500, 16000, 20000}
}};
double approach(double value, double target, double coefficient) noexcept {
    return std::abs(target - value) < 1e-12 ? target : value + coefficient * (target - value);
}
}
int GraphicEQ::bandCount(int mode) noexcept { return counts[static_cast<std::size_t>(std::clamp(mode, 0, 3))]; }
float GraphicEQ::frequency(int mode, int band) noexcept {
    mode = std::clamp(mode, 0, 3);
    return frequencies[static_cast<std::size_t>(mode)][static_cast<std::size_t>(std::clamp(band, 0, bandCount(mode)-1))];
}
void GraphicEQ::prepare(double rate, GraphicEQParameters initial) {
    prepared_ = false;
    if (!std::isfinite(rate) || rate < 8000 || rate > 384000) rate = 48000;
    smoothing_ = 1 - std::exp(-1 / (0.020 * rate));
    constexpr std::array<double, 4> qValues{0.5, 1.0, 2.1, 4.3};
    for (int mode = 0; mode < modeCount; ++mode) {
        auto& bank = banks_[static_cast<std::size_t>(mode)];
        bank.clear(); bank.resize(static_cast<std::size_t>(bandCount(mode)));
        for (std::size_t i = 0; i < bank.size(); ++i) {
            const double omega = 2 * std::numbers::pi * std::min<double>(frequency(mode, static_cast<int>(i)), rate * 0.4) / rate;
            const double alpha = std::sin(omega) / (2 * qValues[static_cast<std::size_t>(mode)]);
            const double cosine = std::cos(omega);
            for (std::size_t j = 0; j < bank[i].table.size(); ++j) {
                if (j == 120) { bank[i].table[j] = {1,0,0,0,0}; continue; }
                const double a = std::pow(10., (static_cast<double>(j) * 0.1 - 12) / 40);
                const double a0 = 1 + alpha / a;
                bank[i].table[j] = {(1 + alpha * a) / a0, -2 * cosine / a0,
                    (1 - alpha * a) / a0, -2 * cosine / a0, (1 - alpha / a) / a0};
            }
        }
    }
    prepared_ = true; setParameters(initial);
    for (auto& bank : banks_) for (auto& band : bank) band.current = band.target;
    weights_.fill(0); weights_[static_cast<std::size_t>(mode_)] = 1;
    mix_ = enabled_ ? 1 : 0;
}
void GraphicEQ::setParameters(const GraphicEQParameters& p) noexcept {
    if (!prepared_) return;
    mode_ = std::clamp(p.mode, 0, modeCount-1); enabled_ = p.enabled;
    auto& bank = banks_[static_cast<std::size_t>(mode_)];
    for (std::size_t i = 0; i < bank.size(); ++i) {
        const float db = std::isfinite(p.gainsDb[i]) ? std::clamp(p.gainsDb[i], -12.0f, 12.0f) : 0;
        bank[i].target = bank[i].table[static_cast<std::size_t>(std::lround((db + 12) * 10))];
    }
}
float GraphicEQ::processSample(float input) noexcept {
    const double dry = std::isfinite(input) ? std::clamp(input, -32.0f, 32.0f) : 0;
    if (!prepared_) return static_cast<float>(dry);
    double wet = 0;
    for (std::size_t mode = 0; mode < banks_.size(); ++mode) {
        // Keep every bank warm so switching never exposes stale histories.
        double sample = dry;
        for (auto& band : banks_[mode]) {
            for (std::size_t j = 0; j < band.current.size(); ++j)
                band.current[j] = approach(band.current[j], band.target[j], smoothing_);
            const auto& c = band.current;
            double y = c[0]*sample + c[1]*band.x1 + c[2]*band.x2 - c[3]*band.y1 - c[4]*band.y2;
            if (!std::isfinite(y) || std::abs(y) < 1e-25) y = 0;
            band.x2 = band.x1; band.x1 = sample; band.y2 = band.y1; band.y1 = y;
            sample = y;
        }
        weights_[mode] = approach(weights_[mode], static_cast<int>(mode) == mode_ ? 1 : 0, smoothing_);
        wet += weights_[mode] * sample;
    }
    mix_ = approach(mix_, enabled_ ? 1 : 0, smoothing_);
    const double result = dry + mix_ * (wet - dry);
    return std::isfinite(result) ? static_cast<float>(std::clamp(result, -32., 32.)) : 0;
}
void GraphicEQ::process(std::span<float> samples) noexcept { for (auto& sample : samples) sample = processSample(sample); }
} // namespace porto::dsp
