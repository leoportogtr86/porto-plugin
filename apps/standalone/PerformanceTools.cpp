#include "MainComponent.h"
#include <algorithm>
#include <cmath>
namespace porto {
namespace {
juce::String utf8(const char* s) { return juce::String::fromUTF8(s); }
constexpr std::array<const char*,11> actionNames{"Gate", "Drive", "FX 1", "FX 2", "Delay", "Reverb", "Experimental", "Afinador", "Amp interno", "Gabinete", "Volume de saída"};
}
void MainComponent::configurePerformanceTools() {
    auto button=[this](juce::TextButton& b,const char* text) {
        b.setButtonText(utf8(text)); b.setComponentID("secondary");
        b.setColour(juce::TextButton::textColourOffId,juce::Colour(0xff302b40));
        b.setColour(juce::TextButton::textColourOnId,juce::Colour(0xff302b40)); addAndMakeVisible(b);
    };
    button(showGate_,"Gate"); button(showTuner_,"Afinador"); button(showMidi_,"MIDI");
    showGate_.onClick=[this]{ selectModule(Module::gate); };
    showTuner_.onClick=[this]{ selectModule(Module::tuner); };
    showMidi_.onClick=[this]{ selectModule(Module::midi); };
    constexpr std::array<const char*,4> labels{"LIMIAR", "ATAQUE", "HOLD", "RELEASE"};
    constexpr std::array<double,4> low{-90,.5,0,10}, high{-10,20,200,500}, defaults{-55,2,30,120};
    for (std::size_t i=0;i<4;++i) {
        auto& knob=gateKnobs_[i]; auto& label=gateLabels_[i];
        label.setText(utf8(labels[i]),juce::dontSendNotification); label.setJustificationType(juce::Justification::centred);
        label.setColour(juce::Label::textColourId,juce::Colour(0xff302b40));
        knob.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        knob.setRange(low[i],high[i],i==0 ? .1 : .5); knob.setNumDecimalPlacesToDisplay(1);
        knob.setTextBoxStyle(juce::Slider::TextBoxBelow,false,108,24);
        knob.setColour(juce::Slider::textBoxOutlineColourId,juce::Colours::transparentBlack);
        knob.setColour(juce::Slider::textBoxTextColourId, theme::ink);
        knob.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        knob.setTextValueSuffix(i==0 ? " dBFS" : " ms"); knob.setTitle(utf8(labels[i]));
        knob.setDoubleClickReturnValue(true,defaults[i]); knob.setValue(defaults[i],juce::dontSendNotification);
        knob.onValueChange=[this,i]{ gateValues_[i].store(static_cast<float>(gateKnobs_[i].getValue()),std::memory_order_relaxed); };
        addAndMakeVisible(knob); addAndMakeVisible(label);
    }
    gateToggle_.setComponentID("footswitch"); gateToggle_.setClickingTogglesState(true);
    gateToggle_.setTitle("Ativar ou desativar noise gate");
    gateToggle_.onClick=[this]{ gateEnabled_.store(gateToggle_.getToggleState()); repaint(); };
    addAndMakeVisible(gateToggle_);
    addAndMakeVisible(tunerEnable_); addAndMakeVisible(tunerMute_);
    tunerMute_.setToggleState(true,juce::dontSendNotification);
    tunerEnable_.onClick=[this]{
        tunerEnabled_.store(tunerEnable_.getToggleState()); tunerFrequency_=0; tunerCents_=0; tunerIdleTicks_=0;
        tunerNote_.setText(utf8("—"),juce::dontSendNotification); repaint();
    };
    tunerMute_.onClick=[this]{ tunerMuted_.store(tunerMute_.getToggleState()); repaint(); };
    tunerReference_.setSliderStyle(juce::Slider::LinearHorizontal);
    tunerReference_.setRange(430,450,.1); tunerReference_.setValue(440,juce::dontSendNotification);
    tunerReference_.setDoubleClickReturnValue(true,440); tunerReference_.setTextValueSuffix(" Hz");
    tunerReference_.setTextBoxStyle(juce::Slider::TextBoxRight,false,90,24); tunerReference_.setTitle(utf8("Referência A4"));
    tunerReferenceLabel_.setText(utf8("REFERÊNCIA A4"),juce::dontSendNotification);
    tunerDescription_.setText(utf8("Uma corda por vez · guitarra/baixo · 30–1200 Hz · entrada limpa antes do gate"),juce::dontSendNotification);
    tunerNote_.setFont(juce::Font(juce::FontOptions(64.f,juce::Font::bold)));
    tunerNote_.setJustificationType(juce::Justification::centred);
    tunerDetail_.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(tunerReference_);
    for (auto* label:{&gateStatus_,&tunerNote_,&tunerDetail_,&tunerDescription_,&tunerReferenceLabel_,&midiStatus_,&midiDescription_,&midiBinding_}) {
        label->setColour(juce::Label::textColourId,juce::Colour(0xff302b40)); addAndMakeVisible(label);
    }
    button(midiRefresh_,"Atualizar entradas"); button(midiLearn_,"Aprender"); button(midiReset_,"Restaurar mapa");
    midiChannel_.addItem("Todos os canais",1);
    for (int i=1;i<=16;++i) midiChannel_.addItem("Canal "+juce::String(i),i+1);
    midiChannel_.setSelectedId(1,juce::dontSendNotification);
    midiChannel_.onChange=[this]{ midiControl_.setChannel(midiChannel_.getSelectedId()-1); };
    midiMode_.addItem(utf8("Alternar por pressão"),1); midiMode_.addItem("Seguir valor CC",2);
    midiMode_.setSelectedId(1,juce::dontSendNotification);
    midiMode_.onChange=[this]{ midiControl_.setFollowCC(midiMode_.getSelectedId()==2); };
    for (std::size_t i=0;i<actionNames.size();++i) midiTarget_.addItem(utf8(actionNames[i]),static_cast<int>(i)+1);
    midiTarget_.setSelectedId(1,juce::dontSendNotification);
    midiTarget_.onChange=[this]{ midiLearning_=false; midiLearn_.setButtonText("Aprender"); };
    midiDevice_.setTitle("Entrada MIDI"); midiChannel_.setTitle("Canal MIDI");
    midiMode_.setTitle("Modo do footswitch"); midiTarget_.setTitle("Controle a mapear");
    midiRefresh_.onClick=[this]{ refreshMidiDevices(); };
    midiDevice_.onChange=[this]{ openMidiDevice(); };
    midiLearn_.onClick=[this]{
        midiLearning_=!midiLearning_; midiLearn_.setButtonText(utf8(midiLearning_ ? "Cancelar" : "Aprender"));
        if (midiLearning_) midiBinding_.setText(utf8("Envie um CC ou pressione uma nota. Volume aceita somente CC."),juce::dontSendNotification);
    };
    midiReset_.onClick=[this]{ midiControl_.reset(); midiLearning_=false; midiLearn_.setButtonText("Aprender"); };
    for (auto* box:{&midiDevice_,&midiChannel_,&midiMode_,&midiTarget_}) addAndMakeVisible(box);
    midiDescription_.setText(utf8("Padrão: CC20 Gate · 21 Drive · 22/23 FX · 24 Delay · 25 Reverb · 26 EXP · 27 Afinador · 28 Amp · 29 Cab · CC7 Volume\nMomentâneo: alterna no valor ≥64; latched: use Seguir valor CC. Notas alternam na pressão."),juce::dontSendNotification);
    midiDescription_.setFont(juce::Font(juce::FontOptions(14.5f)));
    refreshMidiDevices();
}
void MainComponent::refreshMidiDevices() {
    auto devices=juce::MidiInput::getAvailableDevices();
    const auto previous=midiIdentifier_; midiDevices_=devices;
    midiDevice_.clear(juce::dontSendNotification); midiDevice_.addItem("MIDI desligado",1);
    int selected=1;
    for (int i=0;i<devices.size();++i) {
        midiDevice_.addItem(devices[i].name,i+2);
        if (devices[i].identifier==previous) selected=i+2;
    }
    midiDevice_.setSelectedId(selected,juce::dontSendNotification);
    if (selected==1 && midiInput_) { openMidiDevice(); midiStatus_.setText(utf8("Entrada desconectada. Selecione o dispositivo novamente."),juce::dontSendNotification); }
    else if (!midiInput_) midiStatus_.setText(utf8(devices.isEmpty() ? "Nenhuma entrada MIDI disponível. Conecte um controlador." : "Selecione uma entrada MIDI para habilitar os controles."),juce::dontSendNotification);
}
void MainComponent::openMidiDevice() {
    if (midiInput_) midiInput_->stop(); midiInput_.reset(); midiIdentifier_.clear();
    control::MidiEvent ignored; while (midiEvents_.pop(ignored)) {}
    midiControl_.clearHeld(); midiOverflow_.store(false); midiLearning_=false; midiLearn_.setButtonText("Aprender");
    const int index=midiDevice_.getSelectedId()-2;
    if (index<0 || index>=midiDevices_.size()) { midiStatus_.setText("MIDI desligado",juce::dontSendNotification); return; }
    midiInput_=juce::MidiInput::openDevice(midiDevices_[index].identifier,this);
    if (!midiInput_) { midiStatus_.setText(utf8("Não foi possível abrir a entrada MIDI. Tente atualizar a lista."),juce::dontSendNotification); return; }
    midiIdentifier_=midiDevices_[index].identifier; midiInput_->start();
    midiStatus_.setText(utf8("Conectado: ")+midiDevices_[index].name,juce::dontSendNotification);
}
void MainComponent::handleIncomingMidiMessage(juce::MidiInput*,const juce::MidiMessage& message) {
    if (message.getRawDataSize()!=3) return;
    const auto* bytes=message.getRawData(); const int kind=bytes[0]&0xf0;
    if (kind!=0xb0 && kind!=0x90 && kind!=0x80) return;
    if (!midiEvents_.push({bytes[0],bytes[1],bytes[2]})) midiOverflow_.store(true,std::memory_order_relaxed);
}
void MainComponent::applyMidiCommand(control::MidiCommand command) {
    if (command.action==control::MidiAction::count) return;
    if (command.action==control::MidiAction::volume) { output_.setValue(-60+60*command.value,juce::sendNotificationSync); return; }
    juce::Button* button=nullptr; bool inverted=false;
    switch (command.action) {
        case control::MidiAction::gate: button=&gateToggle_; break;
        case control::MidiAction::drive: button=&bypass_; inverted=true; break;
        case control::MidiAction::fx1: button=&fx_[0].toggle; break;
        case control::MidiAction::fx2: button=&fx_[1].toggle; break;
        case control::MidiAction::delay: button=&delayToggle_; break;
        case control::MidiAction::reverb: button=&reverbToggle_; break;
        case control::MidiAction::experimental: button=&experimentalToggle_; break;
        case control::MidiAction::tuner: button=&tunerEnable_; break;
        case control::MidiAction::internalAmp: button=&internalAmpToggle_; break;
        case control::MidiAction::cabinet: button=&irToggle_; break;
        case control::MidiAction::volume: case control::MidiAction::count: break;
    }
    if (!button || !button->isEnabled()) return;
    const bool value=command.toggle ? !button->getToggleState() : (command.value>=.5f)!=inverted;
    button->setToggleState(value,juce::dontSendNotification); if (button->onClick) button->onClick();
}
dsp::NoiseGateParameters MainComponent::readGateParameters() const noexcept {
    return {gateValues_[0].load(std::memory_order_relaxed),gateValues_[1].load(std::memory_order_relaxed),
        gateValues_[2].load(std::memory_order_relaxed),gateValues_[3].load(std::memory_order_relaxed),gateEnabled_.load(std::memory_order_relaxed)};
}
void MainComponent::updatePerformanceTools() {
    control::MidiEvent event;
    if (midiOverflow_.exchange(false)) {
        while (midiEvents_.pop(event)) {} midiControl_.clearHeld();
        midiStatus_.setText(utf8("Fila MIDI excedida; solte e pressione novamente o controle."),juce::dontSendNotification);
    }
    int handled=0;
    while (handled++<255 && midiEvents_.pop(event)) {
        if (midiLearning_) {
            const auto action=static_cast<control::MidiAction>(midiTarget_.getSelectedId()-1);
            if (midiControl_.learn(action,event)) { (void)midiControl_.handle(event); midiLearning_=false; midiLearn_.setButtonText("Aprender"); }
        } else applyMidiCommand(midiControl_.handle(event));
    }
    if (++midiRefreshTicks_>=40) { midiRefreshTicks_=0; refreshMidiDevices(); }
    if (!midiLearning_) {
        const auto b=midiControl_.binding(static_cast<control::MidiAction>(midiTarget_.getSelectedId()-1));
        midiBinding_.setText(b.number<0 ? utf8("Sem atribuição: use Aprender.") : (b.note ? "Nota " : "CC ")+juce::String(b.number)+utf8(" · use Aprender para mudar"),juce::dontSendNotification);
    }
    const float gain=gateGain_.load(std::memory_order_relaxed);
    gateStatus_.setText(!audioRunning_.load() ? utf8("ÁUDIO PARADO") : !gateEnabled_.load() ? "BYPASS" : (gateOpen_.load() ? "ABERTO" : "FECHADO")+juce::String("  /  ")+juce::String(juce::Decibels::gainToDecibels(gain,-120.f),1)+" dB",juce::dontSendNotification);
    dsp::TunerFrame frame; bool fresh=false;
    while (tunerCapture_.pop(frame)) {
        if (frame.generation==tunerGeneration_.load(std::memory_order_acquire)) fresh=true;
    }
    if (fresh && tunerEnabled_.load() && audioRunning_.load()) {
        const auto reading=pitchDetector_.analyze(frame.samples,frame.sampleRate);
        tunerFrequency_=reading.frequencyHz; tunerIdleTicks_=0;
    } else if (++tunerIdleTicks_>12 || !audioRunning_.load() || !tunerEnabled_.load()) tunerFrequency_=0;
    const auto note=dsp::PitchDetector::note(tunerFrequency_,tunerReference_.getValue());
    tunerCents_=note.cents;
    if (note.midiNote>=0) {
        constexpr std::array<const char*,12> names{"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
        tunerNote_.setText(juce::String(names[static_cast<std::size_t>(note.midiNote%12)])+juce::String(note.midiNote/12-1),juce::dontSendNotification);
        tunerDetail_.setText(juce::String(tunerFrequency_,1)+" Hz  /  "+(note.cents>=0 ? "+" : "")+juce::String(note.cents,1)+" cents",juce::dontSendNotification);
        tunerNote_.setColour(juce::Label::textColourId,juce::Colour(std::abs(note.cents)<=3 ? 0xff3c7562 : 0xff655091));
    } else {
        tunerNote_.setText(utf8("—"),juce::dontSendNotification);
        tunerDetail_.setText(utf8(!tunerEnabled_.load() ? "Ative o afinador" : !audioRunning_.load() ? "Inicie o áudio para afinar" : "Toque uma corda por vez"),juce::dontSendNotification);
    }
}
}
