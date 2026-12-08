#include "MainComponent.h"
#include <algorithm>
#include <cmath>

namespace porto {
namespace {
juce::String utf8(const char* value) { return juce::String::fromUTF8(value); }
const juce::Colour foreground(0xff302b40), muted(0xff696378), accent(0xff655091);
}
static_assert(std::atomic<float>::is_always_lock_free);
static_assert(std::atomic<bool>::is_always_lock_free);
static_assert(std::atomic<int>::is_always_lock_free);

MainComponent::MainComponent()
    : deviceSelector_(deviceManager_, 1, 2, 0, 2, false, false, false, false) {
    setLookAndFeel(&lookAndFeel_);
    setOpaque(true);
    auto configure = [this](juce::Slider& slider, juce::Label& label, const char* name,
                           double low, double high, double value, std::atomic<float>& target) {
        label.setText(utf8(name), juce::dontSendNotification);
        label.setJustificationType(juce::Justification::centred);
        label.setFont(juce::Font(juce::FontOptions(14.0f, juce::Font::bold)));
        label.setColour(juce::Label::textColourId, muted);
        slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 86, 21);
        slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        slider.setColour(juce::Slider::textBoxTextColourId, theme::ink);
        slider.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        slider.setRange(low, high, 0.01);
        slider.setDoubleClickReturnValue(true, value);
        slider.setNumDecimalPlacesToDisplay(1);
        slider.setValue(value, juce::dontSendNotification);
        slider.setTitle(utf8(name));
        slider.onValueChange = [&slider, &target] {
            target.store(static_cast<float>(slider.getValue()), std::memory_order_relaxed);
        };
        addAndMakeVisible(label); addAndMakeVisible(slider);
    };
    constexpr std::array<const char*, 9> fxNames{"Chorus", "Flanger", "Phaser", "Tremolo", "Vibrato", "Auto-wah", "Boost", "Chorus Ensemble", "Chorus Deep"};
    for (std::size_t slot = 0; slot < fx_.size(); ++slot) {
        auto& fx = fx_[slot];
        for (std::size_t i = 0; i < fxNames.size(); ++i) fx.selector.addItem(fxNames[i], static_cast<int>(i) + 1);
        fx.selector.setSelectedId(1, juce::dontSendNotification);
        fx.selector.setTitle("Tipo de FX " + juce::String(static_cast<int>(slot) + 1));
        fx.selector.onChange = [this, slot] { selectFXType(slot); };
        addAndMakeVisible(fx.selector);
        constexpr std::array<const char*, 4> labels{"VELOCIDADE", "PROFUNDIDADE", "MIX", "FEEDBACK"};
        for (std::size_t i = 0; i < fx.knobs.size(); ++i) {
            configure(fx.knobs[i], fx.labels[i], labels[i], i == 0 ? 0.1 : 0, i == 0 ? 10 : i == 3 ? 0.85 : 1,
                      fx.values[i].load(), fx.values[i]);
            fx.knobs[i].setNumDecimalPlacesToDisplay(2);
        }
        fx.knobs[0].setTextValueSuffix(" Hz");
        fx.knobs[1].setTooltip(utf8("Intensidade da modulação; no Auto-wah também controla a sensibilidade ao ataque."));
        fx.knobs[2].setTooltip(utf8("Mistura seco/efeito. Em Vibrato, Mix 1 remove o sinal seco."));
        fx.toggle.setComponentID("footswitch");
        fx.toggle.setTitle("Ativar ou desativar FX " + juce::String(static_cast<int>(slot) + 1));
        fx.toggle.setClickingTogglesState(true);
        fx.toggle.onClick = [this, slot] {
            fx_[slot].enabled.store(fx_[slot].toggle.getToggleState(), std::memory_order_relaxed);
            updateModuleSummaries(); repaint();
        };
        addAndMakeVisible(fx.toggle);
    }
    constexpr std::array<const char*, 4> experimentalNames{"Synth", "Ring Mod", "Bitcrusher", "Wavefolder"};
    constexpr std::array<const char*, 4> experimentalLabels{"FREQUÊNCIA", "CARÁTER", "MIX", "NÍVEL"};
    for (std::size_t i = 0; i < experimentalNames.size(); ++i) {
        experimentalSelector_.addItem(experimentalNames[i], static_cast<int>(i) + 1);
        configure(experimentalKnobs_[i], experimentalLabels_[i], experimentalLabels[i], i == 0 ? 20 : 0,
                  i == 0 ? 2000 : 1, experimentalValues_[i].load(), experimentalValues_[i]);
        experimentalKnobs_[i].setNumDecimalPlacesToDisplay(i == 0 ? 1 : 2);
    }
    experimentalKnobs_[0].setTextValueSuffix(" Hz");
    experimentalKnobs_[0].setTooltip(utf8("Frequência fixa do oscilador/portadora/clock; não acompanha a nota da guitarra."));
    experimentalKnobs_[1].setTooltip(utf8("Synth: seno → serra; Ring Mod: intensidade; Bitcrusher: menos bits; Wavefolder: dobras."));
    experimentalSelector_.setSelectedId(1, juce::dontSendNotification);
    experimentalSelector_.setTitle("Algoritmo experimental");
    experimentalSelector_.onChange = [this] {
        experimentalType_.store(experimentalSelector_.getSelectedId() - 1, std::memory_order_relaxed);
        updateModuleSummaries(); repaint();
    };
    experimentalToggle_.setComponentID("footswitch");
    experimentalToggle_.setTitle("Ativar ou desativar bloco experimental");
    experimentalToggle_.setClickingTogglesState(true);
    experimentalToggle_.onClick = [this] {
        experimentalEnabled_.store(experimentalToggle_.getToggleState(), std::memory_order_relaxed);
        updateModelLabels(); updateModuleSummaries(); repaint();
    };
    addAndMakeVisible(experimentalSelector_); addAndMakeVisible(experimentalToggle_);
    configure(input_, inputLabel_, "ENTRADA", -60, 24, 0, inputDb_);
    configure(output_, outputLabel_, "SAÍDA", -60, 0, -12, outputDb_);
    configure(bass_, bassLabel_, "GRAVES", -12, 12, 0, bassDb_);
    configure(mid_, midLabel_, "MÉDIOS", -12, 12, 0, midDb_);
    configure(treble_, trebleLabel_, "AGUDOS", -12, 12, 0, trebleDb_);
    configure(delayTime_, delayTimeLabel_, "TEMPO", 20, 2000, 350, delayMs_);
    configure(delayFeedback_, delayFeedbackLabel_, "FEEDBACK", 0, 0.85, 0.35, delayFeedbackValue_);
    configure(delayMix_, delayMixLabel_, "MIX", 0, 1, 0.25, delayMixValue_);
    configure(reverbDecay_, reverbDecayLabel_, "DECAIMENTO", 0.2, 10, 2, reverbDecayValue_);
    configure(reverbDamping_, reverbDampingLabel_, "ABAFAMENTO", 0, 1, 0.5, reverbDampingValue_);
    configure(reverbMix_, reverbMixLabel_, "MIX", 0, 1, 0.2, reverbMixValue_);
    configure(delayCharacter_, delayCharacterLabel_, "COR", 0, 1, 0.5, delayCharacterValue_);
    configure(reverbPreDelay_, reverbPreDelayLabel_, "PRÉ-DELAY", 0, 200, 0, reverbPreDelayValue_);
    configure(reverbDiffusion_, reverbDiffusionLabel_, "DIFUSÃO", 0, 1, 0.5, reverbDiffusionValue_);
    reverbPreDelay_.setTextValueSuffix(" ms");
    reverbDiffusion_.setNumDecimalPlacesToDisplay(2);
    delayCharacter_.setNumDecimalPlacesToDisplay(2);
    reverbPreDelay_.setTooltip(utf8("0–200 ms antes das primeiras reflexões; preserva o ataque direto"));
    reverbDiffusion_.setTooltip(utf8("0–1 · distribuição temporal das reflexões pelos difusores"));
    delaySelector_.addItem("Digital", 1); delaySelector_.addItem(utf8("Analógico"), 2); delaySelector_.addItem("Multi-tap", 3);
    delaySelector_.addItem("Fita", 4); delaySelector_.addItem(utf8("Rítmico"), 5);
    reverbSelector_.addItem("Room", 1); reverbSelector_.addItem("Hall", 2); reverbSelector_.addItem("Plate", 3);
    reverbSelector_.addItem("Chamber", 4); reverbSelector_.addItem("Cathedral", 5);
    delaySelector_.setTitle("Tipo de delay"); reverbSelector_.setTitle("Tipo de reverb");
    delaySelector_.setSelectedId(1, juce::dontSendNotification); reverbSelector_.setSelectedId(1, juce::dontSendNotification);
    delaySelector_.onChange = [this] { selectAmbienceType(true); };
    reverbSelector_.onChange = [this] { selectAmbienceType(false); };
    addAndMakeVisible(delaySelector_); addAndMakeVisible(reverbSelector_);
    delayCharacter_.setVisible(false); delayCharacterLabel_.setVisible(false);
    for (auto* knob : {&delayTime_, &delayFeedback_, &delayMix_, &delayCharacter_,
                       &reverbDecay_, &reverbDamping_, &reverbMix_, &reverbPreDelay_, &reverbDiffusion_})
        knob->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 72, 18);
    for (auto* label : {&delayTimeLabel_, &delayFeedbackLabel_, &delayMixLabel_, &delayCharacterLabel_,
                        &reverbDecayLabel_, &reverbDampingLabel_, &reverbMixLabel_, &reverbPreDelayLabel_, &reverbDiffusionLabel_}) {
        label->setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
        label->setBorderSize(juce::BorderSize<int>(0));
        label->setColour(juce::Label::textColourId, foreground);
    }
    delayTime_.setTextValueSuffix(" ms"); reverbDecay_.setTextValueSuffix(" s");
    for (auto* knob : {&delayFeedback_, &delayMix_, &reverbDamping_, &reverbMix_})
        knob->setNumDecimalPlacesToDisplay(2);
    delayTime_.setTooltip(utf8("20–2000 ms · mudanças suaves com variação de afinação das repetições"));
    delayFeedback_.setTooltip(utf8("Realimentação de 0 a 0,85"));
    reverbDecay_.setTooltip(utf8("Decaimento nominal nas baixas frequências: 0,2–10 s"));
    reverbDamping_.setTooltip(utf8("0–1 · valores maiores absorvem mais agudos"));
    for (auto* knob : {&delayMix_, &reverbMix_})
        knob->setTooltip(utf8("Nível do efeito de 0 a 1; sinal direto preservado. Bypass silencia a cauda suavemente."));
    for (auto* eq : {&bass_, &mid_, &treble_}) {
        eq->setRange(-12, 12, 0.1); eq->setTextValueSuffix(" dB");
    }
    bass_.setTooltip(utf8("Graves · shelf 120 Hz · duplo clique: 0 dB"));
    mid_.setTooltip(utf8("Médios · 750 Hz, Q 0,7 · duplo clique: 0 dB"));
    treble_.setTooltip(utf8("Agudos · shelf 4 kHz · duplo clique: 0 dB"));
    input_.setTextValueSuffix(" dB"); output_.setTextValueSuffix(" dB");
    input_.setTooltip(utf8("Ganho de entrada · duplo clique: 0 dB"));
    output_.setTooltip(utf8("Ganho final, após NAM, IR, delay e reverb · duplo clique: −12 dB"));
    for (int m = 0; m < dsp::DriveBank::modelCount; ++m) {
        for (auto& value : driveValues_[static_cast<std::size_t>(m)]) value.store(0.5f);
        driveModes_[static_cast<std::size_t>(m)].store(0);
        driveSelector_.addItem(utf8(dsp::DriveBank::info(static_cast<dsp::DriveModel>(m)).name), m + 1);
    }
    for (std::size_t i = 0; i < driveControls_.size(); ++i) {
        auto& knob = driveControls_[i];
        knob.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        knob.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 54, 19);
        knob.setRange(0, 10, 0.01); knob.setNumDecimalPlacesToDisplay(1);
        knob.setDoubleClickReturnValue(true, 5);
        knob.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        knob.setColour(juce::Slider::textBoxTextColourId, theme::ink);
        knob.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        knob.onValueChange = [this, i] {
            const auto m = static_cast<std::size_t>(driveSelector_.getSelectedId() - 1);
            driveValues_[m][i].store(static_cast<float>(driveControls_[i].getValue() * 0.1), std::memory_order_relaxed);
        };
        driveLabels_[i].setJustificationType(juce::Justification::centred);
        driveLabels_[i].setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)));
        driveLabels_[i].setColour(juce::Label::textColourId, foreground);
        addAndMakeVisible(knob); addAndMakeVisible(driveLabels_[i]);
    }
    driveSelector_.setSelectedId(1, juce::dontSendNotification);
    driveSelector_.onChange = [this] { updateDriveControls(); };
    driveModeSelector_.onChange = [this] {
        const auto m = static_cast<std::size_t>(driveSelector_.getSelectedId() - 1);
        driveModes_[m].store(driveModeSelector_.getSelectedId() - 1, std::memory_order_relaxed);
    };
    addAndMakeVisible(driveSelector_); addAndMakeVisible(driveModeSelector_);
    updateDriveControls();
    auto button = [this](juce::TextButton& b, const char* title, const char* id) {
        b.setButtonText(utf8(title)); b.setComponentID(id); addAndMakeVisible(b);
        if (juce::String(id) == "secondary" || juce::String(id) == "power")
            b.setColour(juce::TextButton::textColourOffId, foreground);
    };
    button(start_, "Iniciar áudio", "primary");
    button(settings_, "Configurar áudio", "secondary");
    button(loadRightAmp_, "Carregar NAM R", "primary");
    button(removeRightAmp_, "Remover", "secondary");
    button(rightAmpToggle_, "Ativo", "power");
    rightAmpToggle_.setClickingTogglesState(true);
    rightAmpToggle_.setToggleState(true, juce::dontSendNotification);
    rightAmpToggle_.onClick = [this] { rightAmpEnabled_.store(rightAmpToggle_.getToggleState()); repaint(); };
    loadRightAmp_.onClick = [this] { chooseModel(false, true); };
    removeRightAmp_.onClick = [this] { removeModel(false, true); };
    button(loadAmp_, "Carregar NAM L", "primary"); button(loadIR_, "Carregar .wav", "primary");
    button(removeAmp_, "Remover", "secondary"); button(removeIR_, "Remover", "secondary");
    button(ampToggle_, "Ativo", "power"); button(irToggle_, "Ativo", "power");
    button(delayToggle_, "", "footswitch"); button(reverbToggle_, "", "footswitch");
    delayToggle_.setTitle("Ativar ou desativar delay"); reverbToggle_.setTitle("Ativar ou desativar reverb");
    delayToggle_.setTooltip(utf8("Alterna o delay; a luz e o texto indicam Ativo ou Bypass."));
    reverbToggle_.setTooltip(utf8("Alterna o reverb; a luz e o texto indicam Ativo ou Bypass."));
    delayToggle_.setClickingTogglesState(true); reverbToggle_.setClickingTogglesState(true);
    delayToggle_.onClick = [this] {
        delayEnabled_.store(delayToggle_.getToggleState());
        repaint();
    };
    reverbToggle_.onClick = [this] {
        reverbEnabled_.store(reverbToggle_.getToggleState());
        repaint();
    };
    button(showEQ_, "Equalizador", "secondary");
    showEQ_.onClick = [this] {
        selectModule(Module::eq);
    };
    eqPanel_.setText("");
    eqPanel_.setColour(juce::GroupComponent::outlineColourId, juce::Colours::transparentBlack);
    eqTitle_.setText("Equalizador", juce::dontSendNotification);
    eqTitle_.setFont(juce::Font(juce::FontOptions(24.0f, juce::Font::bold)));
    eqTitle_.setColour(juce::Label::textColourId, foreground);
    eqToggle_.setButtonText("Bypass"); eqToggle_.setComponentID("power");
    eqToggle_.setClickingTogglesState(true);
    eqToggle_.onClick = [this] {
        eqEnabled_.store(eqToggle_.getToggleState());
        eqToggle_.setButtonText(eqToggle_.getToggleState() ? "Ativo" : "Bypass"); repaint();
    };
    eqToggle_.setColour(juce::TextButton::textColourOffId, foreground);
    resetEQ_.setColour(juce::TextButton::textColourOffId, foreground);
    resetEQ_.setButtonText("Zerar bandas"); resetEQ_.setComponentID("secondary");
    resetEQ_.onClick = [this] {
        const auto mode = static_cast<std::size_t>(eqModeSelector_.getSelectedId() - 1);
        for (auto& gain : eqGains_[mode]) gain.store(0, std::memory_order_relaxed);
        updateGraphicEQControls();
    };
    eqModeSelector_.addItem(utf8("Básico · 3 bandas"), 1);
    eqModeSelector_.addItem(utf8("7 bandas"), 2);
    eqModeSelector_.addItem(utf8("15 bandas · 2/3 de oitava"), 3);
    eqModeSelector_.addItem(utf8("31 bandas · 1/3 de oitava"), 4);
    eqModeSelector_.setSelectedId(1, juce::dontSendNotification);
    eqModeSelector_.onChange = [this] { updateGraphicEQControls(); };
    for (auto* control : std::array<juce::Component*, 5>{&eqTitle_, &eqToggle_, &resetEQ_, &eqModeSelector_, &eqDescription_})
        eqPanel_.addAndMakeVisible(control);
    eqDescription_.setText(utf8("±12 dB por banda · duplo clique: 0 dB · ajustes preservados por modo nesta sessão"), juce::dontSendNotification);
    eqDescription_.setColour(juce::Label::textColourId, muted);
    eqDescription_.setFont(juce::Font(juce::FontOptions(15.0f)));
    for (std::size_t i = 0; i < eqBands_.size(); ++i) {
        auto& slider = eqBands_[i];
        slider.setSliderStyle(juce::Slider::LinearVertical);
        slider.setColour(juce::Slider::thumbColourId, accent);
        slider.setColour(juce::Slider::trackColourId, muted);
        slider.setColour(juce::Slider::backgroundColourId, juce::Colour(0xffc7c3d2));
        slider.setTextBoxStyle(juce::Slider::TextBoxAbove, false, 31, 20);
        slider.setRange(-12, 12, 0.1); slider.setNumDecimalPlacesToDisplay(1);
        slider.setDoubleClickReturnValue(true, 0);
        slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        slider.setColour(juce::Slider::textBoxTextColourId, theme::ink);
        slider.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        slider.onValueChange = [this, i] {
            const auto mode = static_cast<std::size_t>(eqModeSelector_.getSelectedId() - 1);
            eqGains_[mode][i].store(static_cast<float>(eqBands_[i].getValue()), std::memory_order_relaxed);
        };
        eqBandLabels_[i].setFont(juce::Font(juce::FontOptions(12.0f)));
        eqBandLabels_[i].setBorderSize(juce::BorderSize<int>(0));
        eqBandLabels_[i].setColour(juce::Label::textColourId, muted);
        eqBandLabels_[i].setJustificationType(juce::Justification::centred);
        eqPanel_.addAndMakeVisible(slider); eqPanel_.addAndMakeVisible(eqBandLabels_[i]);
    }
    addChildComponent(eqPanel_); eqPanel_.sendLookAndFeelChange(); updateGraphicEQControls();
    button(bypass_, "", "footswitch");
    bypass_.setClickingTogglesState(true);
    bypass_.setTitle("Bypass do overdrive");
    bypass_.setTooltip("Alterna o overdrive. Os ganhos e demais efeitos continuam ativos.");
    ampToggle_.setClickingTogglesState(true); irToggle_.setClickingTogglesState(true);
    ampToggle_.setToggleState(true, juce::dontSendNotification);
    monitor_.onClick = [this] { monitoring_.store(monitor_.getToggleState()); repaint(); };
    bypass_.onClick = [this] { bypassValue_.store(bypass_.getToggleState()); repaint(); };
    ampToggle_.onClick = [this] { ampEnabled_.store(ampToggle_.getToggleState()); repaint(); };
    irToggle_.onClick = [this] { irEnabled_.store(irToggle_.getToggleState()); repaint(); };
    loadAmp_.onClick = [this] { chooseModel(false); }; loadIR_.onClick = [this] { chooseModel(true); };
    removeAmp_.onClick = [this] { removeModel(false); }; removeIR_.onClick = [this] { removeModel(true); };
    start_.onClick = [this] { startAudio(); };
    settings_.onClick = [this] { audioPanel_.setVisible(!audioPanel_.isVisible()); audioPanel_.toFront(false); };
    closeSettings_.setButtonText("Fechar");
    closeSettings_.setComponentID("secondary");
    closeSettings_.setColour(juce::TextButton::textColourOffId, foreground);
    closeSettings_.onClick = [this] { audioPanel_.setVisible(false); };
    audioPanel_.setText(utf8("  INTERFACE DE ÁUDIO  "));
    audioPanel_.setColour(juce::GroupComponent::outlineColourId, juce::Colour(0xffc7c3d2));
    // O painel pinta um fundo próprio acima dos módulos ao abrir ajustes.
    deviceViewport_.setViewedComponent(&deviceSelector_, false);
    deviceViewport_.setScrollBarsShown(true, false);
    audioPanel_.addAndMakeVisible(deviceViewport_);
    audioPanel_.addAndMakeVisible(channel_);
    audioPanel_.addAndMakeVisible(closeSettings_);
    channel_.addItem("Entrada ativa 1", 1); channel_.addItem("Entrada ativa 2", 2); channel_.setSelectedId(1);
    channel_.onChange = [this] { inputChannel_.store(channel_.getSelectedId() - 1, std::memory_order_relaxed); };
    for (auto* label : {&ampName_, &irName_, &ampStatus_, &irStatus_, &rightAmpName_, &rightAmpStatus_, &status_}) {
        label->setFont(juce::Font(juce::FontOptions(16.0f)));
        label->setColour(juce::Label::textColourId, muted);
        addAndMakeVisible(label);
    }
    ampName_.setColour(juce::Label::textColourId, foreground);
    irName_.setColour(juce::Label::textColourId, foreground);
    status_.setText(utf8("Configure sua interface, inicie o áudio e ative Ouvir instrumento."), juce::dontSendNotification);
    addAndMakeVisible(monitor_);
    addChildComponent(audioPanel_);
    deviceInfo_ = utf8("ÁUDIO PARADO");
    updateModelLabels();
    configurePerformanceTools();
    configureAmpCabControls();
    constexpr std::array<const char*, 10> names{"Drive", "Amp interno", "NAM L / R", "Gabinete", "Experimental", "Equalizador", "FX 1", "FX 2", "Delay", "Reverb"};
    constexpr std::array<juce::uint32, 10> colours{0xff47956c, 0xffb37532, 0xff7a60b0, 0xff4d85bb, 0xffbd6454, 0xffb59a2e, 0xffb5638f, 0xff6679bb, 0xff369d97, 0xff966bb3};
    for (std::size_t i = 0; i < moduleButtons_.size(); ++i) {
        auto& module = moduleButtons_[i];
        module.configure(utf8(names[i]), juce::Colour(colours[i]), static_cast<int>(i) + 1);
        module.onClick = [this, i] { selectModule(static_cast<Module>(i)); };
        addAndMakeVisible(module);
    }
    updateModuleSummaries();
    updateModuleControls();
    setSize(rigWidth, rigHeight);
    startTimerHz(20);
}

