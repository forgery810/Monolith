#pragma once

#include <JuceHeader.h>
#include "../Parameters.h"
#include "../DSP/ModulationMatrix.h"
#include "BrutalistLookAndFeel.h"
#include <functional>

namespace monolith::ui {

class ModDepthMenuItem : public juce::PopupMenu::CustomComponent {
public:
    ModDepthMenuItem(dsp::ModulationMatrix& matrix,
                     int slotIndex,
                     const juce::String& label,
                     float initialDepth,
                     std::function<void()> onDepthChanged,
                     std::function<void()> onRemoved);

    void getIdealSize(int& idealWidth, int& idealHeight) override;
    void resized() override;
    void paint(juce::Graphics& g) override;

private:
    dsp::ModulationMatrix& modMatrix;
    int slot;
    juce::Label nameLabel;
    juce::Slider depthSlider;
    juce::TextButton removeBtn { "X" };
    std::function<void()> depthChangedCb;
    std::function<void()> removedCb;
};

class ModulatedKnob : public juce::Component,
                      public juce::DragAndDropTarget {
public:
    ModulatedKnob(juce::AudioProcessorValueTreeState& apvts,
                  dsp::ModulationMatrix& modMatrix,
                  const juce::String& paramId,
                  const juce::String& shortLabel,
                  ModTarget target = ModTarget::None);

    ~ModulatedKnob() override;

    void paint(juce::Graphics& g) override;
    void paintOverChildren(juce::Graphics& g) override;
    void resized() override;

    void refreshTelemetry();

    // DragAndDropTarget for modulator badge drag assignment
    bool isInterestedInDragSource(const SourceDetails& dragSourceDetails) override;
    void itemDragEnter(const SourceDetails& dragSourceDetails) override;
    void itemDragExit(const SourceDetails& dragSourceDetails) override;
    void itemDropped(const SourceDetails& dragSourceDetails) override;

private:
    void mouseDown(const juce::MouseEvent& e) override;
    void showContextMenu();
    juce::String formatCurrentValue() const;

    juce::AudioProcessorValueTreeState& apvts;
    dsp::ModulationMatrix& modMatrix;
    juce::String paramId;
    juce::String labelText;
    ModTarget modTarget;

    juce::Slider slider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;

    bool isDragHover = false;
    float cachedNegDepth = 0.0f;
    float cachedPosDepth = 0.0f;
    float cachedModOffset = 0.0f;
};

} // namespace monolith::ui
