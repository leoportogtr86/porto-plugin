#include "ModelChain.h"
#include <NAM/get_dsp.h>
#include <NAM/nam_file.h>
#include <NAM/wav.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace porto {
namespace {
// Containers/A2 embed complete submodels; inspect their weights as well.
void validateWeights(const nlohmann::json& node) {
    if (node.is_object()) {
        if (node.contains("weights")) {
            const auto& weights = node.at("weights");
            if (!weights.is_array()) throw std::runtime_error("Pesos NAM precisam ser uma lista.");
            for (const auto& weight : weights)
                if (!weight.is_number() || !std::isfinite(weight.get<float>()))
                    throw std::runtime_error("O modelo contém pesos inválidos.");
            if (node.value("architecture", "") == "LSTM") {
                const auto& c = node.at("config");
                const int h = c.at("hidden_size").get<int>(), layers = c.at("num_layers").get<int>();
                const int in = c.at("input_size").get<int>(), out = c.value("out_channels", 1);
                if (h < 1 || h > 1024 || layers < 1 || layers > 16 || in != 1 || out != 1)
                    throw std::runtime_error("Configuração LSTM mono inválida ou não suportada.");
                const auto hidden = static_cast<std::size_t>(h);
                std::size_t expected = hidden + 1;
                for (int i = 0; i < layers; ++i)
                    expected += 4 * hidden * (static_cast<std::size_t>(i == 0 ? in : h) + hidden) + 6 * hidden;
                if (weights.size() != expected)
                    throw std::runtime_error("Quantidade de pesos LSTM incompatível com a configuração.");
            }
        }
        for (const auto& child : node.items()) validateWeights(child.value());
    } else if (node.is_array()) {
        for (const auto& child : node) if (child.is_structured()) validateWeights(child);
    }
}
}
std::unique_ptr<nam::DSP> ModelChain::load(const std::filesystem::path& path, bool ir) {
    if (std::filesystem::file_size(path) > 32 * 1024 * 1024)
        throw std::runtime_error("O arquivo excede o limite de 32 MB.");
    std::unique_ptr<nam::DSP> model;
    if (ir) {
        double rate = 0;
        int channels = 0;
        auto weights = nam::detail::load_wav_ir(path, rate, channels);
        if (channels != 1)
            throw std::runtime_error("Use uma IR WAV mono; o gabinete é aplicado separadamente em L e R.");
        if (rate < 8000 || rate > 192000 || weights.size() > rate)
            throw std::runtime_error("Use uma IR de até 1 segundo, entre 8 e 192 kHz.");
        for (float value : weights)
            if (!std::isfinite(value))
                throw std::runtime_error("A IR contém amostras inválidas.");
        nam::dspData config;
        config.version = "0.5.0";
        config.architecture = "Linear";
        config.config = {{"receptive_field", weights.size()}, {"bias", false}};
        config.metadata = nlohmann::json::object();
        config.weights = std::move(weights);
        config.expected_sample_rate = rate;
        model = nam::get_dsp(config, {.prewarm = false});
    } else {
        auto json = nam::validate_nam_file(path);
        // Validate before creating Eigen matrices or starting the callback.
        validateWeights(json);
        model = nam::get_dsp(json, {.prewarm = false});
    }
    if (!model || model->NumInputChannels() != 1 || model->NumOutputChannels() != 1)
        throw std::runtime_error("O modelo precisa ter uma entrada e uma saída mono.");
    return model;
}

