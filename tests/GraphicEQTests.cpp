#include "dsp/GraphicEQ.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <new>
#include <numbers>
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
void check(bool ok, const char* name) { if (!ok) { ++failures; std::cerr << "FAIL: " << name << '\n'; } }
double response(double rate, double hz, GraphicEQParameters p) {
    GraphicEQ eq; eq.prepare(rate, p);
    double in = 0, out = 0;
    // Narrow low-frequency bands need enough cycles to settle before RMS.
    const int length = static_cast<int>(rate * std::max(0.5, 30.0 / hz));
    for (int i = 0; i < length; ++i) {
        const float x = 0.001f * static_cast<float>(std::sin(2 * std::numbers::pi * hz * i / rate));
        const float y = eq.processSample(x);
        if (i > length / 2) { in += x*x; out += y*y; }
    }
    return 10 * std::log10(out / in);
}
}
int main() {
    for (int mode = 0; mode < 4; ++mode) {
        GraphicEQParameters p; p.mode = mode; p.enabled = true;
        check(std::abs(response(48000, 440, p)) < 0.00001, "all modes flat at zero dB");
        for (int band = 0; band < GraphicEQ::bandCount(mode); ++band) {
            p.gainsDb.fill(0); p.gainsDb[static_cast<std::size_t>(band)] = 12;
            const double hz = GraphicEQ::frequency(mode, band);
            const double gain = response(48000, std::min(hz, 19200.), p);
            if (std::abs(gain - 12) >= 0.1) std::cerr << "mode=" << mode << " hz=" << hz << " gain=" << gain << '\n';
            check(std::abs(gain - 12) < 0.1, "every band boosts its center by 12 dB");
        }
        p.gainsDb.fill(0); p.gainsDb[static_cast<std::size_t>(GraphicEQ::bandCount(mode)/2)] = -12;
        check(std::abs(response(48000, GraphicEQ::frequency(mode, GraphicEQ::bandCount(mode)/2), p) + 12) < 0.1, "band cuts center by 12 dB");
    }
    for (double rate : {8000., 44100., 48000., 96000., 192000., 384000.}) {
        GraphicEQ eq; GraphicEQParameters p; p.mode = 3; p.enabled = true;
        eq.prepare(rate, p);
        for (int i = 0; i < 1024; ++i) check(eq.processSample(0) == 0, "graphic EQ preserves silence");
        p.gainsDb.fill(12); eq.prepare(rate, p);
        bool bounded = true;
        for (int i = 0; i < 4096; ++i) { const float y = eq.processSample(i % 2 ? 32 : -32); bounded &= std::isfinite(y) && std::abs(y) <= 32; }
        check(bounded, "all bands at maximum stay bounded at every rate");
        p.enabled = false; eq.prepare(rate, p);
        for (int i = 0; i < 1024; ++i) check(eq.processSample(0.125f) == 0.125f, "initial bypass exactly dry with non-neutral gains");
        p.gainsDb.fill(0); p.enabled = true; p.mode = 0; eq.prepare(rate, p);
        for (int i = 0; i < 1024; ++i) (void)eq.processSample(0.1f);
        p.gainsDb[0] = 12; eq.setParameters(p);
        check(std::abs(eq.processSample(0.1f) - 0.1f) < 0.001, "band changes smoothed per sample");
        GraphicEQ whole, split; whole.prepare(rate, p); split.prepare(rate, p);
        std::vector<float> a(8192), b;
        for (std::size_t i = 0; i < a.size(); ++i) a[i] = 0.01f * std::sin(static_cast<float>(i)*0.13f);
        b = a; p.mode = 3; p.gainsDb.fill(-12);
        track = true;
        whole.setParameters(p); split.setParameters(p);
        whole.process(a);
        for (std::size_t i = 0; i < b.size(); i += 17) split.process(std::span<float>(b).subspan(i, std::min<std::size_t>(17, b.size()-i)));
        track = false;
        check(a == b, "mode crossfades and filter states independent of block boundaries");
        check(allocations == 0 && frees == 0, "EQ processing and parameter updates allocate/free nothing");
        float previous = 0; bool stable = true; float jump = 0;
        for (int i = 0; i < 16000; ++i) {
            if (i % 1000 == 0) { p.mode = (i / 1000) % 4; p.enabled = i < 8000; p.gainsDb.fill(i % 2000 ? 12 : -12); whole.setParameters(p); }
            const float y = whole.processSample(0.01f);
            if (i > 1000) jump = std::max(jump, std::abs(y-previous));
            stable &= std::isfinite(y); previous = y;
        }
        check(stable && jump < 0.01f, "rapid mode/bypass changes remain smooth");
    }
    GraphicEQ eq; GraphicEQParameters p; p.enabled = true; p.mode = 999; p.gainsDb.fill(std::numeric_limits<float>::infinity());
    eq.prepare(std::numeric_limits<double>::quiet_NaN(), p);
    for (float x : {std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(), std::numeric_limits<float>::max()}) check(std::isfinite(eq.processSample(x)), "invalid rate/mode/gain/input sanitized");
    std::cout << "Graphic EQ tests: " << failures << " failure(s)\n";
    return failures == 0 ? 0 : 1;
}
