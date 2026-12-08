#include "DriveBank.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace porto::dsp {
namespace {
constexpr std::array<DriveInfo, DriveBank::modelCount> catalog{{
    {"TS9", {"Drive","Tone","Level",""}, 3, {}, 0},
    {"OCD", {"Drive","Tone","Volume",""}, 3, {"LP","HP",""}, 2},
    {"Klon", {"Gain","Treble","Output",""}, 3, {}, 0},
    {"Bluesbreaker", {"Gain","Tone","Volume",""}, 3, {}, 0},
    {"SD-1", {"Drive","Tone","Level",""}, 3, {}, 0},
    {"DS-1", {"Dist","Tone","Level",""}, 3, {}, 0},
    {"RAT", {"Distortion","Filter","Volume",""}, 3, {}, 0},
    {"Timmy V2", {"Gain","Bass","Treble","Volume"}, 4, {"Simétrico","Assimétrico","Headroom"}, 3},
    {"Big Muff", {"Sustain","Tone","Volume",""}, 3, {}, 0},
    {"BD-2", {"Gain","Tone","Level",""}, 3, {}, 0}
}};
double lowpass(double x, double coefficient, double& state) noexcept {
    state += coefficient * (x - state);
    if (std::abs(state) < 1e-25) state = 0;
    return state;
}
double lookup(const std::array<double, 101>& values, double position) noexcept {
    const double x = std::clamp(position, 0.0, 1.0) * 100;
    const auto i = static_cast<std::size_t>(x);
    if (i >= 100) return values[100];
    return values[i] + (x - static_cast<double>(i)) * (values[i + 1] - values[i]);
}
}
const DriveInfo& DriveBank::info(DriveModel model) noexcept {
    return catalog[static_cast<std::size_t>(std::clamp(static_cast<int>(model), 0, modelCount - 1))];
}
DriveParameters DriveBank::sanitize(DriveParameters p) noexcept {
    p.model = static_cast<DriveModel>(std::clamp(static_cast<int>(p.model), 0, modelCount - 1));
    for (float& c : p.controls) c = std::isfinite(c) ? std::clamp(c, 0.0f, 1.0f) : 0.5f;
    p.mode = std::clamp(p.mode, 0, std::max(0, info(p.model).modeCount - 1));
    return p;
}
void DriveBank::prepare(double rate, DriveParameters initial, bool bypass) noexcept {
    if (!std::isfinite(rate) || rate < 8000 || rate > 384000) rate = 48000;
    const double highRate = rate * 4;
    auto alpha = [highRate](double hz) { return 1 - std::exp(-2 * std::numbers::pi * std::min(hz, highRate * 0.45) / highRate); };
    auto rc = [](double r, double c) { return 1 / (2 * std::numbers::pi * r * c); };
    for (int m = 0; m < modelCount; ++m) {
        auto& t = tables_[static_cast<std::size_t>(m)];
        auto model = static_cast<DriveModel>(m);
        double pre = 80, second = 1500, post = 7000;
        switch (model) {
            case DriveModel::ts9: pre = rc(4700,47e-9); break;
            case DriveModel::ocd: pre = rc(2200,68e-9); break;
            case DriveModel::klon: pre = rc(15000,82e-9); second = 1600; break;
            case DriveModel::bluesbreaker: pre = rc(27000,10e-9); post = 7000; break;
            case DriveModel::sd1: pre = rc(4700,47e-9); post = 6000; break;
            case DriveModel::ds1: pre = rc(4700,1e-6); second = rc(6800,100e-9); post = 1100; break;
            case DriveModel::rat: pre = rc(560,4.7e-6); second = rc(47,2.2e-6); post = 16000; break;
            case DriveModel::timmy: pre = 50; post = 12000; break;
            case DriveModel::bigMuff: pre = 35; second = rc(33000,3.9e-9); post = rc(39000,12e-9); break;
            case DriveModel::bd2: pre = 60; second = 120; post = 5000; break;
            case DriveModel::count: break;
        }
        t.highpass = alpha(pre); t.second = alpha(second); t.lowpass = alpha(post);
        t.clipLowpass = alpha(rc(100000,470e-12));
        t.dc = std::exp(-2 * std::numbers::pi * 5 / highRate); t.slew = 0.3e6 / highRate;
        for (std::size_t i = 0; i <= 100; ++i) {
            const double p = static_cast<double>(i) / 100, pot = p * p;
            double gain = 1, tone = 300 + 9700 * pot;
            switch (model) {
                case DriveModel::ts9: gain = 1 + (51000 + 500000 * pot) / 4700; break;
                case DriveModel::ocd: gain = 1 + (33000 + 1000000 * pot) / 2200; tone = rc(1000 + (1-p)*10000,47e-9); break;
                case DriveModel::klon: gain = 1 + 100000 * pot / 2000; tone = 1600; break;
                case DriveModel::bluesbreaker: gain = 1.2 + 9 * pot; tone = rc(6800 + (1-p)*25000,10e-9); break;
                case DriveModel::sd1: gain = 1 + (33000 + 1000000 * pot) / 4700; tone = 500 + 9000 * pot; break;
                case DriveModel::ds1: gain = 1 + (1000 + 100000 * pot) / 4700; tone = 1000; break;
                case DriveModel::rat: gain = 100 + 99900 * pot; tone = rc(1500 + 100000 * pot,3.3e-9); break;
                case DriveModel::timmy: gain = 1 + (3300 + 1000000 * pot) / 3300; tone = rc(1000 + 50000 * pot,10e-9); break;
                case DriveModel::bigMuff: gain = 1 + 12 * pot; tone = 1000; break;
                case DriveModel::bd2: gain = 1.2 + 15 * pot; tone = 600 + 9000 * pot; break;
                case DriveModel::count: break;
            }
            t.gain[i] = gain; t.tone[i] = alpha(tone);
            t.bass[i] = alpha(35 + 1100 * pot); // Timmy V2 clockwise bass cut, before clipping.
        }
    }
    // Blackman-windowed sinc, cutoff 0.10 cycles/high-rate sample. The two FIR
    // group delays sum to 128 high-rate samples = 32 native-rate samples.
    double total = 0;
    for (std::size_t i = 0; i < taps; ++i) {
        const double n = static_cast<double>(i), offset = n - 64;
        const double sinc = std::abs(offset) < 0.1 ? 0.2 : std::sin(0.2 * std::numbers::pi * offset) / (std::numbers::pi * offset);
        const double window = 0.42 - 0.5 * std::cos(2 * std::numbers::pi * n / 128) + 0.08 * std::cos(4 * std::numbers::pi * n / 128);
        fir_[i] = sinc * window; total += fir_[i];
    }
    for (auto& coefficient : fir_) coefficient /= total;
    inputHistory_.fill(0); outputHistory_.fill(0); dryHistory_.fill(0);
    inputHead_ = outputHead_ = dryHead_ = 0;
    active_ = 0; fade_ = 1; fadeStep_ = 1 / (0.020 * highRate);
    smoothing_ = 1 - std::exp(-1 / (0.020 * highRate));
    mixSmoothing_ = 1 - std::exp(-1 / (0.020 * rate)); mix_ = bypass ? 0 : 1;
    initial = sanitize(initial);
    for (auto& voice : voices_) {
        voice = Voice{}; voice.target = initial;
        for (std::size_t i = 0; i < 4; ++i) voice.controls[i] = initial.controls[i];
    }
    prepared_ = true;
}
void DriveBank::setParameters(DriveParameters p) noexcept {
    p = sanitize(p);
    if (p.model != voices_[static_cast<std::size_t>(active_)].target.model
        || p.mode != voices_[static_cast<std::size_t>(active_)].target.mode) {
        // Queue rapid UI choices implicitly: the next block reads the latest
        // choice again after the current crossfade, without an abrupt reset.
        if (fade_ < 1) return;
        active_ = 1 - active_; fade_ = 0;
        auto& voice = voices_[static_cast<std::size_t>(active_)];
        voice = Voice{}; voice.target = p;
        for (std::size_t i = 0; i < 4; ++i) voice.controls[i] = p.controls[i];
    } else voices_[static_cast<std::size_t>(active_)].target = p;
}