MainComponent::~MainComponent() {
    stopTimer();
    if (midiInput_) midiInput_->stop();
    midiInput_.reset();
    if (loader_.joinable()) loader_.join();
    deviceManager_.removeAudioCallback(this);
    deviceManager_.closeAudioDevice();
    deviceViewport_.setViewedComponent(nullptr);
    setLookAndFeel(nullptr);
}

void MainComponent::chooseModel(bool ir, bool right) {
    if (loading_) return;
    fileChooser_ = std::make_unique<juce::FileChooser>(utf8(ir ? "Escolher IR WAV mono" : "Escolher modelo NAM / A2"),
                                                     juce::File{}, ir ? "*.wav" : "*.nam");
    fileChooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe = juce::Component::SafePointer<MainComponent>(this), ir, right](const juce::FileChooser& chooser) {
            if (safe != nullptr && chooser.getResult().existsAsFile()) safe->loadModel(chooser.getResult(), ir, right);
        });
}

void MainComponent::loadModel(const juce::File& file, bool ir, bool right) {
    if (loading_) return;
    loading_ = true;
    const bool resume = callbackAttached_;
    if (resume) { deviceManager_.removeAudioCallback(this); callbackAttached_ = false; }
    monitoring_.store(false); monitor_.setToggleState(false, juce::dontSendNotification);
    deviceSelector_.setEnabled(false); start_.setEnabled(false); monitor_.setEnabled(false);
    updateModelLabels();
    status_.setText(utf8("Carregando arquivo. O monitoramento foi desligado."), juce::dontSendNotification);
    const auto path = std::filesystem::path(file.getFullPathName().toStdString());
    const auto name = file.getFileName();
    struct Result { std::unique_ptr<nam::DSP> model, rightIR; juce::String error; double rate = -1; };
    auto result = std::make_shared<Result>();
    if (loader_.joinable()) loader_.join();
    loader_ = std::jthread([safe = juce::Component::SafePointer<MainComponent>(this), result, path, name, ir, right, resume] {
        try {
            result->model = ModelChain::load(path, ir);
            if (ir) result->rightIR = ModelChain::load(path, true);
            result->rate = result->model->GetExpectedSampleRate();
        }
        catch (const std::exception& e) { result->error = juce::String::fromUTF8(e.what()); }
        juce::MessageManager::callAsync([safe, result, name, ir, right, resume] {
            if (safe == nullptr) return;
            if (result->model && result->error.isEmpty()) {
                if (!ir) (right ? safe->rightAmpSampleRate_ : safe->ampSampleRate_) = result->rate;
                safe->models_.channel(right).setModel(ir, std::move(result->model));
                if (ir) safe->models_.channel(true).setModel(true, std::move(result->rightIR));
                (ir ? safe->hasIR_ : right ? safe->hasRightAmp_ : safe->hasAmp_) = true;
                if (ir) safe->irFileName_=name;
                (ir ? safe->irName_ : right ? safe->rightAmpName_ : safe->ampName_).setText(name, juce::dontSendNotification);
                (ir ? safe->irName_ : right ? safe->rightAmpName_ : safe->ampName_).setTooltip(name);
                (ir ? safe->irToggle_ : right ? safe->rightAmpToggle_ : safe->ampToggle_).setToggleState(true, juce::dontSendNotification);
                (ir ? safe->irEnabled_ : right ? safe->rightAmpEnabled_ : safe->ampEnabled_).store(true);
                safe->status_.setText(utf8("Arquivo carregado. Ative Ouvir instrumento para escutar."), juce::dontSendNotification);
            } else {
                safe->status_.setText(utf8("Não foi possível carregar: ") + result->error, juce::dontSendNotification);
            }
            safe->loading_ = false;
            safe->deviceSelector_.setEnabled(true); safe->monitor_.setEnabled(true);
            if (resume) { safe->deviceManager_.addAudioCallback(safe.getComponent()); safe->callbackAttached_ = true; }
            safe->start_.setEnabled(!safe->callbackAttached_);
            safe->updateModelLabels(); safe->repaint();
        });
    });
}

