#include "dsp/Modulation.h"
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
int failures = 0;
void check(bool ok, const char* label) { if (!ok) { ++failures; std::cerr << "FAIL: " << label << '\n'; } }
using namespace porto::dsp;
std::vector<float> render(ModulationParameters p) {
    Modulation fx; fx.prepare(48000, p);
    std::vector<float> out(48000);
    for (std::size_t i = 0; i < out.size(); ++i) out[i] = .1f * std::sin(static_cast<float>(i) * .0576f);
    fx.process(out); return out;
}
double difference(const std::vector<float>& a, const std::vector<float>& b) {
    double e = 0; for (std::size_t i = 4800; i < a.size(); ++i) e += std::abs(a[i] - b[i]); return e;
}
}
int main() {
    for (double rate : {8000., 44100., 48000., 96000., 192000., 384000.}) {
        for (int type = 0; type < 9; ++type) {
            ModulationParameters p; p.type = static_cast<ModulationType>(type); p.enabled = true;
            Modulation a, b; a.prepare(rate, p); b.prepare(rate, p);
            bool silent = true;
            for (int i = 0; i < 1000; ++i) silent &= a.processSample(0) == 0;
            check(silent, "every voice preserves silence"); a.prepare(rate, p);
            std::vector<float> whole(static_cast<std::size_t>(rate * .25)), split;
            for (std::size_t i = 0; i < whole.size(); ++i) whole[i] = .1f * std::sin(static_cast<float>(i) * .0576f);
            split = whole;
            p.rateHz = 10; p.depth = p.mix = 1; p.feedback = .85f; p.boostDb = 18;
            track = true; a.setParameters(p); b.setParameters(p);
            a.process(whole);
            for (std::size_t i = 0; i < split.size(); i += 17)
                b.process(std::span<float>(split).subspan(i, std::min<std::size_t>(17, split.size() - i)));
            track = false;
            check(whole == split, "automation independent of block boundaries");
            check(allocations == 0 && frees == 0, "no heap operations in processing or parameter changes");
            const auto before = a.processSample(.1f);
            p.type = static_cast<ModulationType>((type + 1) % 9); a.setParameters(p);
            check(std::abs(a.processSample(.1f) - before) < .08f, "selection begins with a crossfade");
            bool stable = true;
            track = true;
            for (int i = 0; i < static_cast<int>(rate * .25); ++i) {
                const auto x = a.processSample(i % 2 ? 32.f : -32.f);
                stable &= std::isfinite(x) && std::abs(x) <= 32;
            }
            p.enabled = false; a.setParameters(p);
            for (int i = 0; i < static_cast<int>(rate); ++i) (void)a.processSample(.125f);
            track = false;
            check(stable, "extreme inputs and controls stable during transitions");
            check(a.processSample(.125f) == .125f, "bypass settles to exact dry despite warm voices");
            a.prepare(rate);
            check(a.processSample(.125f) == .125f, "initial bypass has no latency");
        }
    }
    ModulationParameters p; p.enabled = true; p.mix = 1;
    for (int type = 0; type < 9; ++type) {
        if (type == 6) continue; // Boost has no modulation controls.
        p.type = static_cast<ModulationType>(type); p.rateHz = 1; p.depth = .7f;
        const auto slow = render(p);
        p.rateHz = 5; const auto fast = render(p);
        check(difference(slow, fast) > 5, "rate changes audible modulation for every modulator");
        p.depth = 0; const auto shallow = render(p);
        check(difference(fast, shallow) > 5, "depth changes audible modulation for every modulator");
        p.mix = 0; const auto dry = render(p); p.mix = 1;
        check(difference(fast, dry) > 5, "each modulator differs audibly from dry");
    }
    p.type = ModulationType::chorus; const auto classic = render(p);
    p.type = ModulationType::ensemble; const auto ensemble = render(p);
    p.type = ModulationType::deepChorus; const auto deep = render(p);
    check(difference(classic, ensemble) > 5 && difference(classic, deep) > 5 && difference(ensemble, deep) > 5,
          "chorus variants have distinct audible delay patterns");
    p.type = ModulationType::flanger; p.depth = .7f; p.feedback = 0;
    const auto lowFeedback = render(p); p.feedback = .85f;
    check(difference(lowFeedback, render(p)) > 5, "flanger feedback changes resonance");
    p = {}; p.type = ModulationType::tremolo; p.enabled = true; p.rateHz = 4; p.depth = p.mix = 1;
    Modulation tremolo; tremolo.prepare(48000, p);
    float lo = 1, hi = 0;
    for (int i = 0; i < 48000; ++i) { float x = tremolo.processSample(.1f); lo = std::min(lo, x); hi = std::max(hi, x); }
    check(lo < .00001f && hi > .09999f, "tremolo reaches specified amplitude range");
    p.type = ModulationType::boost; p.boostDb = 6;
    Modulation boost; boost.prepare(48000, p);
    check(std::abs(boost.processSample(.1f) - .1f * std::pow(10.f, 6.f/20)) < 1e-6f, "boost delivers specified dB gain without delay");
    p.boostDb = 0; boost.prepare(48000, p);
    check(boost.processSample(.1f) == .1f, "zero dB boost is unity");
    Modulation first, second; p.boostDb = 6; first.prepare(48000, p); second.prepare(48000, p);
    check(std::abs(second.processSample(first.processSample(.01f)) - .01f * std::pow(10.f, 12.f/20)) < 1e-6f, "two independent slots compose in series");
    // A silent channel keeps its own histories even while the other is driven.
    Modulation left, right; p.type = ModulationType::chorus; left.prepare(48000, p); right.prepare(48000, p);
    bool isolated = true;
    for (int i = 0; i < 4800; ++i) { (void)left.processSample(.1f); isolated &= right.processSample(0) == 0; }
    check(isolated, "channel histories remain independent");
    const auto nan = std::numeric_limits<float>::quiet_NaN();
    p = {static_cast<ModulationType>(99), nan, nan, nan, nan, true, nan};
    right.prepare(std::numeric_limits<double>::infinity(), p);
    for (float x : {nan, std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::max(), 0.f})
        check(std::isfinite(right.processSample(x)), "invalid parameters rates and inputs sanitized");
    check(allocations == 0 && frees == 0, "all tracked paths allocate and free nothing");
    std::cout << "Modulation tests: " << failures << " failure(s)\n";
    return failures ? 1 : 0;
}
