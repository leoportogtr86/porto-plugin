#pragma once
#include <array>

namespace porto::dsp {
enum class ExperimentalType { synth, ringMod, bitcrusher, wavefolder };
struct ExperimentalParameters {
    ExperimentalType type = ExperimentalType::synth;
    float frequencyHz = 220; // [20,2000] Hz; oscillator, carrier or sample/hold clock
    float character = 0.5f; // [0,1]: sine->saw, carrier drive, bit reduction or folding
    float mix = 1; // [0,1] dry/effect in experimental branch
    float level = 0.5f; // [0,1] output attenuation of experimental branch
    bool enabled = false;
};
// Parallel alternative to NAM/EQ/IR. Host uses routingMix() to crossfade both channels.
class Experimental {
public:
    void prepare(double sampleRate, ExperimentalParameters initial = {});
    void setParameters(ExperimentalParameters) noexcept;
    float processSample(float) noexcept;
    static float routeSample(float normal, float generated, float amount) noexcept;
    float routingMix() const noexcept { return routing_; }
private:
    float sine(double phase) const noexcept;
    static float clean(float) noexcept;
    static float bound(float, float, float, float) noexcept;
    float smooth(float, float) const noexcept;
    std::array<float, 2049> sine_{};
    std::array<float, 101> quantization_{};
    std::array<float, 4> current_{}, target_{}, weights_{};
    double rate_ = 48000, phase_ = 0, holdPhase_ = 0;
    float envelope_ = 0, held_ = 0, smoothing_ = 0, attack_ = 0, release_ = 0;
    float routing_ = 0, routingTarget_ = 0;
    int type_ = 0;
    bool prepared_ = false;
};
}