void MainComponent::removeModel(bool ir, bool right) {
    if (loading_) return;
    const bool resume = callbackAttached_;
    if (resume) { deviceManager_.removeAudioCallback(this); callbackAttached_ = false; }
    monitoring_.store(false); monitor_.setToggleState(false, juce::dontSendNotification);
    models_.channel(right).setModel(ir, nullptr);
    if (ir) models_.channel(true).setModel(true, nullptr);
    (ir ? hasIR_ : right ? hasRightAmp_ : hasAmp_) = false;
    (ir ? irState_ : right ? rightAmpState_ : ampState_).store(0);
    if (ir) { irEnabled_.store(false); irToggle_.setToggleState(false, juce::dontSendNotification); }
    if (resume) { deviceManager_.addAudioCallback(this); callbackAttached_ = true; }
    status_.setText(utf8("Bloco removido. Ative Ouvir instrumento para escutar."), juce::dontSendNotification);
    updateModelLabels(); updateModuleSummaries(); repaint();
}

void MainComponent::updateModelLabels() {
    auto update = [&](bool ir, bool right = false) {
        const bool loaded = ir ? hasIR_ : right ? hasRightAmp_ : hasAmp_;
        auto& name = ir ? irName_ : right ? rightAmpName_ : ampName_;
        auto& status = ir ? irStatus_ : right ? rightAmpStatus_ : ampStatus_;
        auto& toggle = ir ? irToggle_ : right ? rightAmpToggle_ : ampToggle_;
        const bool inherited = !ir && !loaded && (right ? hasAmp_ : hasRightAmp_);
        if (!loaded) {
            name.setText(utf8(ir ? "Nenhuma IR carregada" : inherited ? "Usando o outro NAM" : "Nenhum modelo carregado"), juce::dontSendNotification);
            name.setTooltip(utf8(inherited ? "O único NAM carregado alimenta as duas saídas." : "Carregue um arquivo para este bloco."));
        }
        const auto state = static_cast<ModelChain::State>((ir ? irState_ : right ? rightAmpState_ : ampState_).load());
        const char* detail = loaded ? "Pronto para iniciar o áudio" : ir ? "WAV mono · até 1 s · 8–192 kHz" : toggle.getToggleState() ? "EQ ativo · modelo NAM opcional" : "EQ em bypass · modelo NAM opcional";
        if (loaded && callbackAttached_) {
            detail = state == ModelChain::State::empty ? "Aguardando dispositivo de áudio" :
                     state == ModelChain::State::rateMismatch ? "Ajuste a taxa para a do modelo NAM" :
                     state == ModelChain::State::prepareFailed ? "Falha ao preparar; bloco em bypass" :
                     toggle.getToggleState() ? "Processamento ativo" : "Bypass · passagem direta";
        }
        if (inherited) detail = "L + R pelo outro modelo";
        auto description = utf8(detail);
        if (loaded && state == ModelChain::State::rateMismatch && !ir && (right ? rightAmpSampleRate_ : ampSampleRate_) > 0)
            description = utf8("Modelo requer ") + juce::String((right ? rightAmpSampleRate_ : ampSampleRate_) / 1000, 1) + " kHz";
        status.setText(description, juce::dontSendNotification);
        status.setTooltip(description);
        status.setColour(juce::Label::textColourId,
            loaded && (state == ModelChain::State::rateMismatch || state == ModelChain::State::prepareFailed)
                ? juce::Colour(0xff655091) : muted);
        toggle.setEnabled((loaded || (ir && cabinetSource_.load()>0) || (!ir && !inherited)) && !loading_ && !experimentalEnabled_.load() && (ir || !internalAmpEnabled_.load()));
        if (experimentalEnabled_.load()) status.setText(utf8("Desativado pelo bloco Experimental"), juce::dontSendNotification);
        toggle.setButtonText(toggle.getToggleState() ? "Ativo" : "Bypass");
        (ir ? removeIR_ : right ? removeRightAmp_ : removeAmp_).setEnabled(loaded && !loading_);
        (ir ? loadIR_ : right ? loadRightAmp_ : loadAmp_).setEnabled(!loading_);
    };
    update(false); update(false, true); update(true);
    const bool internal=internalAmpEnabled_.load(), experimental=experimentalEnabled_.load();
    for (auto* knob : {&bass_, &mid_, &treble_}) knob->setEnabled(!experimental && !internal);
    if (internal && !experimental) {
        ampStatus_.setText("Bypass / Amp interno",juce::dontSendNotification);
        rightAmpStatus_.setText("Bypass / Amp interno",juce::dontSendNotification);
    }
    internalAmpToggle_.setEnabled(!experimental);
    if (cabinetSource_.load()>0) {
        irName_.setText(utf8(dsp::CabinetBank::name(static_cast<dsp::CabinetModel>(cabinetSource_.load()-1))),juce::dontSendNotification);
        irStatus_.setText(utf8(experimental ? "Desativado pelo bloco Experimental" : "Gabinete algorítmico · sem arquivo IR"),juce::dontSendNotification);
    } else if (hasIR_) irName_.setText(irFileName_,juce::dontSendNotification);
}

