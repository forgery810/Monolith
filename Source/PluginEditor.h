#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "UI/BrutalistLookAndFeel.h"
#include "UI/ModulatedKnob.h"
#include "UI/MorphXYPad.h"
#include "UI/LissajousScope.h"
#include "UI/WaterfallSpectrogram.h"
#include "UI/ModMatrixPanel.h"
#include "UI/SceneMorphBar.h"

#include <array>
#include <memory>
#include <vector>

namespace monolith {

class MonolithAudioProcessorEditor : public juce::AudioProcessorEditor,
                                     public juce::DragAndDropContainer,
                                     private juce::Timer {
public:
    explicit MonolithAudioProcessorEditor(MonolithAudioProcessor& processor);
    ~MonolithAudioProcessorEditor() override;

    void paint(juce::Graphics& g) override;
    void paintOverChildren(juce::Graphics& g) override;
    void resized() override;
    void mouseMove(const juce::MouseEvent& e) override;
    void mouseExit(const juce::MouseEvent& e) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    void timerCallback() override;
    void openSclChooser();
    void openKbmChooser();
    void openSavePresetChooser();
    void refreshPresetList();
    void stepPreset(int delta);
    void updateSectionVisualStates();
    void applyUiTheme(int themeIndex);
    void layoutLowerDeck();
    juce::Rectangle<int> getFxPanelBounds(int stage) const noexcept;
    int  hitTestFxTitleBar(juce::Point<int> pt) const noexcept;
    void showFxOrderMenu(int stage);

    MonolithAudioProcessor& proc;
    ui::BrutalistLookAndFeel lnf;

    // Header Controls
    juce::TextButton presetPrevBtn { "<" };
    juce::ComboBox presetBox;
    juce::TextButton presetNextBtn { ">" };
    juce::TextButton presetSaveBtn { "SAVE" };
    juce::TextButton presetInitBtn { "INIT" };
    juce::TextButton undoBtn { "UNDO" };
    juce::TextButton redoBtn { "REDO" };
    juce::TextButton panicBtn { "PANIC" };
    std::vector<MonolithAudioProcessor::PresetEntry> cachedPresets;
    juce::String lastSyncedPresetName;

    juce::ComboBox voiceModeBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> voiceModeAtt;
    juce::ToggleButton droneLatchBtn { "DRONE LATCH" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> droneLatchAtt;
    juce::ComboBox tuningBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> tuningAtt;
    juce::TextButton loadSclBtn { ".SCL" };
    juce::TextButton loadKbmBtn { ".KBM" };
    juce::Label scaleInfoLabel;
    juce::Label themeLabel;
    juce::ComboBox themeBox;

    // Layer A
    juce::ToggleButton aPowerBtn;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> aPowerAtt;
    juce::ComboBox aAlgoBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> aAlgoAtt;
    ui::ModulatedKnob aPitchKnob, aFineKnob, aLevelKnob, aToneKnob, aTextureKnob;

    // Central Morph & Scopes
    ui::MorphXYPad morphPad;
    juce::ComboBox morphModeBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> morphModeAtt;
    ui::LissajousScope lissajousScope;
    ui::WaterfallSpectrogram waterfallSpec;

    // Layer B
    juce::ToggleButton bPowerBtn;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bPowerAtt;
    juce::ComboBox bAlgoBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> bAlgoAtt;
    ui::ModulatedKnob bPitchKnob, bFineKnob, bLevelKnob, bToneKnob, bTextureKnob;

    // Global Voice & Gain
    ui::ModulatedKnob unisonDetuneKnob, stereoSpreadKnob, analogDriftKnob, droneRootKnob;
    ui::ModulatedKnob ampAttackKnob, ampReleaseKnob, inputGainKnob, masterGainKnob;

    // Spectral Engine
    juce::ToggleButton specPowerBtn;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> specPowerAtt;
    juce::ToggleButton specFreezeBtn { "SPECTRAL FREEZE" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> specFreezeAtt;
    ui::ModulatedKnob specSmearKnob, specShiftKnob, specTiltKnob, specMixKnob;

    // Tape Degradation
    juce::ToggleButton tapePowerBtn;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> tapePowerAtt;
    ui::ModulatedKnob tapeWowKnob, tapeWearKnob, tapeSatKnob, tapeDecimateKnob;

    // Dual Filter Matrix
    juce::ToggleButton fltPowerBtn;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> fltPowerAtt;
    juce::ComboBox fltTopoBox, flt1TypeBox, flt2TypeBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> fltTopoAtt, flt1TypeAtt, flt2TypeAtt;
    ui::ModulatedKnob flt1CutKnob, flt1ResKnob, flt2CutKnob, flt2ResKnob, fltDriveKnob;

    // Abyssal Reverb
    juce::ToggleButton revPowerBtn;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> revPowerAtt;
    juce::ComboBox revLoopPitchBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> revLoopPitchAtt;
    ui::ModulatedKnob revSizeKnob, revDecayKnob, revDampKnob, revShimmerKnob, revMixKnob;

    // Bottom Modulation & Scene Performance
    ui::ModMatrixPanel modPanel;
    ui::ModMatrixDrawer modDrawer;
    ui::SceneMorphBar sceneBar;

    // Cached panel bounds for BrutalistLookAndFeel::drawPanelFrame
    juce::Rectangle<int> headerBounds;
    juce::Rectangle<int> panelABounds, panelMorphBounds, panelBBounds, panelVoiceBounds;
    juce::Rectangle<int> lowerDeckBounds;
    juce::Rectangle<int> panelSpecBounds, panelTapeBounds, panelFilterBounds, panelReverbBounds;
    juce::Rectangle<int> voiceLedStrip, meterBarBounds;
    int headerTitleWidth = 212;

    std::array<int, 4> cachedFxOrder { 0, 1, 2, 3 };
    int hoveredFxStage  = -1;
    int draggingFxStage = -1;
    int dragStartX      = 0;
    int dragCurrentX    = 0;
    bool dragStarted    = false;

    std::vector<ui::ModulatedKnob*> allKnobs;
    std::unique_ptr<juce::FileChooser> activeFileChooser;

    juce::String lastScaleSummary;
    bool prevAOn = true, prevBOn = true, prevSpecOn = true, prevTapeOn = true, prevFltOn = true, prevRevOn = true;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MonolithAudioProcessorEditor)
};

} // namespace monolith
