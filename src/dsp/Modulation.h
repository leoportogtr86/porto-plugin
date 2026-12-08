#pragma once
#include <array>
#include <span>
#include <vector>

namespace porto::dsp {
enum class ModulationType { chorus, flanger, phaser, tremolo, vibrato, autoWah, boost, ensemble, deepChorus };
struct ModulationParameters {
    ModulationType type = ModulationType::chorus;
    float rateHz = 1; // [0.1, 10] Hz
    float depth = 0.5f, mix = 0.5f, feedback = 0.2f; // [0,1], feedback [0,0.85]
    bool enabled = false;
    float boostDb = 6; // [0,18] dB, clean post-cabinet gain
};
// Mono; prepare with callback stopped. Nine warm voices, smoothed selection/bypass.
class Modulation {
public:
    void prepare(double sampleRate, ModulationParameters initial = {});
    void setParameters(ModulationParameters) noexcept;
    float processSample(float) noexcept;
    void process(std::span<float>) noexcept;
private:
    struct Line { std::vector<float> data; std::size_t position = 0; };
    float delay(Line&, float input, float samples, float feedback) noexcept;
    static float clean(float) noexcept;
    static float bounded(float, float, float, float) noexcept;
    float smooth(float, float) const noexcept;
    std::array<Line, 6> lines_;
    std::array<float, 1025> sine_{}, phaserCoefficients_{};
    struct WahCoefficients { double a1, a2, a3; };
    std::array<WahCoefficients, 1025> wahCoefficients_{};
    std::array<double, 4> phaserState_{};
    double wahState1_ = 0, wahState2_ = 0;
    std::array<float, 9> weights_{};
    std::array<float, 181> boostGains_{};
    std::array<float, 5> current_{}, target_{};
    float wet_ = 0, wetTarget_ = 0, smoothing_ = 0, envelope_ = 0, attack_ = 0, release_ = 0;
    double rate_ = 48000, phase_ = 0;
    int type_ = 0;
    bool prepared_ = false;
};
}