void ModelChain::setModel(bool ir, std::unique_ptr<nam::DSP> model) {
    (ir ? ir_ : amp_) = std::move(model);
    (ir ? irState_ : ampState_) = State::empty;
    (ir ? irMix_ : ampMix_) = 0.0f;
}
ModelChain::State ModelChain::prepareModel(nam::DSP* model, double rate) noexcept {
    if (!model) return State::empty;
    const double expected = model->GetExpectedSampleRate();
    if (expected > 0.0 && std::abs(expected - rate) > 1.0 && !model->SupportsArbitrarySampleRate())
        return State::rateMismatch;
    try {
        model->Reset(rate, blockSize);
        // Exercise every frame count outside the callback. This also warms FFT
        // plans and detects unsupported buffer lengths before enabling the model.
        dry_.fill(0.0f);
        float* input = dry_.data();
        float* output = wet_.data();
        for (int n = 1; n <= blockSize; ++n) model->process(&input, &output, n);
        return State::ready;
    } catch (...) {
        return State::prepareFailed;
    }
}
void ModelChain::prepare(double rate) noexcept {
    if (!std::isfinite(rate) || rate < 8000 || rate > 384000) rate = 48000;
    smoothing_ = static_cast<float>(1.0 - std::exp(-1.0 / (0.020 * rate)));
    eq_.prepare(rate);
    internalAmp_.prepare(rate,internalParameters_); cabinet_.prepare(rate,cabinetParameters_);
    sourceMix_=internalSelected_ ? 1.f : 0.f; cabinetSourceMix_=cabinetSelected_ ? 1.f : 0.f;
    ampState_ = prepareModel(amp_.get(), rate);
    irState_ = prepareModel(ir_.get(), rate);
    ampMix_ = irMix_ = 0.0f;
}
void ModelChain::processModel(nam::DSP* model, State state, std::span<float> samples,
                            bool enabled, float& mix) noexcept {
    if (state != State::ready) return;
    const float target = enabled ? 1.0f : 0.0f;
    for (std::size_t offset = 0; offset < samples.size(); offset += blockSize) {
        const int count = static_cast<int>(std::min<std::size_t>(blockSize, samples.size() - offset));
        for (int i = 0; i < count; ++i) {
            float value = samples[offset + static_cast<std::size_t>(i)];
            dry_[static_cast<std::size_t>(i)] = std::isfinite(value) ? std::clamp(value, -32.0f, 32.0f) : 0.0f;
        }
        float* input = dry_.data();
        float* output = wet_.data();
        model->process(&input, &output, count);
        for (int i = 0; i < count; ++i) {
            const auto index = static_cast<std::size_t>(i);
            mix += smoothing_ * (target - mix);
            const float wet = std::isfinite(wet_[index]) ? std::clamp(wet_[index], -32.0f, 32.0f) : 0.0f;
            samples[offset + index] = dry_[index] + mix * (wet - dry_[index]);
        }
    }
}
void ModelChain::process(std::span<float> samples, bool ampEnabled, bool irEnabled) noexcept {
    auto smooth=[this](float current,float target) { return std::abs(current-target)<1e-6f ? target : current+smoothing_*(target-current); };
    for (std::size_t offset=0;offset<samples.size();offset+=blockSize) {
        auto block=samples.subspan(offset,std::min<std::size_t>(blockSize,samples.size()-offset));
        for (std::size_t i=0;i<block.size();++i) internalBuffer_[i]=block[i];
        processModel(amp_.get(),ampState_,block,ampEnabled,ampMix_);
        // NAM-only tone controls are neutral when the internal amp supplies its own EQ.
        eq_.setParameters(ampEnabled && !internalSelected_ ? tone_ : dsp::ToneParameters{});
        eq_.process(block);
        for (std::size_t i=0;i<block.size();++i) {
            sourceMix_=smooth(sourceMix_,internalSelected_ ? 1.f : 0.f);
            if (internalSelected_ || sourceMix_>0) {
                const auto generated=internalAmp_.processSample(internalBuffer_[i]);
                block[i]=sourceMix_>=1 ? generated : block[i]+sourceMix_*(generated-block[i]);
            }
            cabinetSourceMix_=smooth(cabinetSourceMix_,cabinetSelected_ ? 1.f : 0.f);
            cabinetWeights_[i]=cabinetSourceMix_;
            if (cabinetSelected_ || cabinetSourceMix_>0) internalBuffer_[i]=cabinet_.processSample(block[i],irEnabled);
        }
        processModel(ir_.get(),irState_,block,irEnabled,irMix_);
        for (std::size_t i=0;i<block.size();++i) {
            const float amount=cabinetWeights_[i];
            if (amount>0) block[i]=amount>=1 ? internalBuffer_[i] : block[i]+amount*(internalBuffer_[i]-block[i]);
        }
    }
}
} // namespace porto