void MainComponent::timerCallback() {
    updatePerformanceTools();
    meterInput_ = std::max(inputPeak_.exchange(0), meterInput_ * 0.86f);
    meterOutput_ = std::max(outputPeak_.exchange(0), meterOutput_ * 0.86f);
    deviceInfo_ = utf8("ÁUDIO PARADO");
    if (auto* device = deviceManager_.getCurrentAudioDevice())
        deviceInfo_ = device->getName() + "  /  " + juce::String(device->getCurrentSampleRate() / 1000, 1)
                    + " kHz  /  " + juce::String(device->getCurrentBufferSizeSamples()) + " amostras";
    updateModelLabels(); updateModuleSummaries(); repaint();
}

void MainComponent::startAudio() {
    if (loading_) return;
    if (juce::RuntimePermissions::isRequired(juce::RuntimePermissions::recordAudio)
        && !juce::RuntimePermissions::isGranted(juce::RuntimePermissions::recordAudio)) {
        juce::RuntimePermissions::request(juce::RuntimePermissions::recordAudio,
            [safe = juce::Component::SafePointer<MainComponent>(this)](bool granted) {
                if (safe == nullptr) return;
                if (granted) safe->startAudio();
                else safe->status_.setText(utf8("Permissão de entrada de áudio negada."), juce::dontSendNotification);
            });
        return;
    }
    juce::String error;
    if (deviceManager_.getCurrentAudioDevice() == nullptr) error = deviceManager_.initialise(1, 2, nullptr, true);
    if (error.isNotEmpty()) { status_.setText(error, juce::dontSendNotification); return; }
    if (!callbackAttached_) { deviceManager_.addAudioCallback(this); callbackAttached_ = true; }
    status_.setText(utf8("Áudio iniciado. Ative Ouvir instrumento; comece com o volume baixo."), juce::dontSendNotification);
    start_.setButtonText(utf8("Áudio iniciado")); start_.setEnabled(false);
    updateModelLabels(); updateModuleSummaries(); repaint();
}

void MainComponent::updateDriveControls() {
    const auto m = static_cast<std::size_t>(std::max(0, driveSelector_.getSelectedId() - 1));
    const auto& info = dsp::DriveBank::info(static_cast<dsp::DriveModel>(m));
    for (std::size_t i = 0; i < driveControls_.size(); ++i) {
        driveLabels_[i].setText(utf8(info.controls[i]), juce::dontSendNotification);
        driveControls_[i].setTitle(utf8(info.controls[i]));
        driveControls_[i].setValue(driveValues_[m][i].load() * 10, juce::dontSendNotification);
        driveControls_[i].setVisible(selectedModule_ == Module::drive && static_cast<int>(i) < info.controlCount);
        driveLabels_[i].setVisible(selectedModule_ == Module::drive && static_cast<int>(i) < info.controlCount);
        juce::String help = utf8("Posição do controle de 0 a 10 · duplo clique: 5");
        if (m == static_cast<std::size_t>(dsp::DriveModel::rat) && i == 1)
            help = utf8("Filter: girar para a direita corta mais agudos, como no RAT.");
        if (m == static_cast<std::size_t>(dsp::DriveModel::timmy) && (i == 1 || i == 2))
            help = utf8("Timmy V2: girar para a direita corta frequências.");
        if (m == static_cast<std::size_t>(dsp::DriveModel::klon) && i == 0)
            help = utf8("Gain aumenta a saturação e reduz a parcela limpa simultaneamente.");
        driveControls_[i].setTooltip(help);
    }
    driveModeSelector_.clear(juce::dontSendNotification);
    for (int i = 0; i < info.modeCount; ++i) driveModeSelector_.addItem(utf8(info.modes[static_cast<std::size_t>(i)]), i + 1);
    if (info.modeCount > 0) driveModeSelector_.setSelectedId(driveModes_[m].load() + 1, juce::dontSendNotification);
    driveModeSelector_.setVisible(selectedModule_ == Module::drive && info.modeCount > 0);
    driveModel_.store(static_cast<int>(m), std::memory_order_relaxed);
    updateModuleControls(); resized(); repaint();
}

