#pragma once

#include "ModelChain.h"
#include <algorithm>
#include <cassert>

namespace porto {
// Mono input: one loaded NAM fills L/R; two NAMs use independent EQ/IR histories.
// Loading, destruction and preparation require a stopped callback.
class StereoModelChain {
public:
    ModelChain& channel(bool right) noexcept { return channels_[right ? 1 : 0]; }
    void prepare(double rate) noexcept { for (auto& c : channels_) c.prepare(rate); }
    void setTone(dsp::ToneParameters tone) noexcept { for (auto& c : channels_) c.setTone(tone); }
    void setInternalAmp(dsp::AmpParameters p,bool selected) noexcept { internalSelected_=selected; for (auto& c:channels_) c.setInternalAmp(p,selected); }
    void setInternalCabinet(dsp::CabinetParameters p,bool selected) noexcept { for (auto& c:channels_) c.setInternalCabinet(p,selected); }
    void process(std::span<float> left, std::span<float> right,
                 bool leftEnabled, bool rightEnabled, bool irEnabled) noexcept {
        assert(left.size() == right.size());
        const bool hasLeft = channels_[0].hasAmp(), hasRight = channels_[1].hasAmp();
        // One loaded model owns both outputs, including its bypass, EQ and IR.
        // Presence (not readiness/bypass) selects routing; failed models keep
        // their documented passthrough and never replace the other loaded slot.
        if (hasLeft != hasRight && !internalSelected_) {
            channels_[hasRight ? 1 : 0].process(left, hasRight ? rightEnabled : leftEnabled, irEnabled);
            std::copy(left.begin(), left.end(), right.begin());
            return;
        }
        std::copy(left.begin(), left.end(), right.begin());
        channels_[0].process(left, leftEnabled, irEnabled);
        channels_[1].process(right, rightEnabled, irEnabled);
    }
private:
    bool internalSelected_=false;
    std::array<ModelChain, 2> channels_;
};
} // namespace porto