double DriveBank::diode(double x, double k, double positive, double negative) noexcept {
    if (std::abs(x) < 1e-15) return x;
    // Solve v + k*(exp(v/Vt+) - exp(-v/Vt-)) = input. Series diode counts
    // change Vt independently for asymmetric clipping. Fixed bounded Newton
    // iterations; no convergence loop, heap, or exceptions in processing.
    const double thermal = x > 0 ? positive : negative;
    double v = std::copysign(std::min(std::abs(x), thermal * std::log1p(std::abs(x) / k)), x);
    for (int i = 0; i < 6; ++i) {
        const double ep = std::exp(std::clamp(v / positive, -45.0, 45.0));
        const double en = std::exp(std::clamp(-v / negative, -45.0, 45.0));
        const double delta = (v + k * (ep - en) - x) / (1 + k * (ep / positive + en / negative));
        v -= std::clamp(delta, -0.25, 0.25);
    }
    return std::clamp(v, -4.5, 4.5);
}

double DriveBank::voiceSample(Voice& voice, double input) noexcept {
    const auto model = voice.target.model;
    const auto& t = tables_[static_cast<std::size_t>(model)];
    for (std::size_t i = 0; i < 4; ++i) {
        const double delta = voice.target.controls[i] - voice.controls[i];
        voice.controls[i] = std::abs(delta) < 1e-9 ? voice.target.controls[i] : voice.controls[i] + smoothing_ * delta;
    }
    auto& s = voice.history;
    const double drive = voice.controls[0], tone = voice.controls[1];
    const double gain = lookup(t.gain, drive);
    double hp = input - lowpass(input, t.highpass, s[0]);
    double y = 0;
    switch (model) {
        case DriveModel::ts9:
            y = input + diode((gain - 1) * hp, (51000 + 500000 * drive * drive) * 2e-12, 0.045, 0.045);
            y = lowpass(y, lookup(t.tone, tone), s[4]) * (0.55 + tone * 0.5);
            break;
        case DriveModel::ocd: {
            y = diode(input + (gain - 1) * hp, 1e-6, 0.085, 0.075);
            const double filtered = lowpass(y, lookup(t.tone, tone), s[4]);
            y = voice.target.mode == 1 ? filtered * 1.3 + (y-filtered) * 0.2 : filtered;
            break;
        }
        case DriveModel::klon: {
            const double clipped = diode(gain * hp, 1e-5, 0.027, 0.027);
            y = (1-drive) * input + drive * clipped;
            const double low = lowpass(y, t.second, s[4]);
            y = low + (y-low) * (0.35 + tone * 1.8);
            break;
        }
        case DriveModel::bluesbreaker:
            y = input * (1 + 2 * drive) + hp * gain;
            y = input + diode(y - input, 220000 * 2e-12, 0.09, 0.09);
            y = lowpass(y, lookup(t.tone, tone), s[4]) * 0.65;
            break;
        case DriveModel::sd1:
            y = input + diode((gain-1) * hp, (33000 + 1000000 * drive * drive) * 2e-12, 0.045, 0.09);
            y = lowpass(y, lookup(t.tone, tone), s[4]) * (0.5 + tone * 0.65);
            break;
        case DriveModel::ds1: {
            const double first = diode(3.5 * hp, 1e-6, 0.10, 0.08);
            y = diode(first * gain, 2.2e-9, 0.045, 0.045);
            const double low = lowpass(y, t.second, s[3]);
            const double high = y - lowpass(y, t.lowpass, s[4]);
            y = 0.75 * ((1-tone) * low + tone * high);
            break;
        }
        case DriveModel::rat: {
            const double upper = input - lowpass(input, t.second, s[1]);
            const double amplified = std::clamp(input + gain * (hp/560 + upper/47), -4.5, 4.5);
            s[2] += std::clamp(amplified - s[2], -t.slew, t.slew);
            y = diode(s[2], 1e-9, 0.045, 0.045);
            y = lowpass(y, lookup(t.tone, tone), s[4]);
            break;
        }
        case DriveModel::timmy: {
            hp = input - lowpass(input, lookup(t.bass, tone), s[1]);
            const double positive = voice.target.mode == 2 ? 0.09 : 0.045;
            const double negative = voice.target.mode == 0 ? 0.045 : 0.09;
            y = input + diode((gain-1) * hp, (3300 + 1000000*drive*drive)*2e-12, positive, negative);
            y = lowpass(y, lookup(t.tone, voice.controls[2]), s[4]);
            break;
        }
        case DriveModel::bigMuff: {
            y = diode(hp * gain, 470000 * 2e-12, 0.045, 0.045);
            y = lowpass(y, t.clipLowpass, s[1]);
            // Feedback clipping in two cascaded transistor gain stages.
            y = diode(y * 10, 470000 * 2e-12, 0.045, 0.045);
            y = lowpass(y, t.clipLowpass, s[2]);
            const double low = lowpass(y, t.lowpass, s[3]);
            const double high = y - lowpass(y, t.second, s[4]);
            y = (1-tone) * low + tone * high;
            break;
        }
        case DriveModel::bd2: {
            y = diode(hp * gain, 1e-7, 0.10, 0.085);
            const double low = lowpass(y, lookup(t.bass, 0.5), s[1]);
            const double high = y - lowpass(y, lookup(t.tone, 0.4), s[2]);
            y = diode((low + high) * gain, 1e-7, 0.085, 0.10);
            y = lowpass(y, lookup(t.tone, tone), s[4]);
            y += 0.3 * lowpass(y, t.second, s[3]);
            break;
        }
        case DriveModel::count: break;
    }
    // AC coupling removes diode asymmetry DC. Output control is independent
    // from input drive, with a squared taper and exact zero at minimum.
    const double dc = y - s[6] + t.dc * s[7]; s[6] = y; s[7] = dc;
    const double volume = voice.controls[model == DriveModel::timmy ? 3 : 2];
    return std::clamp(dc * 4 * volume * volume, -32.0, 32.0);
}

