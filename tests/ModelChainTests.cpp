#include "ModelChain.h"
#include "StereoModelChain.h"
#include "dsp/DriveBank.h"
#include "dsp/Pedalboard.h"
#include <NAM/get_dsp.h>
#include <algorithm>
#include <cmath>
#include <chrono>
#include <cstring>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <limits>
#include <new>
#include <vector>

namespace {
thread_local bool tracking = false;
thread_local int allocations = 0, frees = 0;
int failures = 0;
void check(bool ok, const char* name) {
    if (!ok) { std::cerr << "FAIL: " << name << '\n'; ++failures; }
}
void writeWav(const std::filesystem::path& path, const std::vector<float>& values, int rate, int channels = 1) {
    std::ofstream stream(path, std::ios::binary);
    auto number = [&](std::uint32_t v, int bytes) {
        for (int i = 0; i < bytes; ++i) stream.put(static_cast<char>((v >> (8 * i)) & 255));
    };
    stream.write("RIFF", 4); number(36 + static_cast<std::uint32_t>(values.size() * 4), 4);
    stream.write("WAVEfmt ", 8); number(16, 4); number(3, 2); number(channels, 2);
    number(rate, 4); number(rate * channels * 4, 4); number(channels * 4, 2); number(32, 2);
    stream.write("data", 4); number(static_cast<std::uint32_t>(values.size() * 4), 4);
    for (float value : values) { std::uint32_t bits; std::memcpy(&bits, &value, 4); number(bits, 4); }
}
void settle(porto::ModelChain& chain, bool amp, bool ir) {
    std::array<float, 128> buffer{};
    for (int i = 0; i < 160; ++i) { buffer.fill(0); chain.process(buffer, amp, ir); }
}
void realtimeProcess(porto::ModelChain& chain, std::span<float> samples, bool amp, bool ir) {
    allocations = frees = 0;
    Eigen::internal::set_is_malloc_allowed(false);
    tracking = true;
    chain.process(samples, amp, ir);
    tracking = false;
    Eigen::internal::set_is_malloc_allowed(true);
    check(allocations == 0 && frees == 0, "processing neither allocates nor frees");
}
}
void* operator new(std::size_t size) {
    if (tracking) ++allocations;
    if (auto* p = std::malloc(size == 0 ? 1 : size)) return p;
    throw std::bad_alloc();
}
void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete(void* p) noexcept { if (tracking && p) ++frees; std::free(p); }
void operator delete[](void* p) noexcept { ::operator delete(p); }
void operator delete(void* p, std::size_t) noexcept { ::operator delete(p); }
void operator delete[](void* p, std::size_t) noexcept { ::operator delete(p); }

