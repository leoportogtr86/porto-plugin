#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "InterfaceTheme.h"

namespace porto {
// Selection opens the editor; the separate status light describes audio bypass.
class SignalModuleButton final : public juce::TextButton {
public:
    void configure(const juce::String& title, juce::Colour colour, int number) {
        setButtonText(title); colour_ = colour; number_ = number;
        setTooltip(juce::String::fromUTF8("Clique para ajustar os parâmetros. Selecionar não altera o áudio."));
    }
    void setSummary(const juce::String& summary, bool active) {
        if (summary_ == summary && active_ == active) return;
        summary_ = summary; active_ = active; repaint();
    }
    void paintButton(juce::Graphics& g, bool over, bool down) override {
        auto bounds = getLocalBounds().toFloat().reduced(1);
        const bool selected = getToggleState();
        const float tint = down ? 0.55f : selected ? 0.48f : over ? 0.42f : 0.34f;
        g.setColour(theme::surface.interpolatedWith(colour_, tint));
        g.fillRect(bounds);
        if (selected || hasKeyboardFocus(true)) {
            g.setColour(hasKeyboardFocus(true) ? theme::accent : theme::ink);
            g.drawRect(bounds, 2.0f);
        }
        g.setColour(colour_);
        g.fillRect(3, 3, getWidth() - 6, 4);
        g.fillRect(13, 14, 18, 4);
        g.fillRect(33, 14, 4, 4);
        g.setColour(theme::muted);
        g.setFont(juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), 12.0f, juce::Font::plain)));
        g.drawText(juce::String(number_).paddedLeft('0', 2), getWidth() - 42, 9, 28, 18, juce::Justification::centredRight);
        g.setColour(theme::ink);
        g.setFont(juce::Font(juce::FontOptions(getWidth() < 130 ? 17.0f : 20.0f, juce::Font::bold)));
        auto title = getButtonText();
        if (title == "NAM L / R") title = "NAM\nL / R";
        g.drawFittedText(title, 6, 25, getWidth() - 12, 42, juce::Justification::centredLeft, 2, 0.8f);
        g.setColour(theme::muted);
        g.setFont(juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), 14.0f, juce::Font::plain)));
        g.drawFittedText(summary_, 6, 66, getWidth() - 12, 34, juce::Justification::centredLeft, 2, 0.8f);
        g.setColour(active_ ? colour_ : theme::muted);
        g.fillRect(7, 110, 6, 6);
        g.setColour(active_ ? theme::green : theme::muted);
        g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
        g.drawText(active_ ? "ATIVO" : "BYPASS", 18, 102, getWidth() - 22, 20, juce::Justification::centredLeft);
        if (selected && getWidth() >= 150) {
            g.setColour(theme::ink);
            g.drawText(juce::String::fromUTF8("EDITAR ↓"), getWidth() - 65, 93, 54, 20, juce::Justification::centredRight);
        }
    }
private:
    juce::String summary_;
    juce::Colour colour_{theme::accent};
    bool active_ = false;
    int number_ = 1;
};
} // namespace porto
