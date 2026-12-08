#include "Ambience.h"
#include <algorithm>
#include <cmath>

namespace porto::dsp {
namespace {
float bounded(float value, float low, float high, float fallback) noexcept {
    return std::isfinite(value) ? std::clamp(value, low, high) : fallback;
}
}
float Ambience::clean(float value) noexcept {
    return !std::isfinite(value) || std::abs(value) < 1e-25f ? 0 : std::clamp(value, -32.0f, 32.0f);
}
float Ambience::smooth(float value, float target, float coefficient) noexcept {
    return std::abs(target - value) < 1e-7f ? target : value + coefficient * (target - value);
}
float Ambience::read(const Line& line, float samples) noexcept {
    const auto whole = static_cast<std::size_t>(samples);
    const float fraction = samples - static_cast<float>(whole);
    const auto a = (line.position + line.data.size() - whole) % line.data.size();
    const auto b = (a + line.data.size() - 1) % line.data.size();
    return line.data[a] + fraction * (line.data[b] - line.data[a]);
}
void Ambience::prepare(double rate, AmbienceParameters initial) {
    prepared_ = false;
    rate_ = std::isfinite(rate) && rate >= 8000 && rate <= 384000 ? rate : 48000;
    smoothing_ = static_cast<float>(1 - std::exp(-1 / (0.020 * rate_)));
    auto prepareLine = [](Line& line, std::size_t size) {
        line.data.assign(size, 0); line.position = 0; line.filtered = 0;
    };
    for (std::size_t i = 0; i < toneTable_.size(); ++i) {
        const double cutoff = std::min(400.0 * std::pow(25.0, static_cast<double>(i) / 100), 0.4 * rate_);
        toneTable_[i] = static_cast<float>(1 - std::exp(-2 * 3.141592653589793 * cutoff / rate_));
    }
    for (auto& voice : delays_)
        prepareLine(voice.line, static_cast<std::size_t>(std::ceil(2 * rate_)) + 2);
    constexpr std::array<std::array<double, 4>, 5> seconds{{
        {0.0297, 0.0371, 0.0411, 0.0437}, // room: compact reflections
        {0.0531, 0.0677, 0.0739, 0.0893}, // hall: spacious reflections
        {0.0199, 0.0233, 0.0317, 0.0353}, // plate: faster, denser onset
        {0.0137, 0.0179, 0.0239, 0.0311}, // chamber: short early reflections
        {0.0971, 0.1139, 0.1313, 0.1499} // cathedral: widely spaced reflections
    }};
    for (std::size_t v = 0; v < reverbs_.size(); ++v) {
        auto& voice = reverbs_[v];
        prepareLine(voice.preDelay, static_cast<std::size_t>(std::ceil(0.2 * rate_)) + 2);
        for (std::size_t i = 0; i < voice.combs.size(); ++i) {
            auto& line = voice.combs[i];
            prepareLine(line, static_cast<std::size_t>(std::lround(rate_ * seconds[v][i])));
            for (std::size_t j = 0; j < voice.decayTable[i].size(); ++j)
                voice.decayTable[i][j] = static_cast<float>(std::pow(0.001,
                    static_cast<double>(line.data.size()) / (rate_ * (0.2 + 0.01 * static_cast<double>(j)))));
        }
        constexpr std::array<double, 4> diffuserSeconds{0.005, 0.0017, 0.0031, 0.0009};
        for (std::size_t i = 0; i < voice.diffusers.size(); ++i)
            prepareLine(voice.diffusers[i], static_cast<std::size_t>(std::lround(rate_ * diffuserSeconds[i])));
    }
    prepared_ = true;
    // Initialize every voice, so a first selection has well-defined controls.
    tapePhase_ = 0;
    for (int i = 0; i < 5; ++i) {
        auto p = initial; p.delayType = static_cast<DelayType>(i); p.reverbType = static_cast<ReverbType>(i);
        setParameters(p);
        delays_[static_cast<std::size_t>(i)].current = delays_[static_cast<std::size_t>(i)].target;
        reverbs_[static_cast<std::size_t>(i)].current = reverbs_[static_cast<std::size_t>(i)].target;
    }
    setParameters(initial);
    delayWeights_.fill(0); reverbWeights_.fill(0);
    delayWeights_[static_cast<std::size_t>(delayType_)] = 1;
    reverbWeights_[static_cast<std::size_t>(reverbType_)] = 1;
    delayWet_ = delayWetTarget_; reverbWet_ = reverbWetTarget_;
}
void Ambience::setParameters(AmbienceParameters p) noexcept {
    if (!prepared_) return;
    delayType_ = std::clamp(static_cast<int>(p.delayType), 0, 4);
    reverbType_ = std::clamp(static_cast<int>(p.reverbType), 0, 4);
    auto& delay = delays_[static_cast<std::size_t>(delayType_)];
    delay.target = {static_cast<float>(rate_ * bounded(p.delayMs, 20, 2000, 350) * 0.001),
                    bounded(p.feedback, 0, 0.85f, 0.35f),
                    toneTable_[static_cast<std::size_t>(std::lround(100 * bounded(p.delayTone, 0, 1, 0.5f)))],
                    bounded(p.tapBalance, 0, 1, 0.5f)};
    delayWetTarget_ = p.delayEnabled ? bounded(p.delayMix, 0, 1, 0.25f) : 0;
    reverbWetTarget_ = p.reverbEnabled ? bounded(p.reverbMix, 0, 1, 0.2f) : 0;
    auto& reverb = reverbs_[static_cast<std::size_t>(reverbType_)];
    reverb.target[0] = 0.05f + 0.9f * bounded(p.damping, 0, 1, 0.5f);
    reverb.target[1] = static_cast<float>(rate_ * bounded(p.preDelayMs, 0, 200, 0) * 0.001);
    reverb.target[2] = 0.2f + 0.6f * bounded(p.diffusion, 0, 1, 0.5f);
    const auto index = static_cast<std::size_t>(std::lround((bounded(p.decaySeconds, 0.2f, 10, 2) - 0.2f) * 100));
    for (std::size_t i = 0; i < reverb.combs.size(); ++i) reverb.target[3 + i] = reverb.decayTable[i][index];
}
float Ambience::processSample(float input) noexcept {
    input = clean(input);
    if (!prepared_) return input;
    delayWet_ = smooth(delayWet_, delayWetTarget_, smoothing_);
    reverbWet_ = smooth(reverbWet_, reverbWetTarget_, smoothing_);
    tapePhase_ += 0.7 / rate_;
    if (tapePhase_ >= 1) tapePhase_ -= 1;
    const float flutter = 4 * std::abs(static_cast<float>(tapePhase_) - 0.5f) - 1;
    float echoes = 0;
    for (std::size_t v = 0; v < delays_.size(); ++v) {
        auto& voice = delays_[v]; auto& line = voice.line;
        auto& c = voice.current;
        for (std::size_t i = 0; i < c.size(); ++i) c[i] = smooth(c[i], voice.target[i], smoothing_);
        delayWeights_[v] = smooth(delayWeights_[v], static_cast<int>(v) == delayType_ ? 1.f : 0.f, smoothing_);
        const float time = v == 3 ? std::clamp(c[0] + static_cast<float>(rate_) * 0.0008f * flutter,
            1.f, static_cast<float>(line.data.size() - 2)) : c[0];
        float echo = read(line, time);
        if (v == 1 || v == 3) {
            // One-pole loss on every analog repeat, with bounded soft saturation.
            line.filtered = clean(c[2] * echo + (1 - c[2]) * line.filtered);
            echo = line.filtered / (1 + 0.2f * std::abs(line.filtered));
        }
        float wet = echo;
        if (v == 4) wet = (echo + c[3] * read(line, c[0] * 0.75f)) / (1 + c[3]);
        if (v == 2) {
            // Three taps at 1/3, 2/3 and the specified full delay time.
            wet = (echo + c[3] * (read(line, c[0] / 3) + read(line, c[0] * (2.f / 3)))) / (1 + 2 * c[3]);
        }
        line.data[line.position] = clean((delayWet_ > 0 && static_cast<int>(v) == delayType_ ? input : 0) + c[1] * echo);
        line.position = (line.position + 1) % line.data.size();
        echoes += delayWeights_[v] * wet;
    }
    const float delayed = clean(input + delayWet_ * echoes);
    float reverberation = 0;
    for (std::size_t v = 0; v < reverbs_.size(); ++v) {
        auto& voice = reverbs_[v]; auto& c = voice.current;
        for (std::size_t i = 0; i < c.size(); ++i) c[i] = smooth(c[i], voice.target[i], smoothing_);
        reverbWeights_[v] = smooth(reverbWeights_[v], static_cast<int>(v) == reverbType_ ? 1.f : 0.f, smoothing_);
        auto& pre = voice.preDelay;
        const float send = reverbWet_ > 0 && static_cast<int>(v) == reverbType_ ? delayed : 0;
        pre.data[pre.position] = send; // write first: zero predelay is immediate
        const float excitation = read(pre, c[1]);
        pre.position = (pre.position + 1) % pre.data.size();
        float wet = 0;
        for (std::size_t i = 0; i < voice.combs.size(); ++i) {
            auto& line = voice.combs[i];
            const float tap = line.data[line.position];
            line.filtered = clean((1 - c[0]) * tap + c[0] * line.filtered);
            line.data[line.position] = clean(excitation + c[3 + i] * line.filtered);
            line.position = (line.position + 1) % line.data.size();
            wet += 0.25f * tap;
        }
        const std::size_t diffuserCount = (v == 0 || v == 3) ? 2 : (v == 1 ? 3 : 4);
        for (std::size_t i = 0; i < diffuserCount; ++i) {
            auto& line = voice.diffusers[i];
            const float tap = line.data[line.position];
            const float output = tap - c[2] * wet;
            line.data[line.position] = clean(wet + c[2] * output);
            line.position = (line.position + 1) % line.data.size();
            wet = output;
        }
        reverberation += reverbWeights_[v] * wet;
    }
    return clean(delayed + reverbWet_ * reverberation);
}
void Ambience::process(std::span<float> samples) noexcept {
    for (auto& sample : samples) sample = processSample(sample);
}
} // namespace porto::dsp