int main() {
    using porto::ModelChain;
    // A unique temporary directory keeps tests independent of installed hardware/files.
    auto dir = std::filesystem::temp_directory_path() / ("porto-model-tests-" + std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(dir);
    try {
        auto wav = dir / "cabinet.wav";
        for (double rate : {44100.0, 48000.0, 96000.0}) {
            for (int taps : {3, 4096}) {
                std::vector<float> weights(static_cast<std::size_t>(taps), 0);
                weights[0] = 0.5f; weights[1] = -0.25f; weights.back() = 0.125f;
                writeWav(wav, weights, static_cast<int>(rate));
                ModelChain a, b;
                a.setModel(true, ModelChain::load(wav, true));
                b.setModel(true, ModelChain::load(wav, true));
                a.prepare(rate); b.prepare(rate);
                check(a.state(true) == ModelChain::State::ready, "IR prepares at supported rates");
                settle(a, false, true); settle(b, false, true);
                std::vector<float> impulse(8192, 0); impulse[0] = 1;
                auto split = impulse;
                realtimeProcess(a, impulse, false, true);
                std::size_t offset = 0;
                for (std::size_t block : {1, 17, 64, 127, 256, 4096, 8192}) {
                    auto n = std::min(block, split.size() - offset);
                    realtimeProcess(b, std::span<float>(split).subspan(offset, n), false, true);
                    offset += n;
                }
                float error = 0, continuity = 0;
                for (std::size_t i = 0; i < impulse.size(); ++i) {
                    const float expected = i < weights.size() ? weights[i] : 0;
                    error = std::max(error, std::abs(impulse[i] - expected));
                    continuity = std::max(continuity, std::abs(impulse[i] - split[i]));
                }
                check(error < 0.0002f, "direct/FFT IR reproduces causal impulse coefficients without block latency");
                check(continuity < 0.00001f, "IR output independent of host block boundaries");
                settle(a, false, false);
                std::array<float, 128> dry; dry.fill(0.25f);
                realtimeProcess(a, dry, false, false);
                check(std::abs(dry.back() - 0.25f) < 0.00001f, "IR bypass reaches dry after smoothing");
            }
        }
        // Known NAM linear model proves loading changes audible transfer, not just state.
        auto modelPath = dir / "gain.nam";
        { std::ofstream stream(modelPath); stream << R"({"version":"0.5.4","architecture":"Linear","config":{"receptive_field":1,"bias":false},"weights":[2.0],"sample_rate":48000})"; }
        ModelChain gain;
        gain.setModel(false, ModelChain::load(modelPath, false)); gain.prepare(48000);
        settle(gain, true, false);
        std::array<float, 128> signal; signal.fill(0.125f);
        realtimeProcess(gain, signal, true, false);
        check(std::abs(signal.back() - 0.25f) < 0.00001f, "NAM model gain is applied to signal");
        // Both new blocks run in series, with output gain after the models.
        writeWav(wav, {0.5f}, 48000);
        gain.setModel(true, ModelChain::load(wav, true)); gain.prepare(48000);
        settle(gain, true, true); signal.fill(0.125f);
        realtimeProcess(gain, signal, true, true);
        check(std::abs(signal.back() - 0.125f) < 0.00001f, "NAM and cabinet run in series");
        signal.fill(std::numeric_limits<float>::infinity());
        realtimeProcess(gain, signal, true, true);
        for (float sample : signal) check(std::isfinite(sample), "nonfinite model input sanitized");
        signal.fill(32); realtimeProcess(gain, signal, true, true);
        for (float sample : signal) check(std::isfinite(sample), "extreme model input finite");
        // Parallel NAMs must receive the original mono signal, never the other
        // channel's output. A delayed right model also reveals shared histories.
        auto rightPath = dir / "right.nam";
        { std::ofstream stream(rightPath); stream << R"({"version":"0.5.4","architecture":"Linear","config":{"receptive_field":2,"bias":false},"weights":[0.0,-0.5],"sample_rate":48000})"; }
        for (double rate : {8000.0, 44100.0, 48000.0, 96000.0, 384000.0}) {
            // Linear supports resampling: match its training rate here to test
            // routing without changing the known impulse response.
            { std::ofstream stream(modelPath); stream << R"({"version":"0.5.4","architecture":"Linear","config":{"receptive_field":1,"bias":false},"weights":[2.0],"sample_rate":)" << rate << "}"; }
            { std::ofstream stream(rightPath); stream << R"({"version":"0.5.4","architecture":"Linear","config":{"receptive_field":2,"bias":false},"weights":[0.0,-0.5],"sample_rate":)" << rate << "}"; }
            porto::StereoModelChain wholeStereo, splitStereo;
            for (auto* stereo : {&wholeStereo, &splitStereo}) {
                stereo->channel(false).setModel(false, ModelChain::load(modelPath, false));
                stereo->channel(true).setModel(false, ModelChain::load(rightPath, false));
                stereo->prepare(rate);
                for (int warm = 0; warm < 8; ++warm) {
                    settle(stereo->channel(false), true, false);
                    settle(stereo->channel(true), true, false);
                }
            }
            auto process = [&](porto::StereoModelChain& stereo, std::span<float> l,
                               std::span<float> r, bool leftOn = true, bool rightOn = true) {
                allocations = frees = 0;
                Eigen::internal::set_is_malloc_allowed(false); tracking = true;
                stereo.process(l, r, leftOn, rightOn, false);
                tracking = false; Eigen::internal::set_is_malloc_allowed(true);
                check(allocations == 0 && frees == 0, "stereo fanout allocates/frees nothing");
            };
            std::vector<float> left(1027, 0), right(1027, 99);
            left[0] = 0.25f; left[128] = -0.125f;
            auto splitLeft = left, splitRight = right;
            process(wholeStereo, left, right);
            for (std::size_t offset = 0; offset < left.size();) {
                const auto count = std::min<std::size_t>(1 + offset % 137, left.size() - offset);
                process(splitStereo, std::span<float>(splitLeft).subspan(offset, count),
                        std::span<float>(splitRight).subspan(offset, count));
                offset += count;
            }
            for (std::size_t i = 0; i < left.size(); ++i) {
                check(std::abs(left[i] - splitLeft[i]) < 0.00001f &&
                      std::abs(right[i] - splitRight[i]) < 0.00001f,
                      "both stereo channels independent of block boundaries");
                const float original = i == 0 ? 0.25f : i == 128 ? -0.125f : 0;
                const float delayed = i == 1 ? -0.125f : i == 129 ? 0.0625f : 0;
                check(std::abs(left[i] - 2 * original) < 0.0002f,
                      "left NAM gain applied only to left");
                check(std::abs(right[i] - delayed) < 0.0002f,
                      "right NAM has independent transfer and history");
            }
            if (rate == 48000) {
                settle(wholeStereo.channel(false), false, false);
                settle(wholeStereo.channel(true), true, false);
                left.assign(1027, 0.125f);
                process(wholeStereo, left, right, false, true);
                check(std::abs(left.back() - 0.125f) < 0.00001f &&
                      std::abs(right.back() + 0.0625f) < 0.00001f,
                      "left bypass does not bypass right NAM");
                settle(wholeStereo.channel(false), true, false);
                settle(wholeStereo.channel(true), false, false);
                left.assign(1027, 0.125f);
                process(wholeStereo, left, right, true, false);
                check(std::abs(left.back() - 0.25f) < 0.00001f &&
                      std::abs(right.back() - 0.125f) < 0.00001f,
                      "right bypass does not bypass left NAM");
            }
            left.assign(1027, 0); process(wholeStereo, left, right);
            left.assign(1027, 0); process(wholeStereo, left, right);
            check(std::all_of(left.begin(), left.end(), [](float x) { return std::abs(x) < 0.00001f; }) &&
                  std::all_of(right.begin(), right.end(), [](float x) { return std::abs(x) < 0.00001f; }),
                  "silent input stays silent in both linear NAMs");
            left.assign(1027, std::numeric_limits<float>::infinity());
            process(wholeStereo, left, right);
            left.assign(1027, 1.0e20f); process(wholeStereo, left, right);
            check(std::all_of(left.begin(), left.end(), [](float x) { return std::isfinite(x); }) &&
                  std::all_of(right.begin(), right.end(), [](float x) { return std::isfinite(x); }),
                  "extreme and nonfinite stereo inputs remain finite");
            if (rate == 48000) {
                // Same mono cabinet, separate convolution histories after NAM.
                for (bool isRight : {false, true})
                    wholeStereo.channel(isRight).setModel(true, ModelChain::load(wav, true));
                wholeStereo.prepare(rate);
                settle(wholeStereo.channel(false), true, true);
                settle(wholeStereo.channel(true), true, true);
                left.assign(1027, 0.125f);
                allocations = frees = 0;
                Eigen::internal::set_is_malloc_allowed(false); tracking = true;
                wholeStereo.process(left, right, true, true, true);
                tracking = false; Eigen::internal::set_is_malloc_allowed(true);
                check(allocations == 0 && frees == 0, "stereo NAM and cabinet allocate/free nothing");
                check(std::abs(left.back() - 0.125f) < 0.00001f &&
                      std::abs(right.back() + 0.03125f) < 0.00001f,
                      "cabinet preserves different NAM outputs in L/R");
            }
            // With a single model, both outputs use that slot, including its
            // bypass. Exercise either side and irregular host block lengths.
            for (bool onlyRight : {false, true}) {
                porto::StereoModelChain single, splitSingle;
                for (auto* stereo : {&single, &splitSingle}) {
                    stereo->channel(onlyRight).setModel(false, ModelChain::load(onlyRight ? rightPath : modelPath, false));
                    stereo->prepare(rate);
                    for (int warm = 0; warm < 8; ++warm) settle(stereo->channel(onlyRight), true, false);
                }
                left.assign(1027, 0.125f); right.assign(1027, 99);
                splitLeft = left; splitRight = right;
                // The empty slot's bypass must not affect the loaded model.
                process(single, left, right, !onlyRight, onlyRight);
                const float expected = onlyRight ? -0.0625f : 0.25f;
                check(std::abs(left.back() - expected) < 0.0002f && left == right,
                      "single NAM in either slot fills both outputs identically");
                for (std::size_t offset = 0; offset < left.size();) {
                    const auto count = std::min<std::size_t>(1 + offset % 137, left.size() - offset);
                    process(splitSingle, std::span<float>(splitLeft).subspan(offset, count),
                            std::span<float>(splitRight).subspan(offset, count), !onlyRight, onlyRight);
                    offset += count;
                }
                check(left == splitLeft && right == splitRight, "single NAM independent of block boundaries");
                for (int warm = 0; warm < 8; ++warm) settle(single.channel(onlyRight), false, false);
                left.assign(1027, 0.125f);
                process(single, left, right, onlyRight, !onlyRight);
                check(std::abs(left.back() - 0.125f) < 0.00001f && left == right,
                      "single NAM bypass controls both outputs");
                left.assign(1027, std::numeric_limits<float>::infinity()); process(single, left, right);
                left.assign(1027, 1.0e20f); process(single, left, right);
                check(left == right && std::all_of(left.begin(), left.end(), [](float x) { return std::isfinite(x); }),
                      "single NAM sanitizes extreme inputs on both outputs");
                for (int warm = 0; warm < 8; ++warm) settle(single.channel(onlyRight), true, false);
                left.assign(1027, 0); process(single, left, right);
                check(left == right && std::all_of(left.begin(), left.end(), [](float x) { return std::abs(x) < 0.00001f; }),
                      "single linear NAM produces silence on both outputs");
                // A second load switches to independent L/R; removing it
                // restores the original model on both sides after preparation.
                single.channel(!onlyRight).setModel(false, ModelChain::load(onlyRight ? modelPath : rightPath, false));
                single.prepare(rate);
                for (int warm = 0; warm < 8; ++warm) {
                    settle(single.channel(false), true, false); settle(single.channel(true), true, false);
                }
                left.assign(1027, 0.125f); process(single, left, right);
                check(std::abs(left.back() - 0.25f) < 0.0002f && std::abs(right.back() + 0.0625f) < 0.0002f,
                      "loading second model restores independent L/R");
                single.channel(!onlyRight).setModel(false, nullptr); single.prepare(rate);
                for (int warm = 0; warm < 8; ++warm) settle(single.channel(onlyRight), true, false);
                left.assign(1027, 0.125f); process(single, left, right);
                check(left == right && std::abs(left.back() - expected) < 0.0002f,
                      "removing second model restores single NAM in both outputs");
                single.channel(onlyRight).setModel(false, nullptr); single.prepare(rate);
                left.assign(1027, 0.125f); process(single, left, right);
                check(left.back() == 0.125f && left == right, "no models passes mono input to both outputs");
            }
        }
        // Internal amps replace NAM, and internal cabinets replace file IRs.
        {
            porto::StereoModelChain withNAM,withoutNAM;
            { std::ofstream stream(modelPath); stream << R"({"version":"0.5.4","architecture":"Linear","config":{"receptive_field":1,"bias":false},"weights":[2.0],"sample_rate":48000})"; }
            withNAM.channel(false).setModel(false,ModelChain::load(modelPath,false));
            writeWav(wav,{.25f,0,0},48000);
            withNAM.channel(false).setModel(true,ModelChain::load(wav,true));
            withNAM.channel(true).setModel(true,ModelChain::load(wav,true));
            porto::dsp::AmpParameters amp; amp.model=porto::dsp::AmpModel::dumble;
            porto::dsp::CabinetParameters cabinet;
            for (auto* chain:{&withNAM,&withoutNAM}) {
                chain->setInternalAmp(amp,true); chain->setInternalCabinet(cabinet,true); chain->prepare(48000);
            }
            std::array<float,128> a{},b{},ar{},br{};
            bool independent=true;
            allocations=frees=0; Eigen::internal::set_is_malloc_allowed(false); tracking=true;
            for(int block=0;block<200;++block) {
                for(std::size_t i=0;i<a.size();++i)a[i]=b[i]=.1f*std::sin(static_cast<float>(block*128+static_cast<int>(i))*.04f);
                withNAM.process(a,ar,true,true,true); withoutNAM.process(b,br,true,true,true);
                independent &= a==b && ar==br && a==ar;
            }
            // Switch algorithms and sources without preparing or reallocating.
            amp.model=porto::dsp::AmpModel::jcm800; withNAM.setInternalAmp(amp,true);
            cabinet.model=porto::dsp::CabinetModel::british412; withNAM.setInternalCabinet(cabinet,true);
            withNAM.process(a,ar,true,true,true);
            withNAM.setInternalAmp(amp,false); withNAM.setInternalCabinet(cabinet,false);
            tracking=false; Eigen::internal::set_is_malloc_allowed(true);
            check(independent,"internal amp/cab fully replace loaded NAM/IR and provide dual mono without files");
            check(allocations==0 && frees==0,"internal source and model switching allocate/free nothing");
            settle(withNAM.channel(false),true,true);
            a.fill(.1f); withNAM.process(a,ar,true,true,true);
            check(std::abs(a.back()-.05f)<.0002f && a==ar,"disabling internal sources restores original NAM and file IR");
        }
        // Source activation/suspension must not depend on callback block sizes.
        {
            ModelChain whole,split; whole.prepare(48000); split.prepare(48000);
            porto::dsp::AmpParameters amp; amp.model=porto::dsp::AmpModel::dumble;
            porto::dsp::CabinetParameters cabinet; cabinet.model=porto::dsp::CabinetModel::british412;
            bool identical=true;
            for (int phase=0;phase<4;++phase) {
                const bool selected=phase%2!=0;
                std::vector<float> a(phase==2 ? 20000 : 4096),b;
                for(std::size_t i=0;i<a.size();++i)a[i]=.1f*std::sin(static_cast<float>(i)*.04f);
                b=a; allocations=frees=0; tracking=true; Eigen::internal::set_is_malloc_allowed(false);
                whole.setInternalAmp(amp,selected); split.setInternalAmp(amp,selected);
                whole.setInternalCabinet(cabinet,selected); split.setInternalCabinet(cabinet,selected);
                whole.process(a,true,true);
                for(std::size_t offset=0;offset<b.size();offset+=17)split.process(std::span<float>(b).subspan(offset,std::min<std::size_t>(17,b.size()-offset)),true,true);
                tracking=false; Eigen::internal::set_is_malloc_allowed(true);
                identical &= a==b;
                check(allocations==0 && frees==0,"source activation/suspension has no heap activity");
            }
            check(identical,"internal source activation suspension and reactivation independent of block boundaries");
        }
        // Real upstream neural architectures, including A2, must stay finite and allocation-free.
        for (const char* file : {"lstm.nam", "wavenet.nam", "A2.nam"}) {
            ModelChain neural;
            neural.setModel(false, ModelChain::load(std::filesystem::path(PORTO_NAM_EXAMPLES) / file, false));
            neural.prepare(48000);
            check(neural.state(false) == ModelChain::State::ready, "neural architecture prepares");
            float energy = 0, difference = 0;
            for (int block = 0; block < 90; ++block) {
                for (std::size_t i = 0; i < signal.size(); ++i)
                    signal[i] = block == 0 ? 0 : 0.1f * std::sin(static_cast<float>(i + block * 128) * 0.1f);
                auto original = signal;
                const auto count = static_cast<std::size_t>(1 + block % 128);
                realtimeProcess(neural, std::span<float>(signal).first(count), true, false);
                for (std::size_t i = 0; i < count; ++i) {
                    check(std::isfinite(signal[i]), "neural output remains finite");
                    energy += signal[i] * signal[i];
                    difference += std::abs(signal[i] - original[i]);
                }
            }
            check(energy > 0.000001f && difference > 0.0001f, "neural model changes the signal with nonzero output");
            neural.prepare(44100);
            check(neural.state(false) == ModelChain::State::rateMismatch, "non-resampling NAM blocked at mismatched sample rate");
        }
        // IR rate conversion and malformed inputs.
        writeWav(wav, {1, 0, 0, 0}, 48000);
        ModelChain converted; converted.setModel(true, ModelChain::load(wav, true)); converted.prepare(96000);
        check(converted.state(true) == ModelChain::State::ready, "IR resamples to device rate");
        for (const auto& values : {std::vector<float>{}, std::vector<float>{std::numeric_limits<float>::quiet_NaN()}}) {
            writeWav(wav, values, 48000);
            bool rejected = false;
            try { auto ignored = ModelChain::load(wav, true); } catch (...) { rejected = true; }
            check(rejected, "empty/nonfinite IR rejected before callback");
        }
        writeWav(wav, {1, 1}, 48000, 2);
        bool stereoRejected = false;
        try { auto ignored = ModelChain::load(wav, true); } catch (...) { stereoRejected = true; }
        check(stereoRejected, "stereo IR explicitly rejected for dual mono");
        { std::ofstream stream(modelPath); stream << "{broken"; }
        bool badModel = false;
        try { auto ignored = ModelChain::load(modelPath, false); } catch (...) { badModel = true; }
        check(badModel, "malformed NAM rejected");
        { std::ofstream stream(modelPath); stream << R"({"version":"0.5.4","architecture":"LSTM","config":{"input_size":1,"hidden_size":3,"num_layers":1},"weights":[],"sample_rate":48000})"; }
        bool shortWeights = false;
        try { auto ignored = ModelChain::load(modelPath, false); } catch (...) { shortWeights = true; }
        check(shortWeights, "truncated LSTM weights rejected before model construction");
        // All new drive modes and live EQ automation stay allocation-free.
        porto::dsp::DriveBank drives; drives.prepare(48000);
        porto::dsp::ToneEQ tone; tone.prepare(48000);
        for (int m = 0; m < porto::dsp::DriveBank::modelCount; ++m) {
            porto::dsp::DriveParameters p; p.model = static_cast<porto::dsp::DriveModel>(m);
            drives.prepare(48000,p);
            auto next = p;
            next.model = static_cast<porto::dsp::DriveModel>((m+1) % porto::dsp::DriveBank::modelCount);
            drives.setParameters(next); tone.setParameters({12,-12,12});
            signal.fill(0.1f); allocations = frees = 0;
            Eigen::internal::set_is_malloc_allowed(false); tracking = true;
            drives.process(signal); tone.process(signal);
            tracking = false; Eigen::internal::set_is_malloc_allowed(true);
            check(allocations == 0 && frees == 0, "drive switches and EQ processing allocate/free nothing");
        }
        // Split stages preserve the existing pedal transfer exactly.
        porto::dsp::Pedalboard whole, stages;
        whole.prepare(48000); stages.prepare(48000);
        for (int i = 0; i < 4096; ++i) {
            float x = 0.4f * std::sin(static_cast<float>(i) * 0.03f);
            check(whole.processSample(x) == stages.processOutputSample(stages.processPreampSample(x)), "split stages preserve existing DSP");
        }
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; ++failures; }
    std::filesystem::remove_all(dir);
    std::cout << "Model tests: " << failures << " failure(s)\n";
    return failures == 0 ? 0 : 1;
}
