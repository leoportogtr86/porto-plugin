#include "dsp/Pedalboard.h"

#include <algorithm>
#include <cmath>

namespace porto::dsp {
namespace {
float finiteClamp(float value, float fallback, float low, float high) noexcept {
    return std::isfinite(value) ? std::clamp(value, low, high) : fallback;
}

float gain(float db) noexcept { return std::pow(10.0f, db / 20.0f); }

float smooth(float current, float target, float coefficient) noexcept {
    // Snap near the target to avoid residual subnormal state.
    const float difference = target - current;
    return std::abs(difference) < 1.0e-7f ? target : current + coefficient * difference;
}
} // namespace

void Pedalboard::prepare(double sampleRate, const Parameters& initial) noexcept {
    if (!std::isfinite(sampleRate) || sampleRate < 8000.0 || sampleRate > 384000.0)
        sampleRate = 48000.0;
    // One-pole smoothing: 20 ms time constant, independent of block size.
    smoothing_ = static_cast<float>(1.0 - std::exp(-1.0 / (0.020 * sampleRate)));
    setParameters(initial);
    inputGain_ = targetInputGain_;
    drive_ = targetDrive_;
    mix_ = targetMix_;
    outputGain_ = targetOutputGain_;
}

void Pedalboard::setParameters(const Parameters& parameters) noexcept {
    targetInputGain_ = gain(finiteClamp(parameters.inputDb, 0.0f, -60.0f, 24.0f));
    targetDrive_ = finiteClamp(parameters.drive, 2.0f, 1.0f, 20.0f);
    targetMix_ = parameters.bypass ? 0.0f : finiteClamp(parameters.mix, 0.5f, 0.0f, 1.0f);
    targetOutputGain_ = gain(finiteClamp(parameters.outputDb, -12.0f, -60.0f, 0.0f));
}

float Pedalboard::processPreampSample(float input) noexcept {
    inputGain_ = smooth(inputGain_, targetInputGain_, smoothing_);
    drive_ = smooth(drive_, targetDrive_, smoothing_);
    mix_ = smooth(mix_, targetMix_, smoothing_);

    const float dry = finiteClamp(input, 0.0f, -32.0f, 32.0f) * inputGain_;
    // Prototype soft clipping; oversampling/anti-aliasing is a later milestone.
    const float wet = std::tanh(dry * drive_);
    return dry + mix_ * (wet - dry);
}

float Pedalboard::processOutputSample(float input) noexcept {
    outputGain_ = smooth(outputGain_, targetOutputGain_, smoothing_);
    const float output = (std::isfinite(input) ? input : 0.0f) * outputGain_;
    return std::clamp(output, -1.0f, 1.0f);
}

float Pedalboard::processSample(float input) noexcept {
    return processOutputSample(processPreampSample(input));
}

void Pedalboard::process(std::span<float> samples) noexcept {
    for (auto& sample : samples)
        sample = processSample(sample);
}
} // namespace porto::dsp
