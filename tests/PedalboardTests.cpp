#include "dsp/Pedalboard.h"

#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <span>

namespace {
int failures = 0;
void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        ++failures;
    }
}
bool near(float a, float b, float tolerance = 1.0e-6f) {
    return std::abs(a - b) < tolerance;
}
} // namespace

int main() {
    using porto::dsp::Parameters;
    using porto::dsp::Pedalboard;
    for (double rate : {44100.0, 48000.0, 96000.0, 192000.0}) {
        Pedalboard pedal;
        pedal.prepare(rate);
        for (int i = 0; i < 1024; ++i)
            check(pedal.processSample(0.0f) == 0.0f, "silence stays silent");

        Parameters bypass;
        bypass.bypass = true;
        bypass.inputDb = 6.0f;
        bypass.outputDb = -6.0f;
        pedal.prepare(rate, bypass);
        check(near(pedal.processSample(0.125f), 0.125f), "bypass keeps input/output gains");

        Parameters wet;
        wet.mix = 1.0f;
        wet.drive = 3.0f;
        wet.outputDb = 0.0f;
        pedal.prepare(rate, wet);
        check(near(pedal.processSample(0.25f), std::tanh(0.75f)), "wet overdrive transfer");
        check(near(pedal.processSample(-0.25f), -std::tanh(0.75f)), "symmetric overdrive");

        wet.mix = 0.0f;
        pedal.prepare(rate, wet);
        check(near(pedal.processSample(0.25f), 0.25f), "dry mix keeps clean signal");

        pedal.prepare(rate, wet);
        wet.outputDb = -60.0f;
        pedal.setParameters(wet);
        const float first = pedal.processSample(0.25f);
        check(first > 0.24f && first < 0.25f, "gain change is smoothed");
        for (int i = 0; i < static_cast<int>(rate); ++i)
            (void)pedal.processSample(0.25f);
        check(near(pedal.processSample(0.25f), 0.00025f), "gain reaches target");
    }

    Pedalboard whole, split;
    whole.prepare(48000.0);
    split.prepare(48000.0);
    Parameters changed;
    changed.drive = 12.0f;
    changed.mix = 0.9f;
    whole.setParameters(changed);
    split.setParameters(changed);
    std::array<float, 257> a{}, b{};
    for (std::size_t i = 0; i < a.size(); ++i)
        a[i] = b[i] = 0.3f * std::sin(static_cast<float>(i) * 0.1f);
    whole.process(a);
    split.process(std::span<float>(b).first(1));
    split.process(std::span<float>(b).subspan(1, 63));
    split.process(std::span<float>(b).subspan(64));
    split.process({});
    check(a == b, "processing is independent of block partitioning, including empty blocks");

    Pedalboard extreme;
    Parameters invalid;
    invalid.inputDb = std::numeric_limits<float>::infinity();
    invalid.drive = std::numeric_limits<float>::quiet_NaN();
    invalid.mix = -100.0f;
    invalid.outputDb = 999.0f;
    extreme.prepare(std::numeric_limits<double>::quiet_NaN(), invalid);
    for (float input : {0.0f, 1.0f, -1.0f, 1000.0f, -1000.0f,
                        std::numeric_limits<float>::max(),
                        std::numeric_limits<float>::infinity(),
                        std::numeric_limits<float>::quiet_NaN()}) {
        const float output = extreme.processSample(input);
        check(std::isfinite(output) && std::abs(output) <= 1.0f,
              "invalid parameters and extreme input produce finite bounded output");
    }
    check(extreme.processSample(std::numeric_limits<float>::quiet_NaN()) == 0.0f,
          "non-finite input becomes silence");

    if (failures != 0)
        return EXIT_FAILURE;
    std::cout << "DSP tests passed\n";
    return EXIT_SUCCESS;
}