float DriveBank::processSample(float input, bool bypass) noexcept {
    if (!prepared_) return std::isfinite(input) ? input : 0;
    const double clean = std::isfinite(input) ? std::clamp(input, -32.0f, 32.0f) : 0;
    inputHead_ = (inputHead_ + inputHistory_.size() - 1) % inputHistory_.size();
    inputHistory_[inputHead_] = clean;
    double wet = 0;
    for (std::size_t phase = 0; phase < 4; ++phase) {
        double interpolated = 0;
        for (std::size_t k = phase, i = 0; k < taps; k += 4, ++i)
            interpolated += fir_[k] * inputHistory_[(inputHead_ + i) % inputHistory_.size()] * 4;
        double sample = voiceSample(voices_[static_cast<std::size_t>(active_)], interpolated);
        if (fade_ < 1) {
            const double old = voiceSample(voices_[static_cast<std::size_t>(1-active_)], interpolated);
            sample = old + fade_ * (sample-old); fade_ = std::min(1.0, fade_ + fadeStep_);
        }
        outputHead_ = (outputHead_ + taps - 1) % taps;
        outputHistory_[outputHead_] = sample;
        if (phase == 0)
            for (std::size_t k = 0; k < taps; ++k) wet += fir_[k] * outputHistory_[(outputHead_ + k) % taps];
    }
    const float dry = dryHistory_[dryHead_]; dryHistory_[dryHead_] = static_cast<float>(clean);
    dryHead_ = (dryHead_ + 1) % dryHistory_.size();
    const double delta = (bypass ? 0.0 : 1.0) - mix_;
    mix_ = std::abs(delta) < 1e-9 ? (bypass ? 0 : 1) : mix_ + mixSmoothing_ * delta;
    const double result = dry + mix_ * (wet - dry);
    return std::isfinite(result) ? static_cast<float>(std::clamp(result, -32.0, 32.0)) : 0;
}
void DriveBank::process(std::span<float> samples, bool bypass) noexcept {
    for (float& sample : samples) sample = processSample(sample, bypass);
}
} // namespace porto::dsp
