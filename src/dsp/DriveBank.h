#pragma once
#include <array>
#include <cstddef>
#include <span>

namespace porto::dsp {
enum class DriveModel { ts9, ocd, klon, bluesbreaker, sd1, ds1, rat, timmy, bigMuff, bd2, count };
struct DriveInfo {
    const char* name;
    std::array<const char*, 4> controls;
    int controlCount;
    std::array<const char*, 3> modes;
    int modeCount;
};
struct DriveParameters {
    DriveModel model = DriveModel::ts9;
    std::array<float, 4> controls{0.5f, 0.5f, 0.5f, 0.5f}; // [0,1], physical knob positions
    int mode = 0;
};
// Reduced circuit-topology models; not component-accurate SPICE emulations.
// 4x FIR oversampling. Constant 32-sample latency, including bypass.
// All tables/buffers are prepared outside processing; two preallocated voices
// crossfade model changes over 20 ms, with no allocations or state destruction.
class DriveBank {
public:
    static constexpr int modelCount = static_cast<int>(DriveModel::count);
    static constexpr int latencySamples = 32;
    static const DriveInfo& info(DriveModel) noexcept;
    void prepare(double rate, DriveParameters initial = {}, bool bypass = false) noexcept;
    void setParameters(DriveParameters) noexcept;
    [[nodiscard]] float processSample(float input, bool bypass = false) noexcept;
    void process(std::span<float>, bool bypass = false) noexcept;
private:
    static constexpr std::size_t taps = 129;
    struct Tables {
        std::array<double, 101> gain{}, tone{}, bass{};
        double highpass = 0, second = 0, lowpass = 0, clipLowpass = 0, dc = 0, slew = 0;
    };
    struct Voice {
        DriveParameters target;
        std::array<double, 4> controls{0.5,0.5,0.5,0.5};
        std::array<double, 12> history{};
    };
    static DriveParameters sanitize(DriveParameters) noexcept;
    static double diode(double input, double k, double positiveThermal, double negativeThermal) noexcept;
    double voiceSample(Voice&, double input) noexcept;
    std::array<Tables, modelCount> tables_{};
    std::array<Voice, 2> voices_{};
    std::array<double, taps> fir_{};
    std::array<double, 33> inputHistory_{};
    std::array<double, taps> outputHistory_{};
    std::array<float, latencySamples> dryHistory_{};
    std::size_t inputHead_ = 0, outputHead_ = 0, dryHead_ = 0;
    int active_ = 0;
    double fade_ = 1, fadeStep_ = 0, smoothing_ = 0.001, mix_ = 1, mixSmoothing_ = 0.001;
    bool prepared_ = false;
};
} // namespace porto::dsp
