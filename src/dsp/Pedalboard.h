#pragma once

#include <span>

namespace porto::dsp {

struct Parameters {
    float inputDb = 0.0f;   // [-60, +24] dB
    float drive = 2.0f;     // [1, 20] linear
    float mix = 0.5f;       // [0, 1] wet fraction
    float outputDb = -12.0f; // [-60, 0] dB
    bool bypass = false;   // bypasses drive only; gains remain active
};

// Mono processor. The caller owns samples and calls prepare before processing.
// No allocation, locks or GUI/backend dependencies in the processing path.
class Pedalboard {
public:
    void prepare(double sampleRate, const Parameters& initial = {}) noexcept;
    void setParameters(const Parameters& parameters) noexcept;
    [[nodiscard]] float processSample(float input) noexcept;
    void process(std::span<float> samples) noexcept;
    // Split stages allow external amp/IR between drive and final gain/clamp.
    [[nodiscard]] float processPreampSample(float input) noexcept;
    [[nodiscard]] float processOutputSample(float input) noexcept;

private:
    float smoothing_ = 0.001f;
    float inputGain_ = 1.0f;
    float drive_ = 2.0f;
    float mix_ = 0.5f;
    float outputGain_ = 0.25118864f;
    float targetInputGain_ = 1.0f;
    float targetDrive_ = 2.0f;
    float targetMix_ = 0.5f;
    float targetOutputGain_ = 0.25118864f;
};

} // namespace porto::dsp
