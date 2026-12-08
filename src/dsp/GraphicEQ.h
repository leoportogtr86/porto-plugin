#pragma once
#include <array>
#include <span>
#include <vector>

namespace porto::dsp {
struct GraphicEQParameters {
    int mode = 0; // 0: 3 bands, 1: 7, 2: 15, 3: 31
    std::array<float, 31> gainsDb{}; // [-12, +12] dB; unused bands ignored
    bool enabled = false;
};

// Four fixed-frequency banks, crossfaded on mode changes. No dry-path latency.
// Tables, filters and buffers belong to audio; prepare() requires stopped audio.
class GraphicEQ {
public:
    static constexpr int modeCount = 4;
    static int bandCount(int mode) noexcept;
    static float frequency(int mode, int band) noexcept;
    void prepare(double rate, GraphicEQParameters initial = {});
    void setParameters(const GraphicEQParameters&) noexcept;
    [[nodiscard]] float processSample(float) noexcept;
    void process(std::span<float>) noexcept;
private:
    using Coefficients = std::array<double, 5>;
    struct Band {
        std::array<Coefficients, 241> table{};
        Coefficients current{1,0,0,0,0}, target{1,0,0,0,0};
        double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    };
    std::array<std::vector<Band>, modeCount> banks_;
    std::array<double, modeCount> weights_{};
    double smoothing_ = 0.001, mix_ = 0;
    int mode_ = 0;
    bool enabled_ = false, prepared_ = false;
};
} // namespace porto::dsp
