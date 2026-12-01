#pragma once

#include <JuceHeader.h>
#include "../PluginProcessor.h"
#include "BrutalistLookAndFeel.h"
#include <array>

namespace monolith::ui {

class SceneMorphBar : public juce::Component {
public:
    explicit SceneMorphBar(MonolithAudioProcessor& processor);

    void tick();
    void refreshTheme();
    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    void onSceneClicked(int index);

    MonolithAudioProcessor& proc;

    std::array<juce::TextButton, 4> sceneButtons;
    juce::ToggleButton captureButton { "CAPTURE" };
    juce::Slider morphSlider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> morphAttachment;
    juce::Label statusLabel;
};

} // namespace monolith::ui
