#pragma once
#include "SpscQueue.h"
#include <array>
#include <span>
namespace porto::dsp {
struct TunerFrame { std::array<float,4096> samples{}; double sampleRate=12000; unsigned generation=0; };
// Audio producer; pop() is called by the UI consumer. prepare() only with audio stopped.
class TunerCapture {
public:
    void prepare(double sampleRate) noexcept;
    void push(float input) noexcept;
    unsigned generation() const noexcept { return pending_.generation; }
    bool pop(TunerFrame& frame) noexcept { return frames_.pop(frame); }
private:
    SpscQueue<TunerFrame,4> frames_;
    TunerFrame pending_;
    std::size_t filled_=0;
    int decimation_=4, phase_=0;
    float coefficient_=0, low1_=0, low2_=0;
};
struct PitchReading { double frequencyHz=0, confidence=0; };
struct TunerNote { int midiNote=-1; double cents=0; };
class PitchDetector {
public:
    // Heavy analysis; never call in an audio callback. Monophonic, 30–1200 Hz.
    PitchReading analyze(std::span<const float>, double sampleRate) noexcept;
    static TunerNote note(double frequencyHz, double referenceHz=440) noexcept;
private:
    std::array<double,4096> difference_{};
};
}
