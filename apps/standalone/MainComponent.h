#pragma once

#include "dsp/Pedalboard.h"
#include "dsp/DriveBank.h"
#include "dsp/Ambience.h"
#include "dsp/Modulation.h"
#include "dsp/Experimental.h"
#include "dsp/GraphicEQ.h"
#include "dsp/NoiseGate.h"
#include "dsp/Tuner.h"
#include "control/MidiControl.h"
#include "audio/StereoModelChain.h"
#include "PedalLookAndFeel.h"
#include "SignalModuleButton.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include <thread>

namespace porto {

class AudioSettingsPanel final : public juce::GroupComponent {
public:
    void paint(juce::Graphics& g) override {
        g.setColour(juce::Colour(0xfff0eff4));
        g.fillRoundedRectangle(getLocalBounds().toFloat().reduced(1), 8);
        juce::GroupComponent::paint(g);
    }
};

class MainComponent final : public juce::Component, private juce::AudioIODeviceCallback,
                            private juce::Timer, private juce::MidiInputCallback {
public:
    static constexpr int rigWidth = 1120, rigHeight = 780;
    MainComponent();
    ~MainComponent() override;
    void resized() override;
    void paint(juce::Graphics&) override;

private:
    enum class Module { drive, internalAmp, amp, cabinet, experimental, eq, fx1, fx2, delay, reverb, gate, tuner, midi };
    void selectModule(Module);
    void updateModuleControls();
    void updateModuleSummaries();
    Module selectedModule_ = Module::drive; // UI only; selection never changes DSP.
    std::array<SignalModuleButton, 10> moduleButtons_;
    void startAudio();
    void chooseModel(bool ir, bool right = false);
    void loadModel(const juce::File&, bool ir, bool right);
    void removeModel(bool ir, bool right = false);
    void updateModelLabels();
    void timerCallback() override;
    void audioDeviceAboutToStart(juce::AudioIODevice*) override;
    void audioDeviceStopped() override { audioRunning_.store(false); }
    void audioDeviceIOCallbackWithContext(const float* const*, int, float* const*, int, int,
                                          const juce::AudioIODeviceCallbackContext&) override;
    dsp::Parameters readParameters() const noexcept;
    dsp::DriveParameters readDriveParameters() const noexcept;
    void updateDriveControls();
    dsp::AmbienceParameters readAmbienceParameters() const noexcept;
    void selectAmbienceType(bool delay);
    dsp::GraphicEQParameters readGraphicEQParameters() const noexcept;
    void updateGraphicEQControls();

    dsp::ModulationParameters readFXParameters(std::size_t) const noexcept;
    void selectFXType(std::size_t);
    struct FXSlot {
        dsp::Modulation left, right;
        juce::ComboBox selector;
        juce::TextButton toggle;
        std::array<juce::Slider, 4> knobs;
        std::array<juce::Label, 4> labels;
        std::atomic<int> type{0};
        std::atomic<bool> enabled{false};
        std::array<std::atomic<float>, 4> values{1.f, 0.5f, 0.5f, 0.2f};
        std::array<std::array<double, 4>, 9> settings{{{1, .5, .5, .2}, {.3, .7, .5, .5}, {.5, .7, .5, .2}, {4, .7, 1, .2}, {4, .5, 1, .2}, {1, .6, 1, .2}, {6, .5, 1, .2}, {.7, .6, .6, .2}, {.6, .7, .5, .2}}};
    };
    std::array<FXSlot, 2> fx_;
    dsp::Experimental experimental_;
    dsp::ExperimentalParameters readExperimentalParameters() const noexcept;
    juce::ComboBox experimentalSelector_;
    juce::TextButton experimentalToggle_;
    std::array<juce::Slider, 4> experimentalKnobs_;
    std::array<juce::Label, 4> experimentalLabels_;
    std::array<std::atomic<float>, 4> experimentalValues_{220.f, .5f, 1.f, .5f};
    std::atomic<int> experimentalType_{0};
    std::atomic<bool> experimentalEnabled_{false};
    void configureAmpCabControls();
    dsp::AmpParameters readInternalAmpParameters() const noexcept;
    dsp::CabinetParameters readInternalCabinetParameters(int mode) const noexcept;
    juce::ComboBox internalAmpSelector_, cabinetSelector_;
    juce::TextButton internalAmpToggle_;
    std::array<juce::Slider,6> internalAmpKnobs_;
    std::array<juce::Label,6> internalAmpLabels_;
    std::array<std::atomic<float>,6> internalAmpValues_{4.f,0.f,0.f,0.f,5.f,-6.f};
    std::atomic<int> internalAmpModel_{3}, cabinetSource_{0};
    std::atomic<bool> internalAmpEnabled_{false};
    std::atomic<float> cabinetBrightnessValue_{.5f},cabinetLevelValue_{-3};
    juce::Slider cabinetBrightness_, cabinetLevel_;
    juce::Label cabinetBrightnessLabel_,cabinetLevelLabel_;
    juce::String irFileName_;
    void configurePerformanceTools();
    void updatePerformanceTools();
    void refreshMidiDevices();
    void openMidiDevice();
    void applyMidiCommand(control::MidiCommand);
    void handleIncomingMidiMessage(juce::MidiInput*, const juce::MidiMessage&) override;
    dsp::NoiseGateParameters readGateParameters() const noexcept;
    dsp::NoiseGate gate_;
    std::array<juce::Slider,4> gateKnobs_;
    std::array<juce::Label,4> gateLabels_;
    std::array<std::atomic<float>,4> gateValues_{-55.f,2.f,30.f,120.f};
    juce::TextButton showGate_, showTuner_, showMidi_, gateToggle_;
    juce::Label gateStatus_, tunerNote_, tunerDetail_, tunerDescription_, midiStatus_, midiDescription_, midiBinding_;
    juce::ToggleButton tunerEnable_{"Afinador ativo"}, tunerMute_{"Silenciar ao afinar"};
    juce::Slider tunerReference_;
    juce::Label tunerReferenceLabel_;
    std::atomic<bool> gateEnabled_{false}, tunerEnabled_{false}, tunerMuted_{true}, audioRunning_{false};
    std::atomic<float> gateGain_{1};
    std::atomic<bool> gateOpen_{false};
    dsp::TunerCapture tunerCapture_;
    dsp::PitchDetector pitchDetector_;
    std::atomic<unsigned> tunerGeneration_{0};
    double tunerFrequency_=0, tunerCents_=0;
    juce::ComboBox midiDevice_, midiChannel_, midiMode_, midiTarget_;
    juce::TextButton midiRefresh_, midiLearn_, midiReset_;
    juce::Array<juce::MidiDeviceInfo> midiDevices_;
    std::unique_ptr<juce::MidiInput> midiInput_;
    juce::String midiIdentifier_;
    dsp::SpscQueue<control::MidiEvent,256> midiEvents_;
    std::atomic<bool> midiOverflow_{false};
    control::MidiControl midiControl_;
    bool midiLearning_=false;
    int midiRefreshTicks_=0, tunerIdleTicks_=0;
    PedalLookAndFeel lookAndFeel_;
    juce::AudioDeviceManager deviceManager_;
    juce::AudioDeviceSelectorComponent deviceSelector_;
    AudioSettingsPanel audioPanel_;
    juce::Viewport deviceViewport_;
    dsp::Pedalboard pedalboard_;
    StereoModelChain models_;
    dsp::Pedalboard rightOutput_;
    dsp::Ambience rightAmbience_;
    dsp::GraphicEQ rightGraphicEQ_;
    dsp::DriveBank drives_;
    dsp::Ambience ambience_;
    dsp::GraphicEQ graphicEQ_;
    AudioSettingsPanel eqPanel_;
    juce::TextButton showEQ_, eqToggle_, resetEQ_;
    juce::ComboBox eqModeSelector_;
    juce::Label eqTitle_, eqDescription_;
    std::array<juce::Slider, 31> eqBands_;
    std::array<juce::Label, 31> eqBandLabels_;
    std::array<std::array<std::atomic<float>, 31>, 4> eqGains_{};
    std::atomic<int> eqMode_{0};
    std::atomic<bool> eqEnabled_{false};
    juce::Slider delayTime_, delayFeedback_, delayMix_, reverbDecay_, reverbDamping_, reverbMix_;
    juce::Label delayTimeLabel_, delayFeedbackLabel_, delayMixLabel_, reverbDecayLabel_, reverbDampingLabel_, reverbMixLabel_;
    juce::TextButton delayToggle_, reverbToggle_;
    juce::ComboBox delaySelector_, reverbSelector_;
    juce::Slider delayCharacter_, reverbPreDelay_, reverbDiffusion_;
    juce::Label delayCharacterLabel_, reverbPreDelayLabel_, reverbDiffusionLabel_;
    std::atomic<int> delayType_{0}, reverbType_{0};
    std::atomic<float> delayCharacterValue_{0.5f}, reverbPreDelayValue_{0}, reverbDiffusionValue_{0.5f};
    // UI-only settings per algorithm: time/feedback/mix/character and decay/damping/mix/predelay/diffusion.
    std::array<std::array<double, 4>, 5> delaySettings_{{{350, 0.35, 0.25, 0.5}, {350, 0.35, 0.25, 0.5}, {450, 0.35, 0.25, 0.5}, {350, 0.35, 0.25, 0.5}, {350, 0.35, 0.25, 0.5}}};
    std::array<std::array<double, 5>, 5> reverbSettings_{{{2, 0.5, 0.2, 0, 0.5}, {4, 0.5, 0.2, 25, 0.65}, {2.5, 0.3, 0.2, 10, 0.75}, {1.2, 0.45, 0.2, 5, 0.55}, {7, 0.55, 0.2, 45, 0.8}}};
    std::atomic<float> delayMs_{350}, delayFeedbackValue_{0.35f}, delayMixValue_{0.25f};
    std::atomic<float> reverbDecayValue_{2}, reverbDampingValue_{0.5f}, reverbMixValue_{0.2f};
    std::atomic<bool> delayEnabled_{false}, reverbEnabled_{false};
    juce::Label status_, inputLabel_, outputLabel_;
    juce::Label rightAmpName_, rightAmpStatus_;
    juce::TextButton loadRightAmp_, removeRightAmp_, rightAmpToggle_;
    std::atomic<bool> rightAmpEnabled_{true};
    std::atomic<int> rightAmpState_{0};
    bool hasRightAmp_ = false;
    double rightAmpSampleRate_ = -1;
    juce::Label ampName_, irName_, ampStatus_, irStatus_;
    juce::Slider input_, output_, bass_, mid_, treble_;
    std::array<juce::Slider, 4> driveControls_;
    std::array<juce::Label, 4> driveLabels_;
    juce::Label bassLabel_, midLabel_, trebleLabel_;
    juce::TextButton start_, settings_, closeSettings_, bypass_, ampToggle_, irToggle_;
    juce::TextButton loadAmp_, loadIR_, removeAmp_, removeIR_;
    juce::ToggleButton monitor_{"Ouvir instrumento"};
    juce::ComboBox channel_, driveSelector_, driveModeSelector_;
    juce::TooltipWindow tooltips_{this, 600};
    std::unique_ptr<juce::FileChooser> fileChooser_;
    std::jthread loader_;
    std::atomic<float> inputDb_{0}, outputDb_{-12};
    std::atomic<int> driveModel_{0};
    std::array<std::array<std::atomic<float>, 4>, dsp::DriveBank::modelCount> driveValues_{};
    std::array<std::atomic<int>, dsp::DriveBank::modelCount> driveModes_{};
    std::atomic<float> bassDb_{0}, midDb_{0}, trebleDb_{0};
    std::atomic<float> inputPeak_{0}, outputPeak_{0};
    std::atomic<bool> monitoring_{false}, bypassValue_{false}, ampEnabled_{true}, irEnabled_{false};
    std::atomic<int> inputChannel_{0}, ampState_{0}, irState_{0};
    float meterInput_ = 0, meterOutput_ = 0, monitorMix_ = 0, monitorSmoothing_ = 0.001f;
    bool callbackAttached_ = false, loading_ = false, hasAmp_ = false, hasIR_ = false;
    juce::String deviceInfo_;
    double ampSampleRate_ = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainComponent)
};
} // namespace porto
