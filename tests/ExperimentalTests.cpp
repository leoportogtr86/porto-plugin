#include "dsp/Experimental.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <new>
#include <vector>
namespace { bool track = false; int allocations = 0, frees = 0; }
void* operator new(std::size_t n) { if (track) ++allocations; if (auto* p = std::malloc(n ? n : 1)) return p; throw std::bad_alloc(); }
void* operator new[](std::size_t n) { return ::operator new(n); }
void operator delete(void* p) noexcept { if (track && p) ++frees; std::free(p); }
void operator delete[](void* p) noexcept { ::operator delete(p); }
void operator delete(void* p, std::size_t) noexcept { ::operator delete(p); }
void operator delete[](void* p, std::size_t) noexcept { ::operator delete(p); }
namespace {
using namespace porto::dsp;
int failures = 0;
void check(bool ok, const char* text) { if (!ok) { ++failures; std::cerr << "FAIL: " << text << '\n'; } }
std::vector<float> render(ExperimentalParameters p) {
    Experimental effect; effect.prepare(48000, p);
    std::vector<float> out(48000);
    for (std::size_t i = 0; i < out.size(); ++i) out[i] = effect.processSample(.1f * std::sin(static_cast<float>(i) * .04f));
    return out;
}
double difference(const auto& a, const auto& b) {
    double sum = 0; for (std::size_t i = 10000; i < a.size(); ++i) sum += std::abs(a[i]-b[i]); return sum;
}
}
int main() {
    for (double rate : {8000., 44100., 48000., 96000., 192000., 384000.}) {
        for (int type = 0; type < 4; ++type) {
            ExperimentalParameters p; p.type = static_cast<ExperimentalType>(type); p.enabled = true;
            Experimental a, b; a.prepare(rate, p); b.prepare(rate, p);
            bool silent = true;
            for (int i = 0; i < 1000; ++i) silent &= a.processSample(0) == 0;
            check(silent, "fresh algorithms preserve silence"); a.prepare(rate, p);
            std::vector<float> whole(static_cast<std::size_t>(rate * .2)), split;
            for (std::size_t i = 0; i < whole.size(); ++i) whole[i] = .1f * std::sin(static_cast<float>(i) * .04f);
            split = whole;
            p.frequencyHz = 2000; p.character = p.mix = p.level = 1;
            track = true; a.setParameters(p); b.setParameters(p);
            for (auto& x : whole) x = a.processSample(x);
            for (std::size_t offset = 0; offset < split.size(); offset += 17)
                for (std::size_t i = offset; i < std::min(offset + 17, split.size()); ++i) split[i] = b.processSample(split[i]);
            bool stable = true;
            for (int i = 0; i < static_cast<int>(rate * .25); ++i) {
                p.type = static_cast<ExperimentalType>((type + i/128) % 4); a.setParameters(p);
                float x = a.processSample(i%2 ? -32.f : 32.f); stable &= std::isfinite(x) && std::abs(x) <= 32;
            }
            p.enabled = false; a.setParameters(p);
            (void)a.processSample(0); const auto firstWeight = a.routingMix();
            for (int i = 0; i < static_cast<int>(rate); ++i) (void)a.processSample(0);
            track = false;
            check(whole == split, "algorithm state independent of blocks during automation");
            check(stable, "all algorithms and switches bounded at extremes");
            check(firstWeight > .9f && firstWeight < 1, "disable begins smoothed routing transition");
            check(a.routingMix() == 0, "bypass returns exactly to normal branch");
            a.prepare(rate); check(a.routingMix() == 0 && a.processSample(0) == 0, "prepare resets state and starts bypassed");
        }
    }
    ExperimentalParameters p; p.enabled = true;
    for (int type = 0; type < 4; ++type) {
        p.type = static_cast<ExperimentalType>(type); p.frequencyHz = 100; p.character = .1f;
        const auto original = render(p);
        p.frequencyHz = 800; check(difference(original, render(p)) > 5, "frequency affects every algorithm");
        p.frequencyHz = 100; p.character = 1; check(difference(original, render(p)) > 5, "character affects every algorithm");
        p.mix = 0; const auto dry = render(p); p.mix = 1;
        check(difference(original, dry) > 5, "each algorithm transforms guitar input");
        p.level = 0; const auto muted = render(p); p.level = .5f;
        check(std::all_of(muted.begin(), muted.end(), [](float x){ return x == 0; }), "level zero silences experimental branch");
    }
    // Fixed oscillator responds to the instrument envelope and the selected frequency.
    p = {}; p.enabled = true; p.character = 0; p.level = 1; p.frequencyHz = 220;
    Experimental synth; synth.prepare(48000, p);
    float peak = 0; int crossings = 0; float previous = 0;
    for (int i = 0; i < 48000; ++i) {
        float x = synth.processSample(.1f); peak = std::max(peak, std::abs(x));
        if (i >= 24000 && x >= 0 && previous < 0) ++crossings;
        previous = x;
    }
    check(peak > .099f && peak < .101f && crossings >= 109 && crossings <= 111, "synth follows input amplitude and oscillates at selected 220 Hz");
    for (int i = 0; i < 96000; ++i) previous = synth.processSample(0);
    check(previous == 0, "synth envelope decays to silence after input stops");
    // Full experimental routing ignores any model/cabinet signal; disabled restores it.
    Experimental router; p.enabled = true; router.prepare(48000, p);
    const float generated = router.processSample(.1f), weight = router.routingMix();
    check(Experimental::routeSample(.8f, generated, weight) == generated, "active routing completely replaces amp/cab branch");
    p.enabled = false; router.prepare(48000, p);
    check(Experimental::routeSample(.8f, .3f, router.routingMix()) == .8f, "disabled routing restores model output");
    const auto nan = std::numeric_limits<float>::quiet_NaN();
    p = {static_cast<ExperimentalType>(99), nan, nan, nan, nan, true};
    router.prepare(std::numeric_limits<double>::infinity(), p);
    for (float x : {nan, std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::max(), 0.f}) check(std::isfinite(router.processSample(x)), "invalid values sanitized");
    check(allocations == 0 && frees == 0, "processing and automation allocate/free nothing");
    std::cout << "Experimental tests: " << failures << " failure(s)\n";
    return failures ? 1 : 0;
}
