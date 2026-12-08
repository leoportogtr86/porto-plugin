#include "dsp/Ambience.h"
#include <algorithm>
#include <array>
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
void check(bool ok, const char* name) { if (!ok) { std::cerr << "FAIL: " << name << '\n'; ++failures; } }
using namespace porto::dsp;
std::vector<float> impulse(double rate, AmbienceParameters p, double seconds = 3) {
    Ambience effect; effect.prepare(rate, p);
    std::vector<float> result(static_cast<std::size_t>(rate * seconds));
    result[0] = 1; effect.process(result); return result;
}
double energy(const std::vector<float>& x, std::size_t begin, std::size_t end) {
    double sum = 0; for (auto i = begin; i < end; ++i) sum += static_cast<double>(x[i]) * x[i]; return sum;
}
}
int main() {
    for (double rate : {8000., 44100., 48000., 96000., 192000., 384000.}) {
        AmbienceParameters p; p.delayEnabled = true; p.delayMs = 100; p.delayMix = 0.5f; p.feedback = 0.5f;
        const auto echo = impulse(rate, p, 0.35);
        const auto n = static_cast<std::size_t>(std::lround(rate * 0.1));
        check(echo[0] == 1, "dry signal has no latency");
        check(std::abs(echo[n] - 0.5f) < 1e-5f, "first echo at specified time and mix");
        check(std::abs(echo[2*n] - 0.25f) < 1e-5f, "feedback attenuates second repeat");
        check(energy(echo, 1, n) < 1e-10, "no echo before delay time");
        p.delayEnabled = false; p.reverbEnabled = true; p.reverbMix = 1;
        const auto room = impulse(rate, p);
        check(room[0] == 1, "reverb preserves immediate dry attack");
        check(energy(room, 1, static_cast<std::size_t>(rate * 0.02)) == 0, "reverb onset follows shortest comb");
        check(energy(room, static_cast<std::size_t>(rate * 0.03), static_cast<std::size_t>(rate)) > 0.01, "reverb creates audible tail");
        check(energy(room, static_cast<std::size_t>(rate * 2), room.size()) < energy(room, 1, static_cast<std::size_t>(rate)) * 0.01, "reverb tail decays");
        Ambience effect; effect.prepare(rate, p);
        for (int i = 0; i < 1024; ++i) check(effect.processSample(0) == 0, "effects preserve silence");
        effect.prepare(rate);
        for (int i = 0; i < 4096; ++i) check(effect.processSample(0.125f) == 0.125f, "initial bypass is exact dry");
        effect.prepare(rate, p);
        for (int i = 0; i < static_cast<int>(rate * 0.1); ++i) (void)effect.processSample(0.1f);
        const float before = effect.processSample(0.1f);
        p.reverbEnabled = false; effect.setParameters(p);
        check(std::abs(effect.processSample(0.1f) - before) < 0.01, "bypass starts without a step");
        for (int i = 0; i < static_cast<int>(rate); ++i) (void)effect.processSample(0.1f);
        check(effect.processSample(0.1f) == 0.1f, "bypass settles to dry despite stored tails");
        Ambience a, b; p.delayEnabled = p.reverbEnabled = true; a.prepare(rate, p); b.prepare(rate, p);
        p.delayMs = 20; p.feedback = 0.85f; p.decaySeconds = 10; a.setParameters(p); b.setParameters(p);
        std::vector<float> whole(static_cast<std::size_t>(rate * 0.3)), split;
        for (std::size_t i = 0; i < whole.size(); ++i) whole[i] = 0.1f * std::sin(static_cast<float>(i) * 0.17f);
        split = whole;
        track = true;
        a.process(whole);
        for (std::size_t i = 0; i < split.size(); i += 17) b.process(std::span<float>(split).subspan(i, std::min<std::size_t>(17, split.size() - i)));
        a.setParameters(p);
        track = false;
        check(whole == split, "delay and reverb independent of block boundaries during time change");
        check(allocations == 0 && frees == 0, "no allocation or destruction during parameter updates/process");
        for (float x : whole) check(std::isfinite(x) && std::abs(x) <= 32, "time automation remains finite and bounded");
        effect.prepare(rate, p);
        for (int i = 0; i < static_cast<int>(rate); ++i)
            check(std::isfinite(effect.processSample(i % 2 ? 32 : -32)), "maximum feedback/decay stable with extreme input");
        effect.prepare(rate, p);
        check(effect.processSample(0) == 0, "prepare clears tails");
    }
    AmbienceParameters p; p.reverbEnabled = true; p.reverbMix = 1;
    p.decaySeconds = 0.2f; const auto shortTail = impulse(48000, p);
    p.decaySeconds = 5; const auto longTail = impulse(48000, p);
    check(energy(longTail, 48000, longTail.size()) > energy(shortTail, 48000, shortTail.size()) * 100, "decay control lengthens audible tail");
    p.damping = 0; const auto bright = impulse(48000, p);
    p.damping = 1; const auto dark = impulse(48000, p);
    auto highEnergy = [](const auto& x) { double sum = 0; for (std::size_t i = 2400; i < x.size(); ++i) { const double d = x[i] - x[i-1]; sum += d*d; } return sum; };
    check(highEnergy(dark) < highEnergy(bright) * 0.5, "damping reduces high-frequency tail energy");
    p.delayEnabled = true; p.delayMs = 100; p.feedback = 0; p.delayMix = 1;
    const auto both = impulse(48000, p);
    p.delayEnabled = false; const auto reverbOnly = impulse(48000, p);
    double error = 0;
    for (std::size_t i = 4801; i < both.size(); ++i) error += std::abs(both[i] - reverbOnly[i] - reverbOnly[i-4800]);
    check(error < 0.01, "delay feeds reverb, so each repeat receives a reverb tail");
    // All algorithm pairs, sample rates, extreme controls and transitions.
    for (double rate : {8000., 44100., 48000., 96000., 192000., 384000.}) {
        for (int type = 0; type < 5; ++type) {
            AmbienceParameters q;
            q.delayEnabled = q.reverbEnabled = true;
            q.delayType = static_cast<DelayType>(type); q.reverbType = static_cast<ReverbType>(type);
            q.delayMs = 20; q.feedback = 0.85f; q.decaySeconds = 10;
            q.delayTone = 0; q.tapBalance = 1; q.preDelayMs = 200; q.diffusion = 1;
            Ambience a, b; a.prepare(rate, q); b.prepare(rate, q);
            for (int i = 0; i < 1000; ++i) check(a.processSample(0) == 0, "all types preserve silence");
            a.prepare(rate, q);
            std::vector<float> whole(static_cast<std::size_t>(rate * 0.4)), split;
            for (std::size_t i = 0; i < whole.size(); ++i) whole[i] = i % 2 ? -32.f : 32.f;
            split = whole;
            track = true;
            // A populated tail survives selection without clearing buffers.
            a.process(std::span<float>(whole).first(whole.size()/2));
            b.process(std::span<float>(split).first(split.size()/2));
            q.delayType = static_cast<DelayType>((type+1)%5); q.reverbType = static_cast<ReverbType>((type+2)%5);
            q.delayMs = 2000; q.preDelayMs = 0; q.diffusion = 0; q.delayTone = 1;
            a.setParameters(q); b.setParameters(q);
            a.process(std::span<float>(whole).subspan(whole.size()/2));
            for (std::size_t i = split.size()/2; i < split.size(); i += 17)
                b.process(std::span<float>(split).subspan(i, std::min<std::size_t>(17, split.size()-i)));
            track = false;
            check(whole == split, "all type transitions independent of block boundaries");
            check(allocations == 0 && frees == 0, "all types and switches allocate/free nothing");
            for (float x : whole) check(std::isfinite(x) && std::abs(x) <= 32, "all types stable at extreme settings");
            q.delayEnabled = q.reverbEnabled = false; a.setParameters(q);
            for (std::size_t i = 0; i < static_cast<std::size_t>(rate); ++i) (void)a.processSample(0);
            check(a.processSample(0.125f) == 0.125f, "all types bypass mutes tails exactly");
        }
    }
    AmbienceParameters q; q.delayEnabled = true; q.delayMs = 120; q.feedback = 0; q.delayMix = 1;
    const auto digital = impulse(48000, q, 0.4);
    q.delayType = DelayType::analog; q.delayTone = 0;
    const auto darkAnalog = impulse(48000, q, 0.4);
    q.delayTone = 1; const auto brightAnalog = impulse(48000, q, 0.4);
    check(highEnergy(darkAnalog) < highEnergy(brightAnalog) * 0.1, "analog tone changes audible repeat bandwidth");
    check(highEnergy(brightAnalog) < highEnergy(digital), "analog differs from digital repeats");
    q.delayType = DelayType::multiTap; q.tapBalance = 0;
    const auto singleTap = impulse(48000, q, 0.4);
    check(singleTap == digital, "zero tap balance leaves only final digital tap");
    q.tapBalance = 1; const auto taps = impulse(48000, q, 0.4);
    check(std::abs(taps[1920] - 1.f/3) < 1e-5 && std::abs(taps[3840] - 1.f/3) < 1e-5 && std::abs(taps[5760] - 1.f/3) < 1e-5,
          "multi-tap creates normalized repeats at thirds of selected time");
    std::array<std::vector<float>, 5> responses;
    for (int type = 0; type < 5; ++type) {
        q = {}; q.reverbEnabled = true; q.reverbMix = 1; q.reverbType = static_cast<ReverbType>(type);
        responses[static_cast<std::size_t>(type)] = impulse(48000, q, 1);
        q.preDelayMs = 100; const auto predelayed = impulse(48000, q, 1);
        double shiftError = 0;
        for (std::size_t i = 1; i < 4800; ++i) shiftError += std::abs(predelayed[i]);
        for (std::size_t i = 4801; i < predelayed.size(); ++i)
            shiftError += std::abs(predelayed[i] - responses[static_cast<std::size_t>(type)][i-4800]);
        check(shiftError < 0.001, "predelay shifts reverb reflections without shifting dry attack");
        q.preDelayMs = 0; q.diffusion = 0; const auto sparse = impulse(48000, q, 1);
        q.diffusion = 1; const auto diffuse = impulse(48000, q, 1);
        double difference = 0;
        for (std::size_t i = 1; i < sparse.size(); ++i) difference += std::abs(sparse[i] - diffuse[i]);
        check(difference > 1, "diffusion changes audible reflection pattern for every reverb");
        q.diffusion = 0.5f; q.decaySeconds = 0.2f; const auto shortResponse = impulse(48000, q, 3);
        q.decaySeconds = 5; const auto longResponse = impulse(48000, q, 3);
        check(energy(longResponse, 48000, longResponse.size()) > energy(shortResponse, 48000, shortResponse.size()) * 100,
              "every reverb decay control lengthens tail");
        q.damping = 0; const auto brightResponse = impulse(48000, q, 1);
        q.damping = 1; const auto darkResponse = impulse(48000, q, 1);
        check(highEnergy(darkResponse) < highEnergy(brightResponse) * 0.5, "every reverb damping reduces high frequency tail");
    }
    check(responses[0] != responses[1] && responses[1] != responses[2] && responses[0] != responses[2], "room hall plate have distinct impulse responses");
    for (std::size_t i = 0; i < responses.size(); ++i)
        for (std::size_t j = 0; j < i; ++j) {
            double distance = 0;
            for (std::size_t n = 1; n < responses[i].size(); ++n) distance += std::abs(responses[i][n] - responses[j][n]);
            check(distance > 1, "every reverb has a distinct audible reflection pattern");
        }
    q = {}; q.delayEnabled = true; q.delayMs = 120; q.feedback = 0; q.delayMix = 1;
    q.delayType = DelayType::rhythmic; q.tapBalance = 1;
    const auto rhythm = impulse(48000, q, .4);
    check(std::abs(rhythm[4320] - .5f) < 1e-5 && std::abs(rhythm[5760] - .5f) < 1e-5,
          "rhythmic delay produces dotted eighth and quarter repeats");
    q.tapBalance = 0;
    check(impulse(48000, q, .4) == digital, "rhythmic zero balance preserves final repeat");
    q.delayType = DelayType::tape; q.delayTone = 0;
    const auto darkTape = impulse(48000, q, .4);
    q.delayTone = 1; const auto brightTape = impulse(48000, q, .4);
    check(highEnergy(darkTape) < highEnergy(brightTape) * .1, "tape tone changes repeat bandwidth");
    check(brightTape != brightAnalog && brightTape != digital, "tape flutter changes repeat timing");
    // A steady signal reveals discontinuities better than an empty history.
    Ambience transition; q = {}; q.delayEnabled = q.reverbEnabled = true; transition.prepare(48000, q);
    for (int i = 0; i < 48000; ++i) (void)transition.processSample(0.05f);
    const auto beforeSwitch = transition.processSample(0.05f);
    q.delayType = DelayType::analog; q.reverbType = ReverbType::plate; transition.setParameters(q);
    check(std::abs(transition.processSample(0.05f) - beforeSwitch) < 0.002, "type switch begins with smooth crossfade");
    const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
    Ambience invalid; invalid.prepare(std::numeric_limits<double>::quiet_NaN(), {nan, inf, -999, 999, nan, inf, true, true});
    AmbienceParameters invalidParameters;
    invalidParameters.delayEnabled = invalidParameters.reverbEnabled = true;
    invalidParameters.delayType = static_cast<DelayType>(99); invalidParameters.reverbType = static_cast<ReverbType>(-1);
    invalidParameters.delayTone = nan; invalidParameters.tapBalance = inf;
    invalidParameters.preDelayMs = -999; invalidParameters.diffusion = inf;
    invalid.setParameters(invalidParameters);
    for (float x : {nan, inf, -inf, std::numeric_limits<float>::max(), -32.f, 0.f}) check(std::isfinite(invalid.processSample(x)), "invalid input/rate/parameters sanitized");
    std::cout << "Ambience tests: " << failures << " failure(s)\n";
    return failures == 0 ? 0 : 1;
}
