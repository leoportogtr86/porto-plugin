#pragma once

#include <NAM/dsp.h>
#include "dsp/ToneEQ.h"
#include "dsp/AmpBank.h"
#include "dsp/CabinetBank.h"
#include <array>
#include <filesystem>
#include <memory>
#include <span>

namespace porto {

// Ownership changes and prepare() require a stopped callback. Only process()
// touches the model state while audio is running. No JUCE/hardware dependency.
class ModelChain {
public:
    static constexpr int blockSize = 128;
    enum class State { empty, ready, rateMismatch, prepareFailed };
    static std::unique_ptr<nam::DSP> load(const std::filesystem::path&, bool impulseResponse);
    void setModel(bool impulseResponse, std::unique_ptr<nam::DSP> model);
    void prepare(double sampleRate) noexcept;
    void setTone(dsp::ToneParameters tone) noexcept { tone_ = tone; }
    void setInternalAmp(dsp::AmpParameters p,bool enabled) noexcept { internalParameters_=p; internalSelected_=enabled; internalAmp_.setParameters(p); }
    void setInternalCabinet(dsp::CabinetParameters p,bool selected) noexcept { cabinetParameters_=p; cabinetSelected_=selected; cabinet_.setParameters(p); }
    void process(std::span<float> samples, bool ampEnabled, bool irEnabled) noexcept;
    [[nodiscard]] bool hasAmp() const noexcept { return amp_ != nullptr; }
    [[nodiscard]] State state(bool ir) const noexcept { return ir ? irState_ : ampState_; }

private:
    State prepareModel(nam::DSP*, double) noexcept;
    void processModel(nam::DSP*, State, std::span<float>, bool, float&) noexcept;
    std::unique_ptr<nam::DSP> amp_, ir_;
    dsp::AmpBank internalAmp_;
    dsp::CabinetBank cabinet_;
    dsp::AmpParameters internalParameters_;
    dsp::CabinetParameters cabinetParameters_;
    bool internalSelected_=false,cabinetSelected_=false;
    float sourceMix_=0,cabinetSourceMix_=0;
    std::array<float,blockSize> internalBuffer_{}, cabinetWeights_{};
    dsp::ToneEQ eq_;
    dsp::ToneParameters tone_;
    State ampState_ = State::empty, irState_ = State::empty;
    std::array<float, blockSize> dry_{}, wet_{};
    float ampMix_ = 0.0f, irMix_ = 0.0f, smoothing_ = 0.001f;
};
} // namespace porto
