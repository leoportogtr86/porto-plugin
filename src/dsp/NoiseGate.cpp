#include "NoiseGate.h"
#include <algorithm>
#include <cmath>
namespace porto::dsp {
namespace {
float bound(float x, float lo, float hi, float fallback) noexcept { return std::isfinite(x) ? std::clamp(x, lo, hi) : fallback; }
float smooth(float x, float target, float c) noexcept { return std::abs(x-target) < 1e-7f ? target : x + c*(target-x); }
}
void NoiseGate::setParameters(NoiseGateParameters p) noexcept {
    targetThreshold_ = thresholds_[static_cast<std::size_t>(std::lround((bound(p.thresholdDb,-90,-10,-55)+90)*10))];
    targetAttack_ = attacks_[static_cast<std::size_t>(std::lround(bound(p.attackMs,.5f,20,2)*2)-1)];
    targetRelease_ = releases_[static_cast<std::size_t>(std::lround(bound(p.releaseMs,10,500,120))-10)];
    holdSamples_ = static_cast<int>(bound(p.holdMs,0,200,30) * .001 * rate_);
    wetTarget_ = p.enabled ? 1.f : 0.f;
}
void NoiseGate::prepare(double rate, NoiseGateParameters p) noexcept {
    rate_ = std::isfinite(rate) ? std::clamp(rate,8000.,384000.) : 48000.;
    auto coefficient = [this](double ms) { return static_cast<float>(1-std::exp(-1/(ms*.001*rate_))); };
    smoothing_ = coefficient(20); envelopeAttack_ = coefficient(1); envelopeRelease_ = coefficient(10);
    for (std::size_t i=0;i<thresholds_.size();++i) thresholds_[i] = static_cast<float>(std::pow(10.,(-90+.1*static_cast<double>(i))/20));
    for (std::size_t i=0;i<attacks_.size();++i) attacks_[i] = coefficient(.5*(static_cast<double>(i)+1));
    for (std::size_t i=0;i<releases_.size();++i) releases_[i] = coefficient(10+static_cast<double>(i));
    setParameters(p); threshold_=targetThreshold_; attack_=targetAttack_; release_=targetRelease_; wet_=wetTarget_;
    envelope_=gain_=0; holdRemaining_=0; open_=false; prepared_=true;
}
float NoiseGate::processSample(float input) noexcept {
    const float x = std::isfinite(input) ? std::clamp(input,-32.f,32.f) : 0;
    if (!prepared_) return x;
    threshold_=smooth(threshold_,targetThreshold_,smoothing_); attack_=smooth(attack_,targetAttack_,smoothing_);
    release_=smooth(release_,targetRelease_,smoothing_); wet_=smooth(wet_,wetTarget_,smoothing_);
    const float magnitude=std::abs(x);
    envelope_=smooth(envelope_,magnitude,magnitude>envelope_ ? envelopeAttack_ : envelopeRelease_);
    if (envelope_ >= threshold_) { open_=true; holdRemaining_=holdSamples_; }
    else if (open_) {
        if (envelope_ >= threshold_*.50118723f) holdRemaining_=holdSamples_;
        else if (holdRemaining_ > 0) --holdRemaining_;
        else open_=false;
    }
    gain_=smooth(gain_,open_ ? 1.f : 0.f,open_ ? attack_ : release_);
    return x*gain();
}
}
