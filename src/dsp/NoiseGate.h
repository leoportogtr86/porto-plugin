#pragma once
#include <array>
namespace porto::dsp {
struct NoiseGateParameters {
    float thresholdDb = -55; // [-90,-10] dBFS peak; closing threshold is 6 dB lower
    float attackMs = 2; // [0.5,20] ms
    float holdMs = 30; // [0,200] ms
    float releaseMs = 120; // [10,500] ms
    bool enabled = false;
};
class NoiseGate {
public:
    void prepare(double sampleRate, NoiseGateParameters initial = {}) noexcept;
    void setParameters(NoiseGateParameters) noexcept;
    float processSample(float) noexcept;
    float gain() const noexcept { return 1 + wet_ * (gain_ - 1); }
    bool isOpen() const noexcept { return open_; }
private:
    std::array<float, 801> thresholds_{};
    std::array<float, 40> attacks_{};
    std::array<float, 491> releases_{};
    float threshold_ = 0, targetThreshold_ = 0, attack_ = 0, targetAttack_ = 0;
    float release_ = 0, targetRelease_ = 0, envelope_ = 0, gain_ = 0;
    float wet_ = 0, wetTarget_ = 0, smoothing_ = 0, envelopeAttack_ = 0, envelopeRelease_ = 0;
    int holdSamples_ = 0, holdRemaining_ = 0;
    double rate_ = 48000;
    bool open_ = false, prepared_ = false;
};
}
