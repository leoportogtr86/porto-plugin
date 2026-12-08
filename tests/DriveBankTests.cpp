#include "dsp/DriveBank.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <limits>
#include <vector>
namespace {
int failures = 0;
void check(bool ok, const char* name) { if (!ok) { std::cerr << "FAIL: " << name << '\n'; ++failures; } }
std::vector<float> render(porto::dsp::DriveParameters p, double rate = 48000, double frequency = 1100) {
    porto::dsp::DriveBank drive; drive.prepare(rate,p);
    std::vector<float> result(8192);
    for (std::size_t i = 0; i < result.size(); ++i)
        result[i] = drive.processSample(0.12f * static_cast<float>(std::sin(static_cast<double>(i) * frequency * 6.283185307179586 / rate)));
    return result;
}
double energy(const std::vector<float>& signal) {
    double sum = 0; for (std::size_t i = signal.size()/2; i < signal.size(); ++i) sum += signal[i] * signal[i];
    return sum;
}
double difference(const std::vector<float>& a, const std::vector<float>& b) {
    double result = 0;
    for (std::size_t i = a.size()/2; i < a.size(); ++i) result += std::abs(a[i]-b[i]);
    return result;
}
}
int main() {
    using namespace porto::dsp;
    std::array<std::vector<float>,DriveBank::modelCount> identities;
    for (int m = 0; m < DriveBank::modelCount; ++m) {
        DriveParameters p; p.model = static_cast<DriveModel>(m);
        const auto& info = DriveBank::info(p.model);
        std::cout << "Checking " << info.name << '\n';
        for (double rate : {44100.0,48000.0,96000.0}) {
            DriveBank silent; silent.prepare(rate,p);
            for (int i = 0; i < 512; ++i) check(silent.processSample(0) == 0,"all drive models preserve digital silence");
            auto output = render(p,rate);
            check(energy(output) > 1e-7,"selected drive produces nonzero signal");
            for (float value : output) check(std::isfinite(value) && std::abs(value)<=32,"model output finite and bounded");
            DriveBank whole, split; whole.prepare(rate,p); split.prepare(rate,p);
            p.controls[0] = 0.9f; whole.setParameters(p); split.setParameters(p); p.controls[0] = 0.5f;
            std::array<float,257> a{},b{};
            for (std::size_t i = 0; i < a.size(); ++i) a[i] = b[i] = 0.1f * std::sin(static_cast<float>(i)*0.2f);
            whole.process(a); split.process(std::span<float>(b).first(1)); split.process(std::span<float>(b).subspan(1,17)); split.process(std::span<float>(b).subspan(18));
            check(a == b,"drive smoothing/oversampling independent of block boundaries");
        }
        identities[static_cast<std::size_t>(m)] = render(p);
        for (int c = 0; c < info.controlCount; ++c) {
            auto low = p, high = p;
            low.controls[static_cast<std::size_t>(c)] = 0.1f;
            high.controls[static_cast<std::size_t>(c)] = 0.9f;
            const auto a = render(low), b = render(high);
            check(difference(a,b) > 0.01,"every visible pedal control changes the processed audio");
        }
        const int volume = info.controlCount - 1;
        auto muted = p; muted.controls[static_cast<std::size_t>(volume)] = 0;
        check(energy(render(muted)) == 0,"pedal level minimum is actual silence");
        for (int mode = 1; mode < info.modeCount; ++mode) {
            auto changed = p; changed.mode = mode;
            check(difference(render(p),render(changed)) > 0.01,"every displayed hardware mode changes audio");
        }
    }
    for (int a = 0; a < DriveBank::modelCount; ++a)
        for (int b = a+1; b < DriveBank::modelCount; ++b)
            check(difference(identities[static_cast<std::size_t>(a)],identities[static_cast<std::size_t>(b)]) > 0.1,
                  "all ten drive models have distinct transfer/filter responses");
    DriveParameters rat; rat.model=DriveModel::rat;
    auto dark=rat, bright=rat; dark.controls[1]=1; bright.controls[1]=0;
    check(energy(render(dark,48000,5000)) < energy(render(bright,48000,5000))*0.1,"RAT Filter clockwise cuts high frequencies");
    DriveParameters timmy; timmy.model=DriveModel::timmy;
    dark=timmy; bright=timmy; dark.controls[2]=1; bright.controls[2]=0;
    check(energy(render(dark,48000,5000)) < energy(render(bright,48000,5000))*0.1,"Timmy V2 Treble clockwise cuts highs");
    dark=timmy; bright=timmy; dark.controls[1]=1; bright.controls[1]=0;
    check(energy(render(dark,48000,80)) < energy(render(bright,48000,80)),"Timmy V2 Bass clockwise cuts lows before clipping");
    // Fixed bypass latency preserves alignment through model/bypass changes.
    DriveBank bypass; bypass.prepare(48000,{},true);
    for (int i=0;i<96;++i) {
        const float value=bypass.processSample(i==0?1.0f:0.0f,true);
        check(value == (i==DriveBank::latencySamples?1.0f:0.0f),"bypass has exact documented 32-sample latency");
    }
    // Switches and extreme scalar automation stay bounded, including invalid input.
    DriveBank switches; switches.prepare(48000);
    float previous=0, biggestJump=0;
    for (int i=0;i<24000;++i) {
        if(i%1000==0) { DriveParameters p; p.model=static_cast<DriveModel>((i/1000)%DriveBank::modelCount); switches.setParameters(p); }
        const float y=switches.processSample(0.1f,i>16000);
        if(i>1000) biggestJump=std::max(biggestJump,std::abs(y-previous));
        previous=y; check(std::isfinite(y),"drive model/bypass transitions finite");
    }
    check(biggestJump<0.05f,"DC model/bypass changes crossfade without discontinuous step");
    DriveParameters invalid; invalid.model=static_cast<DriveModel>(999); invalid.mode=999;
    invalid.controls={std::numeric_limits<float>::quiet_NaN(),-99,999,std::numeric_limits<float>::infinity()};
    switches.prepare(std::numeric_limits<double>::infinity(),invalid);
    for(float input:{0.0f,32.0f,-32.0f,std::numeric_limits<float>::max(),std::numeric_limits<float>::infinity(),std::numeric_limits<float>::quiet_NaN()})
        check(std::isfinite(switches.processSample(input)),"invalid drive parameters and extreme input handled");
    std::cout<<"Drive tests: "<<failures<<" failure(s)\n";
    return failures==0?0:1;
}
