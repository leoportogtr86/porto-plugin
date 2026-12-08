#include "MainComponent.h"
namespace porto {
namespace { juce::String utf8(const char* s) { return juce::String::fromUTF8(s); } }
void MainComponent::configureAmpCabControls() {
    for (int i=0;i<dsp::AmpBank::modelCount;++i) internalAmpSelector_.addItem(utf8(dsp::AmpBank::name(static_cast<dsp::AmpModel>(i))),i+1);
    internalAmpSelector_.setSelectedId(4,juce::dontSendNotification); internalAmpSelector_.setTitle("Amplificador interno");
    internalAmpSelector_.onChange=[this]{ internalAmpModel_.store(internalAmpSelector_.getSelectedId()-1); updateModuleSummaries(); };
    internalAmpToggle_.setClickingTogglesState(true); internalAmpToggle_.setComponentID("footswitch");
    internalAmpToggle_.setTitle("Usar amplificador interno no lugar dos NAM");
    internalAmpToggle_.onClick=[this]{ internalAmpEnabled_.store(internalAmpToggle_.getToggleState()); updateModelLabels(); updateModuleSummaries(); repaint(); };
    addAndMakeVisible(internalAmpSelector_); addAndMakeVisible(internalAmpToggle_);
    constexpr std::array<const char*,6> labels{"GAIN","GRAVES","MÉDIOS","AGUDOS","PRESENÇA","MASTER"};
    constexpr std::array<double,6> low{0,-12,-12,-12,0,-24},high{10,12,12,12,10,0},defaults{4,0,0,0,5,-6};
    for (std::size_t i=0;i<6;++i) {
        auto& knob=internalAmpKnobs_[i]; auto& label=internalAmpLabels_[i];
        label.setText(utf8(labels[i]),juce::dontSendNotification); label.setJustificationType(juce::Justification::centred);
        label.setColour(juce::Label::textColourId,juce::Colour(0xff302b40));
        knob.setTitle(utf8(labels[i])); knob.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        knob.setTextBoxStyle(juce::Slider::TextBoxBelow,false,108,24);
        knob.setColour(juce::Slider::textBoxOutlineColourId,juce::Colours::transparentBlack);
        knob.setColour(juce::Slider::textBoxTextColourId, theme::ink);
        knob.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack); knob.setRange(low[i],high[i],.1);
        knob.setValue(defaults[i],juce::dontSendNotification); knob.setDoubleClickReturnValue(true,defaults[i]);
        if (i!=0 && i!=4) knob.setTextValueSuffix(" dB");
        knob.onValueChange=[this,i]{ internalAmpValues_[i].store(static_cast<float>(internalAmpKnobs_[i].getValue()),std::memory_order_relaxed); };
        addAndMakeVisible(knob); addAndMakeVisible(label);
    }
    cabinetSelector_.addItem("IR WAV carregada",1);
    for (int i=0;i<dsp::CabinetBank::modelCount;++i) cabinetSelector_.addItem(utf8(dsp::CabinetBank::name(static_cast<dsp::CabinetModel>(i))),i+2);
    cabinetSelector_.setSelectedId(1,juce::dontSendNotification); cabinetSelector_.setTitle("Gabinete interno ou IR");
    cabinetSelector_.onChange=[this]{ cabinetSource_.store(cabinetSelector_.getSelectedId()-1); updateModelLabels(); updateModuleControls(); resized(); updateModuleSummaries(); repaint(); };
    auto configure=[this](juce::Slider& knob,juce::Label& label,const char* text,double lo,double hi,double value,std::atomic<float>& target) {
        label.setText(utf8(text),juce::dontSendNotification); label.setJustificationType(juce::Justification::centred);
        label.setColour(juce::Label::textColourId,juce::Colour(0xff302b40));
        knob.setTitle(utf8(text)); knob.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        knob.setTextBoxStyle(juce::Slider::TextBoxBelow,false,108,24);
        knob.setColour(juce::Slider::textBoxOutlineColourId,juce::Colours::transparentBlack);
        knob.setColour(juce::Slider::textBoxTextColourId, theme::ink);
        knob.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack); knob.setRange(lo,hi,.01); knob.setValue(value,juce::dontSendNotification);
        knob.setDoubleClickReturnValue(true,value); knob.onValueChange=[&knob,&target]{ target.store(static_cast<float>(knob.getValue()),std::memory_order_relaxed); };
        addAndMakeVisible(knob); addAndMakeVisible(label);
    };
    configure(cabinetBrightness_,cabinetBrightnessLabel_,"BRILHO",0,1,.5,cabinetBrightnessValue_);
    configure(cabinetLevel_,cabinetLevelLabel_,"NÍVEL",-24,0,-3,cabinetLevelValue_); cabinetLevel_.setTextValueSuffix(" dB");
    addAndMakeVisible(cabinetSelector_);
}
dsp::AmpParameters MainComponent::readInternalAmpParameters() const noexcept {
    return {static_cast<dsp::AmpModel>(internalAmpModel_.load(std::memory_order_relaxed)),internalAmpValues_[0].load(std::memory_order_relaxed),
        internalAmpValues_[1].load(std::memory_order_relaxed),internalAmpValues_[2].load(std::memory_order_relaxed),internalAmpValues_[3].load(std::memory_order_relaxed),
        internalAmpValues_[4].load(std::memory_order_relaxed),internalAmpValues_[5].load(std::memory_order_relaxed)};
}
dsp::CabinetParameters MainComponent::readInternalCabinetParameters(int mode) const noexcept {
    return {static_cast<dsp::CabinetModel>(mode>0 ? mode-1 : 1),cabinetBrightnessValue_.load(std::memory_order_relaxed),cabinetLevelValue_.load(std::memory_order_relaxed)};
}
}
