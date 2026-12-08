#include "dsp/ToneEQ.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <limits>
#include <numbers>
#include <vector>
namespace {
int failures = 0;
void check(bool condition, const char* name) {
    if (!condition) { std::cerr << "FAIL: " << name << '\n'; ++failures; }
}
double response(double rate, double hz, porto::dsp::ToneParameters params) {
    porto::dsp::ToneEQ eq; eq.prepare(rate, params);
    double inputEnergy = 0, outputEnergy = 0;
    for (int i = 0; i < static_cast<int>(rate); ++i) {
        const float sample = 0.01f * static_cast<float>(std::sin(2 * std::numbers::pi * hz * i / rate));
        const float output = eq.processSample(sample);
        if (i > static_cast<int>(rate / 2)) { inputEnergy += sample * sample; outputEnergy += output * output; }
    }
    return 10 * std::log10(outputEnergy / inputEnergy);
}
}
int main() {
    using porto::dsp::ToneEQ; using porto::dsp::ToneParameters;
    for (double rate : {44100.0, 48000.0, 96000.0, 192000.0}) {
        ToneEQ eq; eq.prepare(rate);
        for (int i = 0; i < 1024; ++i) check(eq.processSample(0) == 0, "EQ preserves silence");
        for (double hz : {40.0, 750.0, 10000.0}) check(std::abs(response(rate, hz, {})) < 0.001, "neutral EQ flat across spectrum");
        check(std::abs(response(rate, 30, {12,0,0}) - 12) < 0.15, "bass shelf boosts low frequencies by 12 dB");
        check(std::abs(response(rate, 30, {-12,0,0}) + 12) < 0.15, "bass shelf cuts low frequencies by 12 dB");
        check(std::abs(response(rate, 750, {0,12,0}) - 12) < 0.01, "mid band boosts center by 12 dB");
        check(std::abs(response(rate, 750, {0,-12,0}) + 12) < 0.01, "mid band cuts center by 12 dB");
        check(response(rate, 10000, {0,0,12}) > 11, "treble shelf boosts high frequencies");
        check(response(rate, 10000, {0,0,-12}) < -11, "treble shelf cuts high frequencies");
        check(std::abs(response(rate, 10000, {12,0,0})) < 0.01, "bass control preserves treble");
        check(std::abs(response(rate, 30, {0,0,12})) < 0.01, "treble control preserves bass");
        ToneEQ whole, split; whole.prepare(rate); split.prepare(rate);
        whole.setParameters({12,-12,12}); split.setParameters({12,-12,12});
        std::array<float, 4096> a{}, b{};
        for (std::size_t i = 0; i < a.size(); ++i) a[i] = b[i] = 0.1f * std::sin(static_cast<float>(i)*0.1f);
        whole.process(a); split.process(std::span<float>(b).first(17)); split.process(std::span<float>(b).subspan(17));
        check(a == b, "EQ continuous across arbitrary blocks");
        eq.prepare(rate);
        for (int i = 0; i < 10000; ++i) (void)eq.processSample(0.1f);
        eq.setParameters({12,12,12});
        check(std::abs(eq.processSample(0.1f) - 0.1f) < 0.01f, "EQ gain changes start smoothly");
        for (int i = 0; i < static_cast<int>(rate); ++i) {
            if (i % 127 == 0) eq.setParameters(i % 2 ? ToneParameters{12,-12,12} : ToneParameters{-12,12,-12});
            check(std::isfinite(eq.processSample(i % 2 ? 32.0f : -32.0f)), "extreme automation stays finite");
        }
    }
    ToneEQ bad; bad.prepare(std::numeric_limits<double>::quiet_NaN(), {999,-999,std::numeric_limits<float>::infinity()});
    for (float sample : {std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::max(), std::numeric_limits<float>::infinity()})
        check(std::isfinite(bad.processSample(sample)), "invalid EQ rates/parameters/input handled");
    std::cout << "EQ tests: " << failures << " failure(s)\n";
    return failures == 0 ? 0 : 1;
}
