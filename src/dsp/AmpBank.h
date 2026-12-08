#pragma once
#include "ToneEQ.h"
#include <array>
#include <span>
namespace porto::dsp {
enum class AmpModel { champ, deluxe, bassman, twin, princeton, jtm45, plexi, jcm800, ac15, ac30, dumble, count };
struct AmpParameters {
    AmpModel model=AmpModel::twin;
    float gain=4, bassDb=0, midDb=0, trebleDb=0, presence=5, masterDb=-6;
};
// Reduced topology studies, not SPICE or calibrated replicas. See docs/amp-models.md.
// 4x FIR oversampling; 32 samples of latency in the internal branch only.
class AmpBank {
public:
    static constexpr int modelCount=static_cast<int>(AmpModel::count), latencySamples=32;
    static const char* name(AmpModel) noexcept;
    void prepare(double sampleRate, AmpParameters initial={}) noexcept;
    void setParameters(AmpParameters) noexcept;
    float processSample(float) noexcept;
    void process(std::span<float> buffer) noexcept { for (auto& x:buffer) x=processSample(x); }
private:
    struct Profile { int stages; double resistance, coupling, cathodeR, cathodeC, gain, bias, treble, scoop, sag, feedback, power; };
    struct Table { double coupling, cathode, lowpass, sag, dc, lowMid, highMid; };
    struct Voice { int model=0; std::array<double,4> coupling{}, cathode{}; double lowpass=0, sag=0, dc=0, lowMid=0, highMid=0; };
    static const std::array<Profile,modelCount> profiles_;
    double voiceSample(Voice&,double) noexcept;
    std::array<Table,modelCount> tables_{};
    std::array<double,101> gains_{}, presenceGains_{};
    std::array<double,241> masters_{};
    std::array<double,129> fir_{}, output_{};
    std::array<double,33> input_{};
    std::array<Voice,2> voices_{};
    std::size_t inputHead_=0, outputHead_=0;
    int active_=0, requested_=3;
    double fade_=1, fadeStep_=0, smoothing_=0, gain_=1, gainTarget_=1, presence_=0, presenceTarget_=0, master_=1, masterTarget_=1;
    ToneEQ tone_;
    bool prepared_=false;
};
}