dsp::Parameters MainComponent::readParameters() const noexcept {
    // Standalone drive processing is handled by DriveBank; retain the legacy
    // processor for smoothed input/output gains and final amplitude protection.
    return {inputDb_.load(std::memory_order_relaxed), 1, 0,
            outputDb_.load(std::memory_order_relaxed), true};
}
dsp::DriveParameters MainComponent::readDriveParameters() const noexcept {
    dsp::DriveParameters p;
    const auto m = static_cast<std::size_t>(driveModel_.load(std::memory_order_relaxed));
    p.model = static_cast<dsp::DriveModel>(m);
    for (std::size_t i = 0; i < p.controls.size(); ++i) p.controls[i] = driveValues_[m][i].load(std::memory_order_relaxed);
    p.mode = driveModes_[m].load(std::memory_order_relaxed);
    return p;
}
void MainComponent::updateGraphicEQControls() {
    const int mode = eqModeSelector_.getSelectedId() - 1;
    const int count = dsp::GraphicEQ::bandCount(mode);
    for (std::size_t i = 0; i < eqBands_.size(); ++i) {
        const bool visible = static_cast<int>(i) < count;
        eqBands_[i].setVisible(visible); eqBandLabels_[i].setVisible(visible);
        if (!visible) continue;
        const float hz = dsp::GraphicEQ::frequency(mode, static_cast<int>(i));
        const auto name = hz >= 1000 ? juce::String(hz / 1000, 2).trimCharactersAtEnd("0").trimCharactersAtEnd(".") + "k"
                                    : juce::String(hz, hz == 31.5f ? 1 : 0);
        eqBandLabels_[i].setText(name, juce::dontSendNotification);
        eqBands_[i].setTitle(juce::String(hz) + " Hz");
        eqBands_[i].setTooltip(juce::String(hz) + utf8(" Hz · −12 a +12 dB · duplo clique: 0 dB"));
        eqBands_[i].setValue(eqGains_[static_cast<std::size_t>(mode)][i].load(), juce::dontSendNotification);
    }
    eqMode_.store(mode, std::memory_order_relaxed); resized(); repaint();
}
dsp::GraphicEQParameters MainComponent::readGraphicEQParameters() const noexcept {
    dsp::GraphicEQParameters p;
    p.mode = eqMode_.load(std::memory_order_relaxed);
    p.enabled = eqEnabled_.load(std::memory_order_relaxed);
    for (std::size_t i = 0; i < p.gainsDb.size(); ++i)
        p.gainsDb[i] = eqGains_[static_cast<std::size_t>(p.mode)][i].load(std::memory_order_relaxed);
    return p;
}
void MainComponent::selectAmbienceType(bool delay) {
    // Save the outgoing knobs before restoring the incoming algorithm's values.
    if (delay) {
        const auto old = static_cast<std::size_t>(delayType_.load());
        delaySettings_[old] = {delayTime_.getValue(), delayFeedback_.getValue(), delayMix_.getValue(), delayCharacter_.getValue()};
        const auto selected = static_cast<std::size_t>(delaySelector_.getSelectedId() - 1);
        const auto& values = delaySettings_[selected];
        std::array<juce::Slider*, 4> knobs{&delayTime_, &delayFeedback_, &delayMix_, &delayCharacter_};
        for (std::size_t i = 0; i < knobs.size(); ++i) {
            knobs[i]->setValue(values[i], juce::sendNotificationSync);
            knobs[i]->setDoubleClickReturnValue(true, i == 0 && selected == 2 ? 450 : std::array<double, 4>{350, 0.35, 0.25, 0.5}[i]);
        }
        delayCharacterLabel_.setText(utf8((selected == 1 || selected == 3) ? "COR" : "TAPS"), juce::dontSendNotification);
        delayCharacter_.setTitle((selected == 1 || selected == 3) ? "Cor" : "Taps");
        delayCharacter_.setTooltip(utf8((selected == 1 || selected == 3) ? "0–1 · brilho das repetições, com perda de agudos a cada retorno" : (selected == 4 ? "0–1 · nível do tap em 3/4 do tempo; 0 mantém apenas o tap final" : "0–1 · nível dos taps em 1/3 e 2/3 do tempo; 0 mantém apenas o tap final")));
        delayCharacter_.setVisible(selected != 0); delayCharacterLabel_.setVisible(selected != 0);
        delayType_.store(static_cast<int>(selected), std::memory_order_relaxed);
    } else {
        const auto old = static_cast<std::size_t>(reverbType_.load());
        reverbSettings_[old] = {reverbDecay_.getValue(), reverbDamping_.getValue(), reverbMix_.getValue(), reverbPreDelay_.getValue(), reverbDiffusion_.getValue()};
        const auto selected = static_cast<std::size_t>(reverbSelector_.getSelectedId() - 1);
        const auto& values = reverbSettings_[selected];
        constexpr std::array<std::array<double, 5>, 5> defaults{{{2, 0.5, 0.2, 0, 0.5}, {4, 0.5, 0.2, 25, 0.65}, {2.5, 0.3, 0.2, 10, 0.75}, {1.2, 0.45, 0.2, 5, 0.55}, {7, 0.55, 0.2, 45, 0.8}}};
        std::array<juce::Slider*, 5> knobs{&reverbDecay_, &reverbDamping_, &reverbMix_, &reverbPreDelay_, &reverbDiffusion_};
        for (std::size_t i = 0; i < knobs.size(); ++i) {
            knobs[i]->setValue(values[i], juce::sendNotificationSync);
            knobs[i]->setDoubleClickReturnValue(true, defaults[selected][i]);
        }
        reverbType_.store(static_cast<int>(selected), std::memory_order_relaxed);
    }
    updateModuleControls(); updateModuleSummaries(); repaint();
}
dsp::AmbienceParameters MainComponent::readAmbienceParameters() const noexcept {
    dsp::AmbienceParameters p;
    p.delayMs = delayMs_.load(std::memory_order_relaxed);
    p.feedback = delayFeedbackValue_.load(std::memory_order_relaxed);
    p.delayMix = delayMixValue_.load(std::memory_order_relaxed);
    p.decaySeconds = reverbDecayValue_.load(std::memory_order_relaxed);
    p.damping = reverbDampingValue_.load(std::memory_order_relaxed);
    p.reverbMix = reverbMixValue_.load(std::memory_order_relaxed);
    p.delayEnabled = delayEnabled_.load(std::memory_order_relaxed);
    p.reverbEnabled = reverbEnabled_.load(std::memory_order_relaxed);
    p.delayType = static_cast<dsp::DelayType>(delayType_.load(std::memory_order_relaxed));
    p.reverbType = static_cast<dsp::ReverbType>(reverbType_.load(std::memory_order_relaxed));
    p.delayTone = p.tapBalance = delayCharacterValue_.load(std::memory_order_relaxed);
    p.preDelayMs = reverbPreDelayValue_.load(std::memory_order_relaxed);
    p.diffusion = reverbDiffusionValue_.load(std::memory_order_relaxed);
    return p;
}
dsp::ModulationParameters MainComponent::readFXParameters(std::size_t slot) const noexcept {
    const auto& fx = fx_[slot];
    const auto primary = fx.values[0].load(std::memory_order_relaxed);
    return {static_cast<dsp::ModulationType>(fx.type.load(std::memory_order_relaxed)),
        primary, fx.values[1].load(std::memory_order_relaxed),
        fx.values[2].load(std::memory_order_relaxed), fx.values[3].load(std::memory_order_relaxed),
        fx.enabled.load(std::memory_order_relaxed), primary};
}
void MainComponent::selectFXType(std::size_t slot) {
    auto& fx = fx_[slot];
    auto& old = fx.settings[static_cast<std::size_t>(fx.type.load())];
    for (std::size_t i = 0; i < old.size(); ++i) old[i] = fx.knobs[i].getValue();
    const auto type = static_cast<std::size_t>(fx.selector.getSelectedId() - 1);
    const bool boost = type == 6;
    fx.knobs[0].setRange(boost ? 0 : .1, boost ? 18 : 10, .01);
    fx.knobs[0].setTextValueSuffix(boost ? " dB" : " Hz");
    fx.labels[0].setText(utf8(boost ? "GANHO" : "VELOCIDADE"), juce::dontSendNotification);
    fx.knobs[0].setTitle(utf8(boost ? "Ganho do boost" : "Velocidade"));
    for (std::size_t i = 0; i < old.size(); ++i) {
        fx.knobs[i].setValue(fx.settings[type][i], juce::sendNotificationSync);
        fx.knobs[i].setDoubleClickReturnValue(true, i == 0 ? (boost ? 6 : 1) : i == 2 && boost ? 1 : i == 3 ? .2 : .5);
    }
    fx.type.store(static_cast<int>(type), std::memory_order_relaxed);
    updateModuleControls(); updateModuleSummaries(); repaint();
}
dsp::ExperimentalParameters MainComponent::readExperimentalParameters() const noexcept {
    return {static_cast<dsp::ExperimentalType>(experimentalType_.load(std::memory_order_relaxed)),
        experimentalValues_[0].load(std::memory_order_relaxed), experimentalValues_[1].load(std::memory_order_relaxed),
        experimentalValues_[2].load(std::memory_order_relaxed), experimentalValues_[3].load(std::memory_order_relaxed),
        experimentalEnabled_.load(std::memory_order_relaxed)};
}
void MainComponent::audioDeviceAboutToStart(juce::AudioIODevice* device) {
    const double rate = device->getCurrentSampleRate();
    models_.setInternalAmp(readInternalAmpParameters(),internalAmpEnabled_.load(std::memory_order_relaxed));
    const int cabMode=cabinetSource_.load(std::memory_order_relaxed);
    models_.setInternalCabinet(readInternalCabinetParameters(cabMode),cabMode>0);
    pedalboard_.prepare(rate, readParameters()); rightOutput_.prepare(rate, readParameters()); models_.prepare(rate);
    rightAmpState_.store(static_cast<int>(models_.channel(true).state(false)));
    gate_.prepare(rate, readGateParameters());
    tunerCapture_.prepare(rate);
    tunerGeneration_.store(tunerCapture_.generation(), std::memory_order_release);
    drives_.prepare(rate, readDriveParameters(), bypassValue_.load(std::memory_order_relaxed));
    ampState_.store(static_cast<int>(models_.channel(false).state(false)));
    const auto leftIRState = models_.channel(false).state(true);
    const auto rightIRState = models_.channel(true).state(true);
    irState_.store(static_cast<int>(leftIRState == ModelChain::State::ready ? rightIRState : leftIRState));
    graphicEQ_.prepare(rate, readGraphicEQParameters());
    rightGraphicEQ_.prepare(rate, readGraphicEQParameters());
    ambience_.prepare(rate, readAmbienceParameters());
    rightAmbience_.prepare(rate, readAmbienceParameters());
    for (std::size_t i = 0; i < fx_.size(); ++i) {
        const auto p = readFXParameters(i); fx_[i].left.prepare(rate, p); fx_[i].right.prepare(rate, p);
    }
    experimental_.prepare(rate, readExperimentalParameters());
    audioRunning_.store(true);
    monitorMix_ = 0;
    monitorSmoothing_ = static_cast<float>(1.0 - std::exp(-1.0 / (0.020 * rate)));
}
void MainComponent::audioDeviceIOCallbackWithContext(const float* const* inputs, int inputCount,
    float* const* outputs, int outputCount, int samples, const juce::AudioIODeviceCallbackContext&) {
    juce::ScopedNoDenormals noDenormals;
    const auto gains = readParameters();
    pedalboard_.setParameters(gains); rightOutput_.setParameters(gains);
    gate_.setParameters(readGateParameters());
    drives_.setParameters(readDriveParameters());
    const auto eq = readGraphicEQParameters();
    graphicEQ_.setParameters(eq); rightGraphicEQ_.setParameters(eq);
    const auto ambience = readAmbienceParameters();
    ambience_.setParameters(ambience); rightAmbience_.setParameters(ambience);
    for (std::size_t i = 0; i < fx_.size(); ++i) {
        const auto p = readFXParameters(i); fx_[i].left.setParameters(p); fx_[i].right.setParameters(p);
    }
    experimental_.setParameters(readExperimentalParameters());
    models_.setInternalAmp(readInternalAmpParameters(),internalAmpEnabled_.load(std::memory_order_relaxed));
    const int cabMode=cabinetSource_.load(std::memory_order_relaxed);
    models_.setInternalCabinet(readInternalCabinetParameters(cabMode),cabMode>0);
    const bool driveBypass = bypassValue_.load(std::memory_order_relaxed);
    models_.setTone({bassDb_.load(std::memory_order_relaxed), midDb_.load(std::memory_order_relaxed),
                     trebleDb_.load(std::memory_order_relaxed)});
    const int channel = inputChannel_.load(std::memory_order_relaxed);
    const float* input = inputs != nullptr && channel >= 0 && channel < inputCount ? inputs[channel] : nullptr;
    const bool tune = tunerEnabled_.load(std::memory_order_relaxed);
    const bool mute = tunerMuted_.load(std::memory_order_relaxed);
    const float target = monitoring_.load(std::memory_order_relaxed) && !(tune && mute) ? 1.0f : 0.0f;
    const bool amp = ampEnabled_.load(std::memory_order_relaxed), ir = irEnabled_.load(std::memory_order_relaxed);
    const bool rightAmp = rightAmpEnabled_.load(std::memory_order_relaxed);
    std::array<float, ModelChain::blockSize> buffer{}, rightBuffer{}, experimentalBuffer{}, routingBuffer{};
    float peakIn = 0, peakOut = 0;
    for (int offset = 0; offset < samples; offset += ModelChain::blockSize) {
        const int count = std::min(ModelChain::blockSize, samples - offset);
        for (int i = 0; i < count; ++i) {
            const float raw = input != nullptr ? input[offset + i] : 0;
            const float clean = std::isfinite(raw) ? raw : 0;
            peakIn = std::max(peakIn, std::abs(clean));
            tunerCapture_.push(clean);
            buffer[static_cast<std::size_t>(i)] = drives_.processSample(gate_.processSample(pedalboard_.processPreampSample(clean)), driveBypass);
            experimentalBuffer[static_cast<std::size_t>(i)] = experimental_.processSample(buffer[static_cast<std::size_t>(i)]);
            routingBuffer[static_cast<std::size_t>(i)] = experimental_.routingMix();
        }
        models_.process(std::span<float>(buffer).first(static_cast<std::size_t>(count)),
                        std::span<float>(rightBuffer).first(static_cast<std::size_t>(count)), amp, rightAmp, ir);
        // Keep model histories warm; the experimental branch replaces their output.
        // The same smoothed weight routes L/R without changing saved bypass flags.
        for (int i = 0; i < count; ++i) {
            const auto n = static_cast<std::size_t>(i);
            const auto w = routingBuffer[n];
            buffer[n] = dsp::Experimental::routeSample(buffer[n], experimentalBuffer[n], w);
            rightBuffer[n] = dsp::Experimental::routeSample(rightBuffer[n], experimentalBuffer[n], w);
        }
        rightGraphicEQ_.process(std::span<float>(rightBuffer).first(static_cast<std::size_t>(count)));
        graphicEQ_.process(std::span<float>(buffer).first(static_cast<std::size_t>(count)));
        for (auto& fx : fx_) {
            fx.left.process(std::span<float>(buffer).first(static_cast<std::size_t>(count)));
            fx.right.process(std::span<float>(rightBuffer).first(static_cast<std::size_t>(count)));
        }
        ambience_.process(std::span<float>(buffer).first(static_cast<std::size_t>(count)));
        rightAmbience_.process(std::span<float>(rightBuffer).first(static_cast<std::size_t>(count)));
        for (int i = 0; i < count; ++i) {
            monitorMix_ += monitorSmoothing_ * (target - monitorMix_);
            // Missing input always produces silence, even for a biased/noisy NAM.
            const float value = pedalboard_.processOutputSample(buffer[static_cast<std::size_t>(i)])
                              * monitorMix_ * (input != nullptr ? 1.0f : 0.0f);
            const float rightValue = rightOutput_.processOutputSample(rightBuffer[static_cast<std::size_t>(i)])
                                   * monitorMix_ * (input != nullptr ? 1.0f : 0.0f);
            peakOut = std::max({peakOut, std::abs(value), std::abs(rightValue)});
            for (int out = 0; out < outputCount; ++out)
                if (outputs != nullptr && outputs[out] != nullptr) outputs[out][offset + i] = outputCount == 1 ? 0.5f * (value + rightValue)
                        : out == 0 ? value : out == 1 ? rightValue : 0.0f;
        }
    }
    gateGain_.store(gate_.gain(), std::memory_order_relaxed);
    gateOpen_.store(gate_.isOpen(), std::memory_order_relaxed);
    inputPeak_.store(std::max(inputPeak_.load(std::memory_order_relaxed), peakIn), std::memory_order_relaxed);
    outputPeak_.store(std::max(outputPeak_.load(std::memory_order_relaxed), peakOut), std::memory_order_relaxed);
}

