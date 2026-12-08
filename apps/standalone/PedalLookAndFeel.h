#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "InterfaceTheme.h"

namespace porto {
class PedalLookAndFeel final : public juce::LookAndFeel_V4 {
public:
    PedalLookAndFeel() {
        const auto text = theme::ink, background = theme::surface, line = theme::line;
        setColour(juce::ResizableWindow::backgroundColourId, background);
        setColour(juce::Label::textColourId, text);
        setColour(juce::ComboBox::backgroundColourId, background);
        setColour(juce::ComboBox::outlineColourId, line);
        setColour(juce::ComboBox::textColourId, text);
        setColour(juce::ComboBox::arrowColourId, theme::muted);
        setColour(juce::PopupMenu::backgroundColourId, background);
        setColour(juce::PopupMenu::textColourId, text);
        setColour(juce::TextButton::buttonColourId, theme::accent);
        setColour(juce::TextButton::textColourOffId, theme::surface);
        setColour(juce::TextButton::textColourOnId, text);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, theme::line);
        setColour(juce::PopupMenu::highlightedTextColourId, text);
        setColour(juce::TextEditor::backgroundColourId, background);
        setColour(juce::TextEditor::textColourId, text);
        setColour(juce::TextEditor::highlightColourId, theme::line);
        setColour(juce::TextEditor::highlightedTextColourId, text);
        setColour(juce::ToggleButton::textColourId, text);
        setColour(juce::ToggleButton::tickColourId, theme::accent);
        setColour(juce::ToggleButton::tickDisabledColourId, theme::muted);
        setColour(juce::GroupComponent::outlineColourId, line);
        setColour(juce::GroupComponent::textColourId, text);
        setColour(juce::Slider::thumbColourId, theme::accent);
        setColour(juce::Slider::trackColourId, theme::accent);
        setColour(juce::Slider::backgroundColourId, theme::line);
        setColour(juce::Slider::textBoxTextColourId, text);
        setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour(juce::Slider::textBoxHighlightColourId, theme::line);
    }
    juce::Font getComboBoxFont(juce::ComboBox&) override { return juce::Font(juce::FontOptions(18.f)); }
    juce::Font getPopupMenuFont() override { return juce::Font(juce::FontOptions(18.f)); }
    juce::Font getTextButtonFont(juce::TextButton&, int) override { return juce::Font(juce::FontOptions(16.f)); }
    juce::Label* createSliderTextBox(juce::Slider& slider) override {
        auto* label = juce::LookAndFeel_V4::createSliderTextBox(slider);
        label->setFont(juce::Font(juce::FontOptions(18.f)));
        if (slider.getSliderStyle() == juce::Slider::LinearVertical) {
            label->setFont(juce::Font(juce::FontOptions(13.0f)));
            label->setBorderSize(juce::BorderSize<int>(0));
        }
        return label;
    }
    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float position, float start, float end, juce::Slider& slider) override {
        auto bounds = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
            static_cast<float>(width), static_cast<float>(height)).reduced(7.0f);
        const float r = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto c = bounds.getCentre();
        const float angle = start + position * (end - start);
        auto arc = [&](float limit, juce::Colour colour) {
            juce::Path path;
            path.addCentredArc(c.x, c.y, r, r, 0, start, limit, true);
            g.setColour(colour);
            g.strokePath(path, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));
        };
        arc(end, theme::line);
        arc(angle, theme::accent);
        auto knob = juce::Rectangle<float>((r - 6) * 2, (r - 6) * 2).withCentre(c);
        g.setColour(theme::ink.withAlpha(0.08f));
        g.fillEllipse(knob.translated(0, 2));
        g.setColour(slider.isMouseOverOrDragging() ? juce::Colour(0xff7562a2) : theme::accent);
        g.fillEllipse(knob);
        if (slider.hasKeyboardFocus(true)) {
            g.setColour(theme::accent);
            g.drawEllipse(knob.expanded(3), 1.5f);
        }
        juce::Path marker;
        marker.addRoundedRectangle(-1.2f, -r + 11, 2.4f, r * 0.32f, 1.2f);
        g.setColour(slider.isMouseOverOrDragging() ? juce::Colours::white : theme::surface);
        g.fillPath(marker, juce::AffineTransform::rotation(angle).translated(c.x, c.y));
    }
    void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                              const juce::Colour& colour, bool over, bool down) override {
        auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
        const auto id = button.getComponentID();
        const float alpha = button.isEnabled() ? 1.0f : 0.35f;
        if (id == "footswitch") {
            auto circle = bounds.withSizeKeepingCentre(45, 45);
            g.setColour(theme::line);
            g.fillRect(circle);
            g.setColour(theme::muted);
            g.drawRect(circle, 1.0f);
            auto cap = circle.reduced(down ? 10.0f : 7.0f);
            g.setColour(over ? juce::Colour(0xffb3a7d0) : juce::Colour(0xffa49ac2));
            g.fillRect(cap);
            g.setColour(theme::muted); g.drawRect(cap, 1.0f);
            if (button.hasKeyboardFocus(true)) {
                g.setColour(theme::accent); g.drawRect(circle.expanded(3), 2.0f);
            }
            return;
        }
        const bool secondary = id == "secondary" || id == "power";
        auto fill = secondary ? theme::surface : colour;
        if (id == "power" && button.getToggleState()) fill = juce::Colour(0xffd8d0eb);
        g.setColour(fill.withMultipliedBrightness(down ? 0.85f : over ? 1.16f : 1).withAlpha(alpha));
        g.fillRect(bounds);
        if (secondary || button.hasKeyboardFocus(true)) {
            g.setColour((button.hasKeyboardFocus(true) ? theme::accent : theme::line).withAlpha(alpha));
            g.drawRect(bounds, 1.0f);
        }
    }
};
} // namespace porto
