#pragma once

#include <JuceHeader.h>
#include "../Parameters.h"
#include "../DSP/ModulationMatrix.h"
#include "BrutalistLookAndFeel.h"
#include <deque>

namespace monolith::ui {

class MorphXYPad : public juce::Component,
                   public juce::DragAndDropTarget {
public:
    MorphXYPad(juce::AudioProcessorValueTreeState& apvts,
               dsp::ModulationMatrix& modMatrix);

    void paint(juce::Graphics& g) override;
    void refreshTelemetry();

    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;

    bool isInterestedInDragSource(const SourceDetails& dragSourceDetails) override;
    void itemDragEnter(const SourceDetails& dragSourceDetails) override;
    void itemDragExit(const SourceDetails& dragSourceDetails) override;
    void itemDropped(const SourceDetails& dragSourceDetails) override;

private:
    void updateFromMouse(juce::Point<float> pos);
    void showContextMenu();

    juce::AudioProcessorValueTreeState& apvts;
    dsp::ModulationMatrix& modMatrix;

    std::unique_ptr<juce::ParameterAttachment> attachX;
    std::unique_ptr<juce::ParameterAttachment> attachY;

    float baseX = 0.5f;
    float baseY = 0.35f;
    float modOffX = 0.0f;
    float modOffY = 0.0f;
    bool isDragging = false;
    bool isDragHover = false;

    std::deque<juce::Point<float>> trail;
};

} // namespace monolith::ui