void MainComponent::selectModule(Module module) {
    selectedModule_ = module;
    audioPanel_.setVisible(false);
    updateModuleControls();
    resized(); repaint();
}

void MainComponent::updateModuleControls() {
    auto show = [](bool visible, std::initializer_list<juce::Component*> controls) {
        for (auto* control : controls) control->setVisible(visible);
    };
    const bool drive = selectedModule_ == Module::drive, amp = selectedModule_ == Module::amp;
    const bool cabinet = selectedModule_ == Module::cabinet, delay = selectedModule_ == Module::delay;
    const bool reverb = selectedModule_ == Module::reverb;
    const auto& info = dsp::DriveBank::info(static_cast<dsp::DriveModel>(driveModel_.load()));
    show(drive, {&driveSelector_, &bypass_});
    driveModeSelector_.setVisible(drive && info.modeCount > 0);
    for (std::size_t i = 0; i < driveControls_.size(); ++i)
        show(drive && static_cast<int>(i) < info.controlCount, {&driveControls_[i], &driveLabels_[i]});
    show(amp, {&ampName_, &ampStatus_, &ampToggle_, &loadAmp_, &removeAmp_, &rightAmpName_, &rightAmpStatus_,
               &rightAmpToggle_, &loadRightAmp_, &removeRightAmp_, &bass_, &mid_, &treble_, &bassLabel_, &midLabel_, &trebleLabel_});
    show(cabinet, {&irName_, &irStatus_, &irToggle_, &cabinetSelector_});
    const bool internalCab=cabinetSource_.load()>0;
    show(cabinet && !internalCab,{&loadIR_, &removeIR_});
    show(cabinet && internalCab,{&cabinetBrightness_, &cabinetLevel_, &cabinetBrightnessLabel_, &cabinetLevelLabel_});
    const bool internalAmp=selectedModule_==Module::internalAmp;
    show(internalAmp,{&internalAmpSelector_, &internalAmpToggle_});
    for (std::size_t i=0;i<internalAmpKnobs_.size();++i) show(internalAmp,{&internalAmpKnobs_[i], &internalAmpLabels_[i]});
    show(delay, {&delaySelector_, &delayToggle_, &delayTime_, &delayTimeLabel_, &delayFeedback_, &delayFeedbackLabel_,
                 &delayMix_, &delayMixLabel_});
    show(delay && delayType_.load() != 0, {&delayCharacter_, &delayCharacterLabel_});
    show(reverb, {&reverbSelector_, &reverbToggle_, &reverbDecay_, &reverbDecayLabel_, &reverbDamping_, &reverbDampingLabel_,
                  &reverbMix_, &reverbMixLabel_, &reverbPreDelay_, &reverbPreDelayLabel_, &reverbDiffusion_, &reverbDiffusionLabel_});
    for (std::size_t slot = 0; slot < fx_.size(); ++slot) {
        auto& fx = fx_[slot];
        const bool visible = selectedModule_ == (slot == 0 ? Module::fx1 : Module::fx2);
        show(visible, {&fx.selector, &fx.toggle});
        for (std::size_t i = 0; i < fx.knobs.size(); ++i)
            show(visible && (fx.type.load() == 6 ? i == 0 : (i != 3 || fx.type.load() == 1)), {&fx.knobs[i], &fx.labels[i]});
    }
    const bool experimental = selectedModule_ == Module::experimental;
    show(experimental, {&experimentalSelector_, &experimentalToggle_});
    for (std::size_t i = 0; i < experimentalKnobs_.size(); ++i)
        show(experimental, {&experimentalKnobs_[i], &experimentalLabels_[i]});
    const bool gate = selectedModule_ == Module::gate, tuner = selectedModule_ == Module::tuner;
    const bool midi = selectedModule_ == Module::midi;
    show(gate, {&gateToggle_, &gateStatus_});
    for (std::size_t i=0;i<gateKnobs_.size();++i) show(gate, {&gateKnobs_[i], &gateLabels_[i]});
    show(tuner, {&tunerEnable_, &tunerMute_, &tunerNote_, &tunerDetail_, &tunerDescription_, &tunerReference_, &tunerReferenceLabel_});
    show(midi, {&midiDevice_, &midiChannel_, &midiMode_, &midiTarget_, &midiRefresh_, &midiLearn_, &midiReset_, &midiStatus_, &midiDescription_, &midiBinding_});
    showGate_.setToggleState(gate, juce::dontSendNotification);
    showTuner_.setToggleState(tuner, juce::dontSendNotification);
    showMidi_.setToggleState(midi, juce::dontSendNotification);
    eqPanel_.setVisible(selectedModule_ == Module::eq);
    for (std::size_t i = 0; i < moduleButtons_.size(); ++i)
        moduleButtons_[i].setToggleState(i == static_cast<std::size_t>(selectedModule_), juce::dontSendNotification);
}

void MainComponent::updateModuleSummaries() {
    moduleButtons_[0].setSummary(driveSelector_.getText(), !bypass_.getToggleState());
    const bool ampActive = hasAmp_ && !hasRightAmp_ ? ampToggle_.getToggleState()
                         : hasRightAmp_ && !hasAmp_ ? rightAmpToggle_.getToggleState()
                         : ampToggle_.getToggleState() || rightAmpToggle_.getToggleState();
    moduleButtons_[2].setSummary(utf8(hasAmp_ && hasRightAmp_ ? "2 modelos · L / R" : hasAmp_ || hasRightAmp_ ? "1 modelo · L + R" : "EQ sem modelo"), ampActive);
    moduleButtons_[3].setSummary(hasIR_ ? irName_.getText() : utf8("Nenhuma IR"), hasIR_ && irToggle_.getToggleState());
    const bool internal=internalAmpEnabled_.load(std::memory_order_relaxed);
    constexpr std::array<const char*,11> shortAmps{"Champ 5F1","Deluxe 5E3","Bassman","Twin AB763","Princeton","JTM45","Plexi 1959","JCM800","AC15 EF86","AC30 TB","ODS #124"};
    moduleButtons_[1].setSummary(shortAmps[static_cast<std::size_t>(internalAmpModel_.load())],internal);
    if (internal) moduleButtons_[2].setSummary("Usa interno",false);
    if (cabinetSource_.load()>0) {
        constexpr std::array<const char*,6> shortCabs{"1x8 Tweed","1x12 USA","2x12 Open","4x10 Tweed","2x12 Brit","4x12 Brit"};
        moduleButtons_[3].setSummary(shortCabs[static_cast<std::size_t>(cabinetSource_.load()-1)],irToggle_.getToggleState());
    }
    const bool experimental = experimentalEnabled_.load(std::memory_order_relaxed);
    if (experimental) {
        moduleButtons_[1].setSummary("Bypass / EXP",false);
        moduleButtons_[2].setSummary("Bypass / EXP", false);
        moduleButtons_[3].setSummary("Bypass / EXP", false);
    }
    moduleButtons_[4].setSummary(experimentalSelector_.getText(), experimental);
    moduleButtons_[5].setSummary(juce::String(dsp::GraphicEQ::bandCount(eqMode_.load())) + " bandas", eqToggle_.getToggleState());
    for (std::size_t i = 0; i < fx_.size(); ++i)
        moduleButtons_[6 + i].setSummary(fx_[i].selector.getText(), fx_[i].toggle.getToggleState());
    moduleButtons_[8].setSummary(delaySelector_.getText(), delayToggle_.getToggleState());
    moduleButtons_[9].setSummary(reverbSelector_.getText(), reverbToggle_.getToggleState());
}

