#pragma once

#include <JuceHeader.h>
#include "../Parameters.h"
#include "../DSP/Modulators.h"
#include "../DSP/ModulationMatrix.h"
#include "BrutalistLookAndFeel.h"
#include "ModulatedKnob.h"
#include <array>
#include <deque>
#include <functional>

namespace monolith::ui {

class ModBadge : public juce::Component,
                 public juce::SettableTooltipClient {
public:
    ModBadge(ModSource src, const dsp::ModulatorBank& bank);

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;

private:
    ModSource source;
    const dsp::ModulatorBank& modBank;
    bool dragStarted = false;
};

class ChaosVisualizer : public juce::Component {
public:
    explicit ChaosVisualizer(const dsp::ModulatorBank& bank);
    void tick();
    void paint(juce::Graphics& g) override;

private:
    const dsp::ModulatorBank& modBank;
    std::deque<juce::Point<float>> points;
};

class TuringLeds : public juce::Component {
public:
    explicit TuringLeds(const dsp::ModulatorBank& bank);
    void paint(juce::Graphics& g) override;

private:
    const dsp::ModulatorBank& modBank;
};

class ModMatrixDrawer : public juce::Component {
public:
    explicit ModMatrixDrawer(dsp::ModulationMatrix& matrix);

    void rebuildRows();
    void paint(juce::Graphics& g) override;
    void resized() override;

    std::function<void()> onCloseRequested;

private:
    struct RowWidget : public juce::Component {
        RowWidget(dsp::ModulationMatrix& m, const dsp::ModRoute& r, std::function<void()> onChanged);
        void resized() override;
        void paint(juce::Graphics& g) override;

        dsp::ModulationMatrix& matrix;
        int slotIndex;
        juce::Label srcLabel;
        juce::Label tgtLabel;
        juce::Slider depthSlider;
        juce::TextButton delButton { "X" };
        std::function<void()> changedCb;
    };

    dsp::ModulationMatrix& modMatrix;
    juce::ComboBox addSourceBox;
    juce::ComboBox addTargetBox;
    juce::Slider addDepthSlider;
    juce::TextButton addBtn { "+ ROUTE" };
    juce::TextButton defaultsBtn { "DEFAULTS" };
    juce::TextButton clearBtn { "CLEAR" };
    juce::TextButton closeBtn { "CLOSE" };

    juce::Viewport viewport;
    juce::Component rowsContainer;
    juce::OwnedArray<RowWidget> rows;
};

class ModMatrixPanel : public juce::Component {
public:
    ModMatrixPanel(juce::AudioProcessorValueTreeState& apvts,
                   const dsp::ModulatorBank& modBank,
                   dsp::ModulationMatrix& modMatrix);

    void tick();
    void paint(juce::Graphics& g) override;
    void resized() override;

    std::function<void()> onToggleDrawer;

private:
    juce::AudioProcessorValueTreeState& apvts;
    const dsp::ModulatorBank& modBank;
    dsp::ModulationMatrix& modMatrix;

    // Modulator controls
    ModulatedKnob lfo1RateKnob;
    juce::ComboBox lfo1ShapeBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> lfo1ShapeAtt;

    ModulatedKnob lfo2RateKnob;
    juce::ComboBox lfo2ShapeBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> lfo2ShapeAtt;

    juce::ComboBox chaosTypeBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> chaosTypeAtt;
    ModulatedKnob chaosSpeedKnob;
    ChaosVisualizer chaosVis;

    ModulatedKnob turingRateKnob;
    ModulatedKnob turingLockKnob;
    ModulatedKnob turingSlewKnob;
    TuringLeds turingLeds;

    ModulatedKnob envAtkKnob;
    ModulatedKnob envRelKnob;
    juce::ComboBox envSrcBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> envSrcAtt;

    ModBadge badgeLfo1, badgeLfo2, badgeChaosX, badgeChaosY, badgeChaosZ, badgeTuring, badgeEnv, badgeMpe;
    juce::ToggleButton modPowerBtn;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> modPowerAtt;
    juce::TextButton matrixToggleBtn { "MATRIX [0]" };

    std::array<juce::Rectangle<int>, 6> cardBounds {};
    float lastMpeVal = -1.0f;
    bool lastModOn = true;
    int lastRouteCount = -1;
};

} // namespace monolith::ui
