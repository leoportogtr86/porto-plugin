#pragma once
#include <array>
#include <span>
#include <vector>

namespace porto::dsp {
enum class DelayType { digital, analog, multiTap, tape, rhythmic };
enum class ReverbType { room, hall, plate, chamber, cathedral };

struct AmbienceParameters {
    float delayMs = 350;       // [20, 2000] ms
    float feedback = 0.35f;    // [0, 0.85]
    float delayMix = 0.25f;    // [0, 1], additive wet level; dry stays at unity
    float decaySeconds = 2;    // [0.2, 10] s, nominal low-frequency T60
    float damping = 0.5f;      // [0, 1], increasing high-frequency absorption
    float reverbMix = 0.2f;    // [0, 1], additive wet level
    bool delayEnabled = false, reverbEnabled = false;
    DelayType delayType = DelayType::digital;
    ReverbType reverbType = ReverbType::room;
    float delayTone = 0.5f;    // [0, 1], analog brightness
    float tapBalance = 0.5f;   // [0, 1], multi-tap intermediate repeat level
    float preDelayMs = 0;      // [0, 200] ms, reverb only
    float diffusion = 0.5f;    // [0, 1], allpass diffusion

};

// Mono delay -> algorithmic reverb. No dry-path latency. All storage and
// decay coefficients are prepared with the audio callback stopped.
class Ambience {
public:
    void prepare(double sampleRate, AmbienceParameters initial = {});
    void setParameters(AmbienceParameters) noexcept;
    [[nodiscard]] float processSample(float) noexcept;
    void process(std::span<float>) noexcept;
private:
    struct Line {
        std::vector<float> data;
        std::size_t position = 0;
        float filtered = 0;
    };
    static float clean(float) noexcept;
    static float smooth(float current, float target, float coefficient) noexcept;
    static float read(const Line&, float samples) noexcept;
    struct DelayVoice {
        Line line;
        // Time, feedback, tone, intermediate tap balance.
        std::array<float, 4> current{}, target{};
    };
    struct ReverbVoice {
        Line preDelay;
        std::array<Line, 4> combs;
        std::array<Line, 4> diffusers;
        std::array<std::array<float, 981>, 4> decayTable{};
        // Damping, predelay, diffusion, comb feedbacks.
        std::array<float, 7> current{}, target{};
    };
    std::array<float, 101> toneTable_{};
    std::array<DelayVoice, 5> delays_;
    std::array<ReverbVoice, 5> reverbs_;
    std::array<float, 5> delayWeights_{}, reverbWeights_{};
    int delayType_ = 0, reverbType_ = 0;
    float delayWet_ = 0, reverbWet_ = 0, delayWetTarget_ = 0, reverbWetTarget_ = 0;
    float smoothing_ = 0.001f;
    double rate_ = 48000, tapePhase_ = 0;
    bool prepared_ = false;
};
} // namespace porto::dsp