void MainComponent::paint(juce::Graphics& g) {
    g.fillAll(theme::background);
    auto text = [&](const juce::String& value, juce::Rectangle<int> rect, float size,
                    juce::Colour colour, bool bold = false,
                    juce::Justification align = juce::Justification::centredLeft) {
        g.setColour(colour);
        g.setFont(juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), size + 3, bold ? juce::Font::bold : juce::Font::plain)));
        g.drawText(value, rect, align);
    };
    auto panel = [&](juce::Rectangle<int> bounds) {
        g.setColour(theme::surface); g.fillRect(bounds);
        g.setColour(theme::line);
        g.drawHorizontalLine(bounds.getBottom() - 1, static_cast<float>(bounds.getX()), static_cast<float>(bounds.getRight()));
    };
    // Four console buttons and a 5 x 7 pixel wordmark; no raster assets or extra fonts.
    for (int i = 0; i < 4; ++i) {
        const int x = 35 + (i % 2) * 13, y = 27 + (i / 2) * 13;
        g.setColour(i % 2 == 0 ? accent : juce::Colour(0xffa49ac2));
        g.fillRect(x, y, 10, 10);
    }
    constexpr std::array<std::array<unsigned, 7>, 10> glyphs{{
        {{30,17,17,30,20,18,17}}, // R
        {{31,16,16,30,16,16,31}}, // E
        {{31,4,4,4,4,4,4}},      // T
        {{30,17,17,30,20,18,17}}, // R
        {{14,17,17,17,17,17,14}}, // O
        {{30,17,17,30,17,17,30}}, // B
        {{14,17,17,17,17,17,14}}, // O
        {{14,17,17,31,17,17,17}}, // A
        {{30,17,17,30,20,18,17}}, // R
        {{30,17,17,17,17,17,30}}  // D
    }};
    g.setColour(foreground);
    for (std::size_t letter = 0; letter < glyphs.size(); ++letter)
        for (int row = 0; row < 7; ++row)
            for (int col = 0; col < 5; ++col)
                if ((glyphs[letter][static_cast<std::size_t>(row)] & (1u << (4 - col))) != 0)
                    g.fillRect(76 + static_cast<int>(letter) * 18 + (letter >= 5 ? 9 : 0) + col * 3, 28 + row * 3, 3, 3);
    text("16-BIT / DSP", {310, 29, 120, 20}, 9, muted);
    panel({32, 80, 1056, 104});
    auto meter = [&](int x, float peak, const char* label) {
        const float db = juce::Decibels::gainToDecibels(peak, -60.0f);
        const int lit = juce::jlimit(0, 18, juce::roundToInt((db + 60) / 60 * 18));
        for (int i = 0; i < 18; ++i) {
            g.setColour(i < lit ? juce::Colour(i > 15 ? 0xffac4b35 : 0xff3c7562) : juce::Colour(0xffcecbd7));
            g.fillRect(x + i * 6, 115, 4, 20);
        }
        text(utf8(label), {x, 142, 120, 18}, 10, muted);
    };
    meter(162, meterInput_, "ENTRADA"); meter(850, meterOutput_, "SAÍDA");
    text(utf8(experimentalEnabled_.load() ? "MONO → EXPERIMENTAL → FX" : internalAmpEnabled_.load() ? "MONO → AMP INTERNO → L + R" : "MONO → NAM L / R → ESTÉREO"), {310, 105, 500, 25}, 13, foreground, true, juce::Justification::centred);
    text(utf8(tunerEnabled_.load() && tunerMuted_.load() ? "AFINADOR ATIVO · SAÍDA SILENCIADA" : experimentalEnabled_.load() ? "Síntese e efeitos substituem amps e gabinete." : internalAmpEnabled_.load() ? "Amp interno em L + R. NAM preservados." : "Um NAM: L + R. Dois NAM: estéreo."), {300, 139, 520, 20}, 11, muted, false, juce::Justification::centred);
    text("CADEIA DE SINAL", {32, 190, 220, 22}, 10, accent, true);
    text(utf8("Selecione um bloco para editar os parâmetros abaixo"), {490, 190, 598, 22}, 11, muted, false, juce::Justification::centredRight);
    g.setColour(muted);
    for (int i = 0; i < 9; ++i) {
        const float x = static_cast<float>(126 + i * 106);
        g.drawLine(x, 278, x + 9, 278, 1);
        g.drawLine(x + 6, 275, x + 9, 278, 1);
        g.drawLine(x + 6, 281, x + 9, 278, 1);
    }
    panel({32, 372, 1056, 320});
    const auto index = static_cast<std::size_t>(selectedModule_);
    const auto title = index < moduleButtons_.size() ? moduleButtons_[index].getButtonText()
        : selectedModule_ == Module::gate ? juce::String("Noise gate") : selectedModule_ == Module::tuner ? juce::String("Afinador") : juce::String("MIDI / Footswitch");
    text(title, {56, 390, 450, 32}, 23, foreground, true);
    auto knobNote = [&](const char* message) { text(utf8(message), {56, 652, 870, 24}, 12, muted); };
    if (selectedModule_ == Module::amp) {
        for (int slot = 0; slot < 2; ++slot) {
            const int x = 56 + slot * 338;
            panel({x, 442, 314, 188});
            const bool single = hasAmp_ != hasRightAmp_;
            text(utf8(slot == 0 ? "NAM L" : "NAM R"), {x + 14, 451, 180, 26}, 15, accent, true);
            text(utf8(single ? "1 modelo · duas saídas" : hasAmp_ ? "2 modelos · estéreo L / R" : "Carregue um ou dois modelos"),
                 {56, 652, 950, 24}, 12, muted);
        }
        text("EQ COMPARTILHADA", {748, 450, 316, 24}, 11, muted, true, juce::Justification::centred);
    } else if (selectedModule_ == Module::drive) {
        knobNote("Controles de 0 a 10 · duplo clique restaura 5. O bypass afeta apenas o drive.");
    } else if (selectedModule_ == Module::cabinet) {
        g.setColour(juce::Colour(0xff353e47)); g.fillRoundedRectangle(64, 452, 138, 176, 8);
        for (float radius : {54.f, 42.f, 22.f}) {
            g.setColour(juce::Colour(radius > 50 ? 0xff626d7b : 0xff232c35));
            g.fillEllipse(133 - radius, 537 - radius, radius * 2, radius * 2);
        }
        knobNote(cabinetSource_.load()>0 ? "Gabinete algorítmico · Brilho e Nível independentes da IR · mantém a separação L/R." : "IR WAV mono · até 1 segundo · 8–192 kHz · aplicada aos dois canais.");
    } else if (selectedModule_ == Module::delay || selectedModule_ == Module::reverb) {
        knobNote("Mix preserva o sinal direto. O bypass silencia as caudas suavemente.");
    }
    if (selectedModule_ == Module::internalAmp) {
        const bool active=internalAmpEnabled_.load() && !experimentalEnabled_.load();
        knobNote("11 estudos de circuitos clássicos · substitui NAM · use um gabinete interno ou IR · sem arquivo NAM.");
        g.setColour(active ? accent : muted); g.fillEllipse(1023,577,8,8);
        text(active ? "ATIVO" : "BYPASS",{978,647,98,20},10,active ? accent : muted,true,juce::Justification::centred);
    }
    if (selectedModule_ == Module::experimental) {
        const bool active = experimentalToggle_.getToggleState();
        knobNote("Ativo substitui amps + gabinete · Synth tem frequência fixa e segue a intensidade da guitarra.");
        g.setColour(active ? accent : muted); g.fillEllipse(1023, 577, 8, 8);
        text(active ? "ATIVO" : "BYPASS", {978, 647, 98, 20}, 10, active ? accent : muted, true, juce::Justification::centred);
    }
    if (selectedModule_ == Module::fx1 || selectedModule_ == Module::fx2) {
        const auto slot = selectedModule_ == Module::fx1 ? 0u : 1u;
        const bool active = fx_[slot].toggle.getToggleState();
        knobNote(fx_[slot].type.load() == 6 ? "Boost limpo pós-gabinete · 0 a +18 dB · duplo clique: +6 dB · observe o nível de saída." : "Dois FX em série · velocidade em Hz · Mix 0 = seco / 1 = efeito · ajustes por tipo na sessão.");
        g.setColour(active ? accent : muted); g.fillEllipse(1023, 577, 8, 8);
        text(active ? "ATIVO" : "BYPASS", {978, 647, 98, 20}, 10, active ? accent : muted, true, juce::Justification::centred);
    }
    if (selectedModule_ == Module::gate) {
        const bool active = gateToggle_.getToggleState();
        knobNote("Gate antes dos drives · histerese de 6 dB · não corta caudas dos efeitos · bypass inicial.");
        g.setColour(active ? accent : muted); g.fillEllipse(1023, 577, 8, 8);
        text(active ? "ATIVO" : "BYPASS", {978, 647, 98, 20}, 10, active ? accent : muted, true, juce::Justification::centred);
    }
    if (selectedModule_ == Module::tuner) {
        const float centre=340, y=615;
        for (int cents=-50; cents<=50; cents+=10) {
            const float x=centre+static_cast<float>(cents)*4;
            g.setColour(cents==0 ? juce::Colour(0xff3c7562) : muted);
            g.drawLine(x,y-8,x,y+(cents==0 ? 8.f : 3.f),cents==0 ? 2.f : 1.f);
        }
        if (tunerFrequency_>0) {
            g.setColour(std::abs(tunerCents_)<=3 ? juce::Colour(0xff3c7562) : accent);
            g.fillEllipse(centre+static_cast<float>(std::clamp(tunerCents_,-50.,50.))*4-5,y-5,10,10);
        }
        text(utf8("−50"), {125,632,80,18},10,muted);
        text("0", {300,632,80,18},10,muted,false,juce::Justification::centred);
        text("+50", {500,632,80,18},10,muted);
        const bool active=tunerEnabled_.load();
        text(utf8(active && tunerMuted_.load() ? "SAÍDA SILENCIADA" : active ? "AFINADOR ATIVO" : "AFINADOR DESLIGADO"), {670,608,360,30},13,active ? accent : muted,true);
    }
    // Bypass switches remain in the editor, separate from module selection.
    if (selectedModule_ == Module::drive || selectedModule_ == Module::delay || selectedModule_ == Module::reverb) {
        const bool active = selectedModule_ == Module::drive ? !bypass_.getToggleState()
                          : selectedModule_ == Module::delay ? delayToggle_.getToggleState() : reverbToggle_.getToggleState();
        g.setColour(active ? accent : muted); g.fillEllipse(1023, 577, 8, 8);
        text(active ? "ATIVO" : "BYPASS", {978, 647, 98, 20}, 10, active ? accent : muted, true, juce::Justification::centred);
    }
    text(deviceInfo_, {515, 710, 573, 30}, 11, muted, false, juce::Justification::centredRight);
}

