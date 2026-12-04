#pragma once

#include <JuceHeader.h>
#include "../PluginProcessor.h"
#include "BrutalistLookAndFeel.h"
#include <array>

namespace monolith::ui {

class SceneMorphBar : public juce::Component {
public:
    explicit SceneMorphBar(MonolithAudioProcessor& processor);
    ~SceneMorphBar() override;

    void tick();
    void refreshTheme();
    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    void mouseDown(const juce::MouseEvent& e) override;
    void onSceneClicked(int index);
    void showSceneContextMenu(int index);
    void beginRenameScene(int index);
    void commitRenameScene(bool apply);
    void refreshSceneButtonLabels();

    MonolithAudioProcessor& proc;

    std::array<juce::TextButton, 4> sceneButtons;
    std::unique_ptr<juce::TextEditor> renameEditor;
    int renamingSceneIndex = -1;
    juce::ToggleButton captureButton { "CAPTURE" };
    juce::Slider morphSlider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> morphAttachment;
    juce::Label statusLabel;
};

} // namespace monolith::ui
