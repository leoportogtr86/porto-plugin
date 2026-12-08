#include "MainComponent.h"

class PortoApplication final : public juce::JUCEApplication {
public:
    const juce::String getApplicationName() override { return "Retro Board"; }
    const juce::String getApplicationVersion() override { return "0.1.0"; }
    void initialise(const juce::String&) override { window_ = std::make_unique<Window>(); }
    void shutdown() override { window_.reset(); }
    void systemRequestedQuit() override { quit(); }

private:
    // Preserve the rig's proportions while fitting the entire row to the window.
    class RigView final : public juce::Component {
    public:
        RigView() { addAndMakeVisible(rig_); }
        void resized() override {
            const float scale = std::min(static_cast<float>(getWidth()) / static_cast<float>(porto::MainComponent::rigWidth),
                                         static_cast<float>(getHeight()) / static_cast<float>(porto::MainComponent::rigHeight));
            const float x = (static_cast<float>(getWidth()) - porto::MainComponent::rigWidth * scale) * 0.5f;
            const float y = (static_cast<float>(getHeight()) - porto::MainComponent::rigHeight * scale) * 0.5f;
            rig_.setTransform(juce::AffineTransform::scale(scale).translated(x, y));
        }
        void paint(juce::Graphics& g) override { g.fillAll(juce::Colour(0xffdedde3)); }
    private:
        porto::MainComponent rig_;
    };
    class Window final : public juce::DocumentWindow {
    public:
        Window() : DocumentWindow("Retro Board", juce::Colour(0xffdedde3), allButtons) {
            setUsingNativeTitleBar(true);
            const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
            const int availableWidth = display != nullptr ? static_cast<int>(display->userBounds.getWidth()) - 48 : porto::MainComponent::rigWidth;
            const int availableHeight = display != nullptr ? static_cast<int>(display->userBounds.getHeight()) - 80 : porto::MainComponent::rigHeight;
            const int width = std::min(porto::MainComponent::rigWidth, availableWidth);
            const int height = std::min(porto::MainComponent::rigHeight, availableHeight);
            setContentOwned(new RigView(), false);
            setResizable(true, false);
            setResizeLimits(std::min(1000, width), std::min(696, height), 2240, 1560);
            setContentComponentSize(width, height);
            centreWithSize(getWidth(), getHeight());
            setVisible(true);
        }
        void closeButtonPressed() override {
            juce::JUCEApplication::getInstance()->systemRequestedQuit();
        }
    };
    std::unique_ptr<Window> window_;
};

START_JUCE_APPLICATION(PortoApplication)