void MainComponent::resized() {
    inputLabel_.setBounds(48, 84, 96, 18); input_.setBounds(48, 102, 96, 76);
    outputLabel_.setBounds(976, 84, 96, 18); output_.setBounds(976, 102, 96, 76);
    showGate_.setBounds(430,25,90,31); showTuner_.setBounds(530,25,100,31); showMidi_.setBounds(640,25,90,31);
    showEQ_.setBounds(740, 25, 165, 31); settings_.setBounds(923, 25, 165, 31);
    for (std::size_t i = 0; i < moduleButtons_.size(); ++i)
        moduleButtons_[i].setBounds(32 + static_cast<int>(i) * 106, 222, 92, 124);
    driveSelector_.setBounds(726, 390, 338, 32);
    driveModeSelector_.setBounds(56, 602, 260, 30);
    bypass_.setBounds(1002, 594, 50, 48);
    delayToggle_.setBounds(1002, 594, 50, 48); reverbToggle_.setBounds(1002, 594, 50, 48);
    auto knob = [](juce::Slider& control, juce::Label& label, int x, int width) {
        label.setBounds(x, 454, width, 24);
        label.setFont(juce::Font(juce::FontOptions(15.0f, juce::Font::bold)));
        control.setBounds(x, 478, width, 116);
        control.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 108, 24);
    };
    for (std::size_t i = 0; i < driveControls_.size(); ++i)
        knob(driveControls_[i], driveLabels_[i], 120 + static_cast<int>(i) * 202, 160);
    for (auto& fx : fx_) {
        fx.selector.setBounds(770, 390, 294, 32);
        fx.toggle.setBounds(1002, 594, 50, 48);
        for (std::size_t i = 0; i < fx.knobs.size(); ++i)
            knob(fx.knobs[i], fx.labels[i], 120 + static_cast<int>(i) * 202, 160);
    }
    experimentalSelector_.setBounds(770, 390, 294, 32);
    experimentalToggle_.setBounds(1002, 594, 50, 48);
    for (std::size_t i = 0; i < experimentalKnobs_.size(); ++i)
        knob(experimentalKnobs_[i], experimentalLabels_[i], 120 + static_cast<int>(i) * 202, 160);
    gateToggle_.setBounds(1002,594,50,48); gateStatus_.setBounds(770,394,294,28);
    for (std::size_t i=0;i<gateKnobs_.size();++i) knob(gateKnobs_[i],gateLabels_[i],120+static_cast<int>(i)*202,160);
    tunerEnable_.setBounds(680,454,300,30); tunerMute_.setBounds(680,494,300,30);
    tunerNote_.setBounds(100,438,480,112); tunerDetail_.setBounds(100,554,480,30);
    tunerReferenceLabel_.setBounds(680,540,300,24); tunerReference_.setBounds(680,568,340,28);
    tunerDescription_.setBounds(56,652,950,24);
    midiDevice_.setBounds(56,446,610,32); midiRefresh_.setBounds(690,446,170,32);
    midiChannel_.setBounds(56,496,240,32); midiMode_.setBounds(320,496,346,32);
    midiTarget_.setBounds(56,546,240,32); midiLearn_.setBounds(320,546,156,32); midiReset_.setBounds(500,546,166,32);
    midiBinding_.setBounds(56,586,960,26); midiStatus_.setBounds(56,616,960,26);
    midiDescription_.setBounds(56,648,1000,38);
    internalAmpSelector_.setBounds(660,390,404,32); internalAmpToggle_.setBounds(1002,594,50,48);
    for (std::size_t i=0;i<internalAmpKnobs_.size();++i) knob(internalAmpKnobs_[i],internalAmpLabels_[i],56+static_cast<int>(i)*155,145);
    cabinetSelector_.setBounds(650,390,414,32);
    knob(cabinetBrightness_,cabinetBrightnessLabel_,330,180); knob(cabinetLevel_,cabinetLevelLabel_,570,180);
    auto namSlot = [](int x, juce::Label& name, juce::Label& state, juce::TextButton& toggle,
                      juce::TextButton& load, juce::TextButton& remove) {
        toggle.setBounds(x + 214, 454, 86, 26);
        name.setBounds(x + 12, 487, 290, 26);
        state.setBounds(x + 12, 517, 290, 36);
        load.setBounds(x + 14, 575, 180, 32); remove.setBounds(x + 204, 575, 96, 32);
    };
    namSlot(56, ampName_, ampStatus_, ampToggle_, loadAmp_, removeAmp_);
    namSlot(394, rightAmpName_, rightAmpStatus_, rightAmpToggle_, loadRightAmp_, removeRightAmp_);
    std::array<juce::Slider*, 3> toneKnobs{&bass_, &mid_, &treble_};
    std::array<juce::Label*, 3> toneLabels{&bassLabel_, &midLabel_, &trebleLabel_};
    for (std::size_t i = 0; i < toneKnobs.size(); ++i) {
        toneLabels[i]->setBounds(748 + static_cast<int>(i) * 108, 488, 96, 22);
        toneKnobs[i]->setBounds(748 + static_cast<int>(i) * 108, 510, 96, 112);
        toneKnobs[i]->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 92, 24);
    }
    irName_.setBounds(242, 428, 790, 24); irStatus_.setBounds(242, 610, 650, 28);
    loadIR_.setBounds(246, 570, 228, 34); removeIR_.setBounds(490, 570, 140, 34); irToggle_.setBounds(860, 570, 180, 34);
    delaySelector_.setBounds(770, 390, 294, 32); reverbSelector_.setBounds(770, 390, 294, 32);
    std::array<juce::Slider*, 4> delayKnobs{&delayTime_, &delayFeedback_, &delayMix_, &delayCharacter_};
    std::array<juce::Label*, 4> delayLabels{&delayTimeLabel_, &delayFeedbackLabel_, &delayMixLabel_, &delayCharacterLabel_};
    for (std::size_t i = 0; i < delayKnobs.size(); ++i)
        knob(*delayKnobs[i], *delayLabels[i], 120 + static_cast<int>(i) * 202, 160);
    std::array<juce::Slider*, 5> reverbKnobs{&reverbDecay_, &reverbDamping_, &reverbPreDelay_, &reverbDiffusion_, &reverbMix_};
    std::array<juce::Label*, 5> reverbLabels{&reverbDecayLabel_, &reverbDampingLabel_, &reverbPreDelayLabel_, &reverbDiffusionLabel_, &reverbMixLabel_};
    for (std::size_t i = 0; i < reverbKnobs.size(); ++i)
        knob(*reverbKnobs[i], *reverbLabels[i], 56 + static_cast<int>(i) * 184, 164);
    eqPanel_.setBounds(32, 372, 1056, 320);
    eqTitle_.setBounds(20, 18, 350, 32);
    eqModeSelector_.setBounds(420, 18, 340, 32);
    resetEQ_.setBounds(792, 18, 132, 32); eqToggle_.setBounds(940, 18, 96, 32);
    eqDescription_.setBounds(20, 66, 1016, 24);
    const int bands = dsp::GraphicEQ::bandCount(eqMode_.load());
    const int bandWidth = std::min(160, 1016 / bands);
    const int left = (1056 - bandWidth * bands) / 2;
    for (int i = 0; i < bands; ++i) {
        eqBands_[static_cast<std::size_t>(i)].setBounds(left + i * bandWidth, 100, bandWidth, 178);
        eqBandLabels_[static_cast<std::size_t>(i)].setBounds(left + i * bandWidth, 284, bandWidth, 24);
    }
    start_.setBounds(32, 710, 159, 32); monitor_.setBounds(212, 710, 260, 32);
    status_.setBounds(32, 748, 1056, 26);
    audioPanel_.setBounds(625, 76, 463, 567);
    deviceViewport_.setBounds(14, 41, 435, 427); deviceSelector_.setSize(416, 427);
    channel_.setBounds(22, 479, 419, 32); closeSettings_.setBounds(337, 522, 104, 30);
}
} // namespace porto
