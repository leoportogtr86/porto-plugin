#pragma once
#include <array>
#include <span>

namespace porto::dsp {
struct ToneParameters {
    float bassDb = 0;   // [-12, +12] dB, low shelf at 120 Hz
    float midDb = 0;    // [-12, +12] dB, bell at 750 Hz, Q = 0.7
    float trebleDb = 0; // [-12, +12] dB, high shelf at 4 kHz
};

// Three cascaded biquads. Coefficient tables (0.1 dB resolution) are built
// entirely in prepare(); processing only selects and smooths table values.
// No lookahead/block latency. Neutral settings give unity gain.
class ToneEQ {
public:
    void prepare(double sampleRate, ToneParameters initial = {}) noexcept;
    void setParameters(ToneParameters) noexcept;
    [[nodiscard]] float processSample(float input) noexcept;
    void process(std::span<float>) noexcept;
private:
    using Coefficients = std::array<double, 5>; // b0, b1, b2, a1, a2; a0 = 1
    struct Band {
        std::array<Coefficients, 241> table{};
        Coefficients current{1, 0, 0, 0, 0}, target{1, 0, 0, 0, 0};
        double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    };
    static Coefficients coefficients(int band, double sampleRate, double db) noexcept;
    static std::size_t index(float db) noexcept;
    std::array<Band, 3> bands_{};
    double smoothing_ = 0.001;
    bool prepared_ = false;
};
} // namespace porto::dsp
