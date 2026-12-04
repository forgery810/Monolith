#include "PluginEditor.h"
#include "DSP/DspUtils.h"
#include <cmath>

namespace monolith {

MonolithAudioProcessorEditor::MonolithAudioProcessorEditor(MonolithAudioProcessor& p)
    : AudioProcessorEditor(&p),
      proc(p),
      aPitchKnob(p.getApvts(), p.getModMatrix(), ParamID::aPitch, "PITCH", ModTarget::APitch),
      aFineKnob(p.getApvts(), p.getModMatrix(), ParamID::aFine, "FINE", ModTarget::AFine),
      aLevelKnob(p.getApvts(), p.getModMatrix(), ParamID::aLevel, "LEVEL", ModTarget::ALevel),
      aToneKnob(p.getApvts(), p.getModMatrix(), ParamID::aTone, "TONE", ModTarget::ATone),
      aTextureKnob(p.getApvts(), p.getModMatrix(), ParamID::aTexture, "TEXTURE", ModTarget::ATexture),
      morphPad(p.getApvts(), p.getModMatrix()),
      lissajousScope(p.getScopeFifo()),
      waterfallSpec(p.getWaterfallFifo()),
      bPitchKnob(p.getApvts(), p.getModMatrix(), ParamID::bPitch, "PITCH", ModTarget::BPitch),
      bFineKnob(p.getApvts(), p.getModMatrix(), ParamID::bFine, "FINE", ModTarget::BFine),
      bLevelKnob(p.getApvts(), p.getModMatrix(), ParamID::bLevel, "LEVEL", ModTarget::BLevel),
      bToneKnob(p.getApvts(), p.getModMatrix(), ParamID::bTone, "TONE", ModTarget::BTone),
      bTextureKnob(p.getApvts(), p.getModMatrix(), ParamID::bTexture, "TEXTURE", ModTarget::BTexture),
      unisonDetuneKnob(p.getApvts(), p.getModMatrix(), ParamID::unisonDetune, "DETUNE", ModTarget::UnisonDetune),
      stereoSpreadKnob(p.getApvts(), p.getModMatrix(), ParamID::stereoSpread, "SPREAD", ModTarget::StereoSpread),
      analogDriftKnob(p.getApvts(), p.getModMatrix(), ParamID::analogDrift, "DRIFT", ModTarget::AnalogDrift),
      droneRootKnob(p.getApvts(), p.getModMatrix(), ParamID::droneRoot, "ROOT"),
      ampAttackKnob(p.getApvts(), p.getModMatrix(), ParamID::ampAttack, "ATTACK"),
      ampReleaseKnob(p.getApvts(), p.getModMatrix(), ParamID::ampRelease, "RELEASE"),
      inputGainKnob(p.getApvts(), p.getModMatrix(), ParamID::inputGain, "IN GAIN"),
      masterGainKnob(p.getApvts(), p.getModMatrix(), ParamID::masterGain, "MASTER"),
      specSmearKnob(p.getApvts(), p.getModMatrix(), ParamID::specSmear, "SMEAR", ModTarget::SpecSmear),
      specShiftKnob(p.getApvts(), p.getModMatrix(), ParamID::specShift, "FORMANT", ModTarget::SpecShift),
      specTiltKnob(p.getApvts(), p.getModMatrix(), ParamID::specTilt, "TILT", ModTarget::SpecTilt),
      specMixKnob(p.getApvts(), p.getModMatrix(), ParamID::specMix, "MIX", ModTarget::SpecMix),
      tapeWowKnob(p.getApvts(), p.getModMatrix(), ParamID::tapeWow, "WOW/FLT", ModTarget::TapeWow),
      tapeWearKnob(p.getApvts(), p.getModMatrix(), ParamID::tapeWear, "WEAR", ModTarget::TapeWear),
      tapeSatKnob(p.getApvts(), p.getModMatrix(), ParamID::tapeSat, "BIAS SAT", ModTarget::TapeSat),
      tapeDecimateKnob(p.getApvts(), p.getModMatrix(), ParamID::tapeDecimate, "DECIMATE", ModTarget::TapeDecimate),
      flt1CutKnob(p.getApvts(), p.getModMatrix(), ParamID::flt1Cutoff, "F1 CUT", ModTarget::Flt1Cutoff),
      flt1ResKnob(p.getApvts(), p.getModMatrix(), ParamID::flt1Res, "F1 RES", ModTarget::Flt1Res),
      flt2CutKnob(p.getApvts(), p.getModMatrix(), ParamID::flt2Cutoff, "F2 CUT", ModTarget::Flt2Cutoff),
      flt2ResKnob(p.getApvts(), p.getModMatrix(), ParamID::flt2Res, "F2 RES", ModTarget::Flt2Res),
      fltDriveKnob(p.getApvts(), p.getModMatrix(), ParamID::fltDrive, "DRIVE", ModTarget::FltDrive),
      revSizeKnob(p.getApvts(), p.getModMatrix(), ParamID::revSize, "SIZE", ModTarget::RevSize),
      revDecayKnob(p.getApvts(), p.getModMatrix(), ParamID::revDecay, "DECAY", ModTarget::RevDecay),
      revDampKnob(p.getApvts(), p.getModMatrix(), ParamID::revDamp, "DAMP", ModTarget::RevDamp),
      revShimmerKnob(p.getApvts(), p.getModMatrix(), ParamID::revShimmer, "LOOPER", ModTarget::RevShimmer),
      revMixKnob(p.getApvts(), p.getModMatrix(), ParamID::revMix, "MIX", ModTarget::RevMix),
      modPanel(p.getApvts(), p.getModBank(), p.getModMatrix()),
      modDrawer(p.getModMatrix()),
      sceneBar(p)
{
    lnf.applyTheme(proc.getUiTheme());
    waterfallSpec.refreshTheme();
    setLookAndFeel(&lnf);

    auto& apvts = proc.getApvts();

    // Header
    presetPrevBtn.onClick = [this]() { stepPreset(-1); };
    presetNextBtn.onClick = [this]() { stepPreset(1); };
    presetSaveBtn.onClick = [this]() { openSavePresetChooser(); };
    presetInitBtn.onClick = [this]() {
        proc.loadFactoryPreset(1);
        refreshPresetList();
        cachedFxOrder = proc.getFxOrder();
        layoutLowerDeck();
        sceneBar.tick();
        modDrawer.rebuildRows();
        repaint();
    };
    undoBtn.onClick = [this]() {
        if (proc.getUndoManager().canUndo())
            proc.getUndoManager().undo();
    };
    redoBtn.onClick = [this]() {
        if (proc.getUndoManager().canRedo())
            proc.getUndoManager().redo();
    };
    panicBtn.setName("DANGER_TOGGLE");
    panicBtn.onClick = [this]() { proc.triggerPanic(); };

    presetBox.onChange = [this]() {
        const int idx = presetBox.getSelectedId() - 1;
        if (idx < 0 || idx >= static_cast<int>(cachedPresets.size()))
            return;
        const auto& entry = cachedPresets[static_cast<size_t>(idx)];
        if (entry.isFactory)
            proc.loadFactoryPreset(entry.factoryId);
        else
            proc.loadUserPreset(entry.file);
        lastSyncedPresetName = proc.getCurrentPresetName();
        cachedFxOrder = proc.getFxOrder();
        layoutLowerDeck();
        sceneBar.tick();
        modDrawer.rebuildRows();
        repaint();
    };

    addAndMakeVisible(presetPrevBtn);
    addAndMakeVisible(presetBox);
    addAndMakeVisible(presetNextBtn);
    addAndMakeVisible(presetSaveBtn);
    addAndMakeVisible(presetInitBtn);
    addAndMakeVisible(undoBtn);
    addAndMakeVisible(redoBtn);
    addAndMakeVisible(panicBtn);
    refreshPresetList();

    voiceModeBox.addItemList(getVoiceModeChoices(), 1);
    addAndMakeVisible(voiceModeBox);
    voiceModeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamID::voiceMode, voiceModeBox);

    addAndMakeVisible(droneLatchBtn);
    droneLatchAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, ParamID::droneLatch, droneLatchBtn);

    tuningBox.addItemList(getTuningPresetChoices(), 1);
    addAndMakeVisible(tuningBox);
    tuningAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamID::tuningPreset, tuningBox);

    loadSclBtn.onClick = [this]() { openSclChooser(); };
    loadKbmBtn.onClick = [this]() { openKbmChooser(); };
    addAndMakeVisible(loadSclBtn);
    addAndMakeVisible(loadKbmBtn);

    scaleInfoLabel.setFont(ui::BrutalistLookAndFeel::monoFont(9.8f, false));
    scaleInfoLabel.setColour(juce::Label::textColourId, ui::Palette::textMuted);
    lastScaleSummary = proc.getTuning().getStatusSummary();
    scaleInfoLabel.setText(lastScaleSummary, juce::dontSendNotification);
    addAndMakeVisible(scaleInfoLabel);

    themeLabel.setFont(ui::BrutalistLookAndFeel::uiFont(9.5f, true));
    themeLabel.setColour(juce::Label::textColourId, ui::Palette::textMuted);
    themeLabel.setText("SCHEME", juce::dontSendNotification);
    themeLabel.setJustificationType(juce::Justification::centredLeft);
    addAndMakeVisible(themeLabel);

    themeBox.addItemList(ui::getThemeNames(), 1);
    themeBox.setSelectedId(proc.getUiTheme() + 1, juce::dontSendNotification);
    themeBox.onChange = [this]() {
        const int idx = std::max(0, themeBox.getSelectedId() - 1);
        proc.setUiTheme(idx);
        applyUiTheme(idx);
    };
    addAndMakeVisible(themeBox);

    auto initPowerBtn = [&](juce::ToggleButton& btn,
                            std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>& att,
                            const char* id, const juce::String& tip) {
        btn.setName("POWER_TOGGLE");
        btn.setTooltip(tip);
        addAndMakeVisible(btn);
        att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, id, btn);
    };

    initPowerBtn(aPowerBtn,    aPowerAtt,    ParamID::aEnabled,    "Enable / Bypass Engine A");
    initPowerBtn(bPowerBtn,    bPowerAtt,    ParamID::bEnabled,    "Enable / Bypass Engine B");
    initPowerBtn(specPowerBtn, specPowerAtt, ParamID::specEnabled, "Enable / Bypass Spectral Processor");
    initPowerBtn(tapePowerBtn, tapePowerAtt, ParamID::tapeEnabled, "Enable / Bypass Tape & Mechanical Wear");
    initPowerBtn(fltPowerBtn,  fltPowerAtt,  ParamID::fltEnabled,  "Enable / Bypass Dual Filter Matrix");
    initPowerBtn(revPowerBtn,  revPowerAtt,  ParamID::revEnabled,  "Enable / Bypass Abyssal FDN Reverb");

    // Layer A
    aAlgoBox.addItemList(getEngineAlgoChoices(), 1);
    addAndMakeVisible(aAlgoBox);
    aAlgoAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamID::aAlgo, aAlgoBox);

    // Central Morph & Scopes
    addAndMakeVisible(morphPad);
    morphModeBox.addItemList(getMorphModeChoices(), 1);
    addAndMakeVisible(morphModeBox);
    morphModeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamID::morphMode, morphModeBox);
    addAndMakeVisible(lissajousScope);
    addAndMakeVisible(waterfallSpec);

    // Layer B
    bAlgoBox.addItemList(getEngineAlgoChoices(), 1);
    addAndMakeVisible(bAlgoBox);
    bAlgoAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamID::bAlgo, bAlgoBox);

    // Spectral Freeze
    specFreezeBtn.setName("DANGER_TOGGLE");
    addAndMakeVisible(specFreezeBtn);
    specFreezeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, ParamID::specFreeze, specFreezeBtn);

    // Filter Combos
    fltTopoBox.addItemList(getFilterTopologyChoices(), 1);
    addAndMakeVisible(fltTopoBox);
    fltTopoAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamID::fltTopology, fltTopoBox);

    flt1TypeBox.addItemList(getFilterTypeChoices(), 1);
    addAndMakeVisible(flt1TypeBox);
    flt1TypeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamID::flt1Type, flt1TypeBox);

    flt2TypeBox.addItemList(getFilterTypeChoices(), 1);
    addAndMakeVisible(flt2TypeBox);
    flt2TypeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamID::flt2Type, flt2TypeBox);

    // Reverb Loop Pitch
    revLoopPitchBox.addItemList(getLoopPitchChoices(), 1);
    addAndMakeVisible(revLoopPitchBox);
    revLoopPitchAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamID::revLoopPitch, revLoopPitchBox);

    allKnobs = {
        &aPitchKnob, &aFineKnob, &aLevelKnob, &aToneKnob, &aTextureKnob,
        &bPitchKnob, &bFineKnob, &bLevelKnob, &bToneKnob, &bTextureKnob,
        &unisonDetuneKnob, &stereoSpreadKnob, &analogDriftKnob, &droneRootKnob,
        &ampAttackKnob, &ampReleaseKnob, &inputGainKnob, &masterGainKnob,
        &specSmearKnob, &specShiftKnob, &specTiltKnob, &specMixKnob,
        &tapeWowKnob, &tapeWearKnob, &tapeSatKnob, &tapeDecimateKnob,
        &flt1CutKnob, &flt1ResKnob, &flt2CutKnob, &flt2ResKnob, &fltDriveKnob,
        &revSizeKnob, &revDecayKnob, &revDampKnob, &revShimmerKnob, &revMixKnob
    };
    for (auto* k : allKnobs)
        addAndMakeVisible(k);

    // Bottom Panels & Overlay Drawer
    modPanel.onToggleDrawer = [this]() {
        const bool nextVis = !modDrawer.isVisible();
        if (nextVis)
            modDrawer.rebuildRows();
        modDrawer.setVisible(nextVis);
        modDrawer.toFront(true);
    };
    addAndMakeVisible(modPanel);

    modDrawer.onCloseRequested = [this]() {
        modDrawer.setVisible(false);
    };
    addChildComponent(modDrawer);

    addAndMakeVisible(sceneBar);

    updateSectionVisualStates();
    cachedFxOrder = proc.getFxOrder();

    setWantsKeyboardFocus(true);
    setResizable(true, true);
    setResizeLimits(1140, 720, 1920, 1200);
    setSize(1360, 840);

    startTimerHz(24);
}

MonolithAudioProcessorEditor::~MonolithAudioProcessorEditor() {
    stopTimer();
    setLookAndFeel(nullptr);
}

void MonolithAudioProcessorEditor::openSclChooser() {
    activeFileChooser = std::make_unique<juce::FileChooser>(
        "Load Scala Tuning File (.scl)", juce::File{}, "*.scl");
    activeFileChooser->launchAsync(
        juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this](const juce::FileChooser& chooser) {
            const auto file = chooser.getResult();
            if (file.existsAsFile()) {
                if (proc.getTuning().loadSclFile(file.getFullPathName().toStdString())) {
                    if (auto* p = proc.getApvts().getParameter(ParamID::tuningPreset))
                        p->setValueNotifyingHost(p->convertTo0to1(6.0f));
                    lastScaleSummary = proc.getTuning().getStatusSummary();
                    scaleInfoLabel.setText(lastScaleSummary, juce::dontSendNotification);
                }
            }
        });
}

void MonolithAudioProcessorEditor::openKbmChooser() {
    activeFileChooser = std::make_unique<juce::FileChooser>(
        "Load Scala Keyboard Mapping (.kbm)", juce::File{}, "*.kbm");
    activeFileChooser->launchAsync(
        juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this](const juce::FileChooser& chooser) {
            const auto file = chooser.getResult();
            if (file.existsAsFile()) {
                if (proc.getTuning().loadKbmFile(file.getFullPathName().toStdString())) {
                    lastScaleSummary = proc.getTuning().getStatusSummary();
                    scaleInfoLabel.setText(lastScaleSummary, juce::dontSendNotification);
                }
            }
        });
}

void MonolithAudioProcessorEditor::refreshPresetList() {
    cachedPresets = proc.getPresetList();
    presetBox.clear(juce::dontSendNotification);

    const juce::String curName = proc.getCurrentPresetName();
    int selectedId = 0;
    for (int i = 0; i < static_cast<int>(cachedPresets.size()); ++i) {
        const auto& entry = cachedPresets[static_cast<size_t>(i)];
        const juce::String label = entry.isFactory ? entry.name : ("[U] " + entry.name);
        presetBox.addItem(label, i + 1);
        if (entry.name == curName)
            selectedId = i + 1;
    }
    if (selectedId > 0)
        presetBox.setSelectedId(selectedId, juce::dontSendNotification);
    else
        presetBox.setText(curName, juce::dontSendNotification);

    lastSyncedPresetName = curName;
}

void MonolithAudioProcessorEditor::stepPreset(int delta) {
    refreshPresetList();
    if (cachedPresets.empty())
        return;

    const int count = static_cast<int>(cachedPresets.size());
    int curIdx = presetBox.getSelectedId() - 1;
    if (curIdx < 0)
        curIdx = 0;
    else
        curIdx = (curIdx + delta + count) % count;

    presetBox.setSelectedId(curIdx + 1, juce::sendNotificationSync);
}

void MonolithAudioProcessorEditor::openSavePresetChooser() {
    const auto dir = proc.getUserPresetDirectory();
    const auto initialFile = dir.getChildFile(proc.getCurrentPresetName() + ".monolith");
    activeFileChooser = std::make_unique<juce::FileChooser>(
        "Save Monolith Preset (.monolith)", initialFile, "*.monolith");
    activeFileChooser->launchAsync(
        juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
            | juce::FileBrowserComponent::warnAboutOverwriting,
        [this](const juce::FileChooser& chooser) {
            const auto file = chooser.getResult();
            if (file != juce::File{}) {
                if (proc.saveUserPreset(file))
                    refreshPresetList();
            }
        });
}

bool MonolithAudioProcessorEditor::keyPressed(const juce::KeyPress& key) {
    const auto mods = key.getModifiers();
    if (mods.isCommandDown()) {
        const int ch = key.getKeyCode();
        if (ch == 'Z' || ch == 'z') {
            if (mods.isShiftDown()) {
                if (proc.getUndoManager().canRedo()) {
                    proc.getUndoManager().redo();
                    return true;
                }
            } else if (proc.getUndoManager().canUndo()) {
                proc.getUndoManager().undo();
                return true;
            }
        } else if (ch == 'Y' || ch == 'y') {
            if (proc.getUndoManager().canRedo()) {
                proc.getUndoManager().redo();
                return true;
            }
        }
    }
    return false;
}

void MonolithAudioProcessorEditor::updateSectionVisualStates() {
    const bool aOn    = aPowerBtn.getToggleState();
    const bool bOn    = bPowerBtn.getToggleState();
    const bool specOn = specPowerBtn.getToggleState();
    const bool tapeOn = tapePowerBtn.getToggleState();
    const bool fltOn  = fltPowerBtn.getToggleState();
    const bool revOn  = revPowerBtn.getToggleState();

    const bool changed = (aOn != prevAOn) || (bOn != prevBOn) || (specOn != prevSpecOn)
                      || (tapeOn != prevTapeOn) || (fltOn != prevFltOn) || (revOn != prevRevOn);

    prevAOn = aOn; prevBOn = bOn; prevSpecOn = specOn;
    prevTapeOn = tapeOn; prevFltOn = fltOn; prevRevOn = revOn;

    auto setAlphaList = [](float alpha, std::initializer_list<juce::Component*> comps) {
        for (auto* c : comps)
            c->setAlpha(alpha);
    };

    setAlphaList(aOn ? 1.0f : 0.42f, { &aAlgoBox, &aPitchKnob, &aFineKnob, &aLevelKnob, &aToneKnob, &aTextureKnob });
    setAlphaList(bOn ? 1.0f : 0.42f, { &bAlgoBox, &bPitchKnob, &bFineKnob, &bLevelKnob, &bToneKnob, &bTextureKnob });
    setAlphaList(specOn ? 1.0f : 0.42f, { &specFreezeBtn, &specSmearKnob, &specShiftKnob, &specTiltKnob, &specMixKnob });
    setAlphaList(tapeOn ? 1.0f : 0.42f, { &tapeWowKnob, &tapeWearKnob, &tapeSatKnob, &tapeDecimateKnob });
    setAlphaList(fltOn ? 1.0f : 0.42f, { &fltTopoBox, &flt1TypeBox, &flt2TypeBox, &flt1CutKnob, &flt1ResKnob, &flt2CutKnob, &flt2ResKnob, &fltDriveKnob });
    setAlphaList(revOn ? 1.0f : 0.42f, { &revLoopPitchBox, &revSizeKnob, &revDecayKnob, &revDampKnob, &revShimmerKnob, &revMixKnob });

    if (changed)
        repaint();
}

void MonolithAudioProcessorEditor::applyUiTheme(int themeIndex) {
    lnf.applyTheme(themeIndex);
    sendLookAndFeelChange();

    scaleInfoLabel.setColour(juce::Label::textColourId, ui::Palette::textMuted);
    themeLabel.setColour(juce::Label::textColourId, ui::Palette::textMuted);
    lissajousScope.resetCanvas();
    waterfallSpec.refreshTheme();
    modDrawer.rebuildRows();
    sceneBar.refreshTheme();
    repaint();
}

void MonolithAudioProcessorEditor::timerCallback() {
    if (proc.getUiTheme() != lnf.getCurrentTheme()) {
        const int t = proc.getUiTheme();
        themeBox.setSelectedId(t + 1, juce::dontSendNotification);
        applyUiTheme(t);
    }

    const auto procOrder = proc.getFxOrder();
    if (!dragStarted && procOrder != cachedFxOrder) {
        cachedFxOrder = procOrder;
        layoutLowerDeck();
        repaint(lowerDeckBounds);
    }

    updateSectionVisualStates();

    for (auto* k : allKnobs)
        k->refreshTelemetry();

    morphPad.refreshTelemetry();
    lissajousScope.tick();
    waterfallSpec.tick();
    modPanel.tick();
    sceneBar.tick();

    const juce::String curScale = proc.getTuning().getStatusSummary();
    if (curScale != lastScaleSummary) {
        lastScaleSummary = curScale;
        scaleInfoLabel.setText(curScale, juce::dontSendNotification);
    }

    if (proc.getCurrentPresetName() != lastSyncedPresetName)
        refreshPresetList();

    undoBtn.setEnabled(proc.getUndoManager().canUndo());
    redoBtn.setEnabled(proc.getUndoManager().canRedo());

    repaint(headerBounds);
}

void MonolithAudioProcessorEditor::paint(juce::Graphics& g) {
    g.fillAll(ui::Palette::obsidian);

    // Header bar
    {
        auto hb = headerBounds.toFloat();
        g.setColour(ui::Palette::headerBg);
        g.fillRect(hb);
        g.setColour(ui::Palette::panelBorder);
        g.drawRect(hb, 1.0f);

        auto logoBox = hb.reduced(10.0f, 9.0f).removeFromLeft(26.0f);
        ui::BrutalistLookAndFeel::drawTechGlyph(g, logoBox, ui::TechGlyph::MonolithLogo, ui::Palette::textPrimary);

        const float titleW = static_cast<float>(headerTitleWidth) - 42.0f;
        g.setFont(ui::BrutalistLookAndFeel::uiFont(14.5f, true));
        g.setColour(ui::Palette::textPrimary);
        g.drawText("MONOLITH // LAB-09", hb.withTrimmedLeft(42.0f).withWidth(titleW).removeFromTop(27.0f),
                   juce::Justification::bottomLeft, true);

        g.setFont(ui::BrutalistLookAndFeel::uiFont(8.8f, true));
        g.setColour(ui::Palette::textMuted);
        g.drawText("SPECTRAL DRONE WORKSTATION",
                   hb.withTrimmedLeft(42.0f).withWidth(titleW).withTrimmedTop(27.0f),
                   juce::Justification::topLeft, true);

        // 6-Voice Telemetry LEDs (hollow outlined idle, accent active)
        const uint32_t mask = proc.getActiveVoiceMask();
        auto vb = voiceLedStrip.toFloat();
        g.setFont(ui::BrutalistLookAndFeel::uiFont(9.5f, true));
        g.setColour(ui::Palette::textMuted);
        g.drawText("VOICES", vb.removeFromTop(14.0f), juce::Justification::centred, false);

        const float ledW = (vb.getWidth() - 10.0f) / 6.0f;
        for (int i = 0; i < 6; ++i) {
            const bool active = (mask >> static_cast<uint32_t>(i)) & 1u;
            auto led = juce::Rectangle<float>(vb.getX() + static_cast<float>(i) * (ledW + 2.0f),
                                              vb.getY() + 3.0f, ledW, 13.0f);
            g.setColour(active ? ui::Palette::accent : ui::Palette::bayDark);
            g.fillRect(led);
            g.setColour(active ? ui::Palette::accent : ui::Palette::panelBorder);
            g.drawRect(led, 0.9f);
        }

        // Peak Meter Telemetry (IN / OUT L / OUT R)
        auto mb = meterBarBounds.toFloat();
        auto drawMeter = [&](juce::Rectangle<float> r, const char* lbl, float linearPeak) {
            g.setColour(ui::Palette::bayDark);
            g.fillRect(r);
            const float db = 20.0f * std::log10(std::max(1.0e-4f, linearPeak));
            const float norm = dsp::clamp01((db + 60.0f) / 60.0f);
            const bool clipping = linearPeak > 0.94f;
            g.setColour(clipping ? ui::Palette::oxideRed : ui::Palette::accent.withAlpha(0.85f));
            g.fillRect(r.reduced(1.5f).withWidth((r.getWidth() - 3.0f) * norm));
            g.setColour(clipping ? ui::Palette::oxideRed : ui::Palette::panelBorder);
            g.drawRect(r, 0.9f);
            g.setFont(ui::BrutalistLookAndFeel::uiFont(8.8f, true));
            g.setColour(ui::Palette::textPrimary);
            g.drawText(lbl, r.reduced(3.0f, 0.0f), juce::Justification::centredLeft, false);
        };
        const float rowH = (mb.getHeight() - 4.0f) / 3.0f;
        drawMeter(mb.removeFromTop(rowH), "IN", proc.getInPeak());
        mb.removeFromTop(2.0f);
        drawMeter(mb.removeFromTop(rowH), "L", proc.getOutPeakL());
        mb.removeFromTop(2.0f);
        drawMeter(mb, "R", proc.getOutPeakR());
    }

    // Upper Deck Frames
    ui::BrutalistLookAndFeel::drawPanelFrame(g, panelABounds.toFloat(),     "ENGINE A // GENERATOR", ui::TechGlyph::LayerA, false, prevAOn);
    ui::BrutalistLookAndFeel::drawPanelFrame(g, panelMorphBounds.toFloat(), "CROSS-MORPH & HYDROPHONE TELEMETRY", ui::TechGlyph::MorphCore, true, true);
    ui::BrutalistLookAndFeel::drawPanelFrame(g, panelBBounds.toFloat(),     "ENGINE B // GENERATOR", ui::TechGlyph::LayerB, false, prevBOn);
    ui::BrutalistLookAndFeel::drawPanelFrame(g, panelVoiceBounds.toFloat(), "VOICING & OUTPUT", ui::TechGlyph::MonolithLogo, false, true);

    // Lower Deck Frames (in dynamic audio signal-flow order)
    for (int slot = 0; slot < 4; ++slot) {
        const int stage = cachedFxOrder[static_cast<size_t>(slot)];
        const bool dragHovered = (hoveredFxStage == stage || draggingFxStage == stage);
        switch (static_cast<FxStage>(stage)) {
            case FxStage::Spectral:
                ui::BrutalistLookAndFeel::drawPanelFrame(g, panelSpecBounds.toFloat(), "SPECTRAL FREEZE & SMEAR", ui::TechGlyph::Spectral, false, prevSpecOn, slot + 1, dragHovered);
                break;
            case FxStage::Tape:
                ui::BrutalistLookAndFeel::drawPanelFrame(g, panelTapeBounds.toFloat(), "TAPE & MECHANICAL WEAR", ui::TechGlyph::Tape, false, prevTapeOn, slot + 1, dragHovered);
                break;
            case FxStage::Filter:
                ui::BrutalistLookAndFeel::drawPanelFrame(g, panelFilterBounds.toFloat(), "DUAL FILTER MATRIX", ui::TechGlyph::Filter, false, prevFltOn, slot + 1, dragHovered);
                break;
            case FxStage::Reverb:
                ui::BrutalistLookAndFeel::drawPanelFrame(g, panelReverbBounds.toFloat(), "ABYSSAL FDN & LOOPER", ui::TechGlyph::Reverb, false, prevRevOn, slot + 1, dragHovered);
                break;
            default:
                break;
        }
    }

    // Signal-flow directional chevrons between adjacent FX panels
    if (!lowerDeckBounds.isEmpty()) {
        const float cy = static_cast<float>(lowerDeckBounds.getY()) + 13.0f;
        g.setColour(draggingFxStage >= 0 ? ui::Palette::accent : ui::Palette::textMuted);
        for (int slot = 0; slot < 3; ++slot) {
            const auto leftRect  = getFxPanelBounds(cachedFxOrder[static_cast<size_t>(slot)]);
            const auto rightRect = getFxPanelBounds(cachedFxOrder[static_cast<size_t>(slot + 1)]);
            const float cx = 0.5f * static_cast<float>(leftRect.getRight() + rightRect.getX());
            juce::Path chev;
            chev.startNewSubPath(cx - 2.6f, cy - 4.0f);
            chev.lineTo(cx + 2.6f, cy);
            chev.lineTo(cx - 2.6f, cy + 4.0f);
            g.strokePath(chev, juce::PathStrokeType(1.35f));
        }
    }
}

void MonolithAudioProcessorEditor::paintOverChildren(juce::Graphics& g) {
    if (dragStarted && draggingFxStage >= 0 && !modDrawer.isVisible()) {
        const auto activeBounds = getFxPanelBounds(draggingFxStage).toFloat();
        g.setColour(ui::Palette::accent);
        g.drawRect(activeBounds, 2.0f);

        int slotNum = 1;
        for (int i = 0; i < 4; ++i) {
            if (cachedFxOrder[static_cast<size_t>(i)] == draggingFxStage) {
                slotNum = i + 1;
                break;
            }
        }

        const int clampedX = std::max(lowerDeckBounds.getX() + 68,
                                      std::min(lowerDeckBounds.getRight() - 68, dragCurrentX));
        auto tagRect = juce::Rectangle<float>(static_cast<float>(clampedX - 66),
                                              static_cast<float>(lowerDeckBounds.getY() + 2),
                                              132.0f, 22.0f);
        g.setColour(ui::Palette::activeFill.withAlpha(0.92f));
        g.fillRect(tagRect);
        g.setColour(ui::Palette::panelHighlight);
        g.drawRect(tagRect, 1.0f);

        g.setFont(ui::BrutalistLookAndFeel::monoFont(10.5f, true));
        g.setColour(ui::Palette::activeText);
        g.drawText("[" + juce::String(slotNum) + "] " + fxStageShortName(draggingFxStage),
                   tagRect, juce::Justification::centred, false);
    }
}

void MonolithAudioProcessorEditor::resized() {
    auto area = getLocalBounds().reduced(8);
    const int gap = 6;

    // 1. Header Bar (52px)
    headerBounds = area.removeFromTop(52);
    {
        auto hb = headerBounds.reduced(6, 5);
        const int spare = std::max(0, hb.getWidth() - 1112);
        headerTitleWidth = 194 + std::min(22, spare / 7);
        hb.removeFromLeft(headerTitleWidth); // logo & title space
        hb.removeFromLeft(4);

        // 2-row Preset Browser + Undo/Redo cluster
        const int presetW = 196 + std::min(44, spare / 4);
        auto presetCol = hb.removeFromLeft(presetW);
        auto presetTop = presetCol.removeFromTop(22);
        presetPrevBtn.setBounds(presetTop.removeFromLeft(20));
        presetTop.removeFromLeft(2);
        presetNextBtn.setBounds(presetTop.removeFromRight(20));
        presetTop.removeFromRight(2);
        presetBox.setBounds(presetTop);
        presetCol.removeFromTop(2);
        const int btnW = (presetCol.getWidth() - 6) / 4;
        presetSaveBtn.setBounds(presetCol.removeFromLeft(btnW));
        presetCol.removeFromLeft(2);
        presetInitBtn.setBounds(presetCol.removeFromLeft(btnW));
        presetCol.removeFromLeft(2);
        undoBtn.setBounds(presetCol.removeFromLeft(btnW));
        presetCol.removeFromLeft(2);
        redoBtn.setBounds(presetCol);
        hb.removeFromLeft(6);

        const int vmW = 98 + std::min(14, spare / 10);
        voiceModeBox.setBounds(hb.removeFromLeft(vmW).withSizeKeepingCentre(vmW, 25));
        hb.removeFromLeft(4);
        const int dlW = 88 + std::min(12, spare / 12);
        droneLatchBtn.setBounds(hb.removeFromLeft(dlW).withSizeKeepingCentre(dlW, 25));
        hb.removeFromLeft(6);

        const int tunW = 178 + std::min(34, spare / 5);
        auto tuningCol = hb.removeFromLeft(tunW);
        auto tuningTop = tuningCol.removeFromTop(24);
        const int sclW = 32 + std::min(8, spare / 24);
        loadKbmBtn.setBounds(tuningTop.removeFromRight(sclW));
        tuningTop.removeFromRight(3);
        loadSclBtn.setBounds(tuningTop.removeFromRight(sclW));
        tuningTop.removeFromRight(3);
        tuningBox.setBounds(tuningTop);
        scaleInfoLabel.setBounds(tuningCol);

        hb.removeFromLeft(6);
        const int mtrW = 74 + std::min(22, spare / 8);
        meterBarBounds = hb.removeFromRight(mtrW);
        hb.removeFromRight(5);
        const int ledW = 78 + std::min(20, spare / 8);
        voiceLedStrip = hb.removeFromRight(ledW);
        hb.removeFromRight(5);
        const int pncW = 48 + std::min(8, spare / 16);
        panicBtn.setBounds(hb.removeFromRight(pncW).withSizeKeepingCentre(pncW, 25));
        hb.removeFromRight(5);

        const int thmW = 116 + std::min(24, spare / 7);
        auto themeCol = hb.removeFromRight(thmW);
        themeLabel.setBounds(themeCol.removeFromTop(14));
        themeBox.setBounds(themeCol.withHeight(24));
    }

    area.removeFromTop(gap);

    // Bottom fixed strips: SceneMorphBar (42px) + ModMatrixPanel (154px)
    sceneBar.setBounds(area.removeFromBottom(42));
    area.removeFromBottom(gap);
    modPanel.setBounds(area.removeFromBottom(154));
    area.removeFromBottom(gap);

    const int upperH = static_cast<int>(area.getHeight() * 0.585f);
    auto upperDeck = area.removeFromTop(upperH);
    area.removeFromTop(gap);
    lowerDeckBounds = area;

    auto placePowerBtn = [](juce::Rectangle<int> panel, juce::ToggleButton& btn) {
        btn.setBounds(panel.withHeight(26).removeFromRight(46).reduced(5, 4));
    };

    // Upper Deck
    {
        auto row = upperDeck;
        const int netW = row.getWidth() - gap * 3;
        const int wA = static_cast<int>(netW * 0.19f);
        const int wM = static_cast<int>(netW * 0.39f);
        const int wB = static_cast<int>(netW * 0.19f);

        panelABounds = row.removeFromLeft(wA);
        row.removeFromLeft(gap);
        panelMorphBounds = row.removeFromLeft(wM);
        row.removeFromLeft(gap);
        panelBBounds = row.removeFromLeft(wB);
        row.removeFromLeft(gap);
        panelVoiceBounds = row;

        placePowerBtn(panelABounds, aPowerBtn);
        placePowerBtn(panelBBounds, bPowerBtn);

        auto layoutEngine = [](juce::Rectangle<int> panel, juce::ComboBox& box,
                               ui::ModulatedKnob& k1, ui::ModulatedKnob& k2, ui::ModulatedKnob& k3,
                               ui::ModulatedKnob& k4, ui::ModulatedKnob& k5) {
            auto c = panel.withTrimmedTop(28).reduced(8, 6);
            box.setBounds(c.removeFromTop(25));
            c.removeFromTop(6);
            auto r1 = c.removeFromTop(c.getHeight() / 2);
            const int w3 = r1.getWidth() / 3;
            k1.setBounds(r1.removeFromLeft(w3));
            k2.setBounds(r1.removeFromLeft(w3));
            k3.setBounds(r1);

            c.removeFromTop(4);
            const int w2 = c.getWidth() / 2;
            k4.setBounds(c.removeFromLeft(w2));
            k5.setBounds(c);
        };

        layoutEngine(panelABounds, aAlgoBox, aPitchKnob, aFineKnob, aLevelKnob, aToneKnob, aTextureKnob);
        layoutEngine(panelBBounds, bAlgoBox, bPitchKnob, bFineKnob, bLevelKnob, bToneKnob, bTextureKnob);

        // Morph & Scopes Bay
        {
            auto c = panelMorphBounds.withTrimmedTop(28).reduced(8, 6);
            auto leftHalf = c.removeFromLeft(static_cast<int>(c.getWidth() * 0.49f));
            c.removeFromLeft(8);
            auto rightHalf = c;

            morphModeBox.setBounds(leftHalf.removeFromBottom(25));
            leftHalf.removeFromBottom(6);
            morphPad.setBounds(leftHalf);

            const int scopeH = (rightHalf.getHeight() - 6) / 2;
            lissajousScope.setBounds(rightHalf.removeFromTop(scopeH));
            rightHalf.removeFromTop(6);
            waterfallSpec.setBounds(rightHalf);
        }

        // Voicing & Output Bay (2 rows x 4 knobs)
        {
            auto c = panelVoiceBounds.withTrimmedTop(28).reduced(6, 6);
            auto r1 = c.removeFromTop(c.getHeight() / 2);
            c.removeFromTop(4);
            auto r2 = c;

            auto place4 = [](juce::Rectangle<int> rowRect, ui::ModulatedKnob& a, ui::ModulatedKnob& b,
                             ui::ModulatedKnob& cKnob, ui::ModulatedKnob& d) {
                const int w = rowRect.getWidth() / 4;
                a.setBounds(rowRect.removeFromLeft(w));
                b.setBounds(rowRect.removeFromLeft(w));
                cKnob.setBounds(rowRect.removeFromLeft(w));
                d.setBounds(rowRect);
            };
            place4(r1, unisonDetuneKnob, stereoSpreadKnob, analogDriftKnob, droneRootKnob);
            place4(r2, ampAttackKnob, ampReleaseKnob, inputGainKnob, masterGainKnob);
        }
    }

    // Lower Deck (arranged dynamically in cachedFxOrder)
    layoutLowerDeck();

    const int drawerW = std::min(760, getWidth() - 60);
    const int drawerH = 320;
    modDrawer.setBounds((getWidth() - drawerW) / 2,
                        modPanel.getY() - drawerH - 8,
                        drawerW,
                        drawerH);
}

juce::Rectangle<int> MonolithAudioProcessorEditor::getFxPanelBounds(int stage) const noexcept {
    switch (static_cast<FxStage>(stage)) {
        case FxStage::Spectral: return panelSpecBounds;
        case FxStage::Tape:     return panelTapeBounds;
        case FxStage::Filter:   return panelFilterBounds;
        case FxStage::Reverb:   return panelReverbBounds;
        default:                return {};
    }
}

void MonolithAudioProcessorEditor::layoutLowerDeck() {
    if (lowerDeckBounds.isEmpty())
        return;

    constexpr int lowerGap = 12;
    auto row = lowerDeckBounds;
    const int netW = row.getWidth() - lowerGap * 3;

    for (int slot = 0; slot < 4; ++slot) {
        const int stage = cachedFxOrder[static_cast<size_t>(slot)];
        int w = row.getWidth();
        if (slot < 3) {
            float weight = 0.25f;
            switch (static_cast<FxStage>(stage)) {
                case FxStage::Spectral: weight = 0.24f; break;
                case FxStage::Tape:     weight = 0.22f; break;
                case FxStage::Filter:   weight = 0.28f; break;
                case FxStage::Reverb:   weight = 0.26f; break;
                default:                break;
            }
            w = static_cast<int>(std::round(static_cast<float>(netW) * weight));
        }

        const auto slotBounds = (slot < 3) ? row.removeFromLeft(w) : row;
        if (slot < 3)
            row.removeFromLeft(lowerGap);

        switch (static_cast<FxStage>(stage)) {
            case FxStage::Spectral: panelSpecBounds   = slotBounds; break;
            case FxStage::Tape:     panelTapeBounds   = slotBounds; break;
            case FxStage::Filter:   panelFilterBounds = slotBounds; break;
            case FxStage::Reverb:   panelReverbBounds = slotBounds; break;
            default:                break;
        }
    }

    auto placePowerBtn = [](juce::Rectangle<int> panel, juce::ToggleButton& btn) {
        btn.setBounds(panel.withHeight(26).removeFromRight(46).reduced(5, 4));
    };

    placePowerBtn(panelSpecBounds, specPowerBtn);
    placePowerBtn(panelTapeBounds, tapePowerBtn);
    placePowerBtn(panelFilterBounds, fltPowerBtn);
    placePowerBtn(panelReverbBounds, revPowerBtn);

    // Spectral
    {
        auto c = panelSpecBounds.withTrimmedTop(28).reduced(6, 6);
        specFreezeBtn.setBounds(c.removeFromTop(25));
        c.removeFromTop(8);
        const int kw = c.getWidth() / 4;
        specSmearKnob.setBounds(c.removeFromLeft(kw));
        specShiftKnob.setBounds(c.removeFromLeft(kw));
        specTiltKnob.setBounds(c.removeFromLeft(kw));
        specMixKnob.setBounds(c);
    }

    // Tape
    {
        auto c = panelTapeBounds.withTrimmedTop(28).reduced(6, 6);
        c.removeFromTop(16);
        const int kw = c.getWidth() / 4;
        tapeWowKnob.setBounds(c.removeFromLeft(kw));
        tapeWearKnob.setBounds(c.removeFromLeft(kw));
        tapeSatKnob.setBounds(c.removeFromLeft(kw));
        tapeDecimateKnob.setBounds(c);
    }

    // Dual Filter Matrix
    {
        auto c = panelFilterBounds.withTrimmedTop(28).reduced(6, 6);
        auto topRow = c.removeFromTop(25);
        const int cw = (topRow.getWidth() - 8) / 3;
        fltTopoBox.setBounds(topRow.removeFromLeft(cw));
        topRow.removeFromLeft(4);
        flt1TypeBox.setBounds(topRow.removeFromLeft(cw));
        topRow.removeFromLeft(4);
        flt2TypeBox.setBounds(topRow);

        c.removeFromTop(8);
        const int kw = c.getWidth() / 5;
        flt1CutKnob.setBounds(c.removeFromLeft(kw));
        flt1ResKnob.setBounds(c.removeFromLeft(kw));
        flt2CutKnob.setBounds(c.removeFromLeft(kw));
        flt2ResKnob.setBounds(c.removeFromLeft(kw));
        fltDriveKnob.setBounds(c);
    }

    // Abyssal Reverb
    {
        auto c = panelReverbBounds.withTrimmedTop(28).reduced(6, 6);
        revLoopPitchBox.setBounds(c.removeFromTop(25));
        c.removeFromTop(8);
        const int kw = c.getWidth() / 5;
        revSizeKnob.setBounds(c.removeFromLeft(kw));
        revDecayKnob.setBounds(c.removeFromLeft(kw));
        revDampKnob.setBounds(c.removeFromLeft(kw));
        revShimmerKnob.setBounds(c.removeFromLeft(kw));
        revMixKnob.setBounds(c);
    }
}

int MonolithAudioProcessorEditor::hitTestFxTitleBar(juce::Point<int> pt) const noexcept {
    if (modDrawer.isVisible())
        return -1;

    for (int stage = 0; stage < 4; ++stage) {
        const auto titleArea = getFxPanelBounds(stage).withHeight(26).withTrimmedRight(48);
        if (titleArea.contains(pt))
            return stage;
    }
    return -1;
}

void MonolithAudioProcessorEditor::showFxOrderMenu(int stage) {
    int curSlot = -1;
    for (int i = 0; i < 4; ++i) {
        if (cachedFxOrder[static_cast<size_t>(i)] == stage) {
            curSlot = i;
            break;
        }
    }
    if (curSlot < 0)
        return;

    juce::PopupMenu menu;
    menu.addItem(1, "Move Left",  curSlot > 0);
    menu.addItem(2, "Move Right", curSlot < 3);
    menu.addSeparator();
    menu.addItem(3, "Reset Default Order (Spectral -> Tape -> Filter -> Reverb)", cachedFxOrder != kDefaultFxOrder);

    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this),
                       [safeThis = juce::Component::SafePointer<MonolithAudioProcessorEditor>(this), stage](int result) {
        if (!safeThis || result == 0)
            return;

        int slot = -1;
        for (int i = 0; i < 4; ++i) {
            if (safeThis->cachedFxOrder[static_cast<size_t>(i)] == stage) {
                slot = i;
                break;
            }
        }
        if (slot < 0)
            return;

        if (result == 1 && slot > 0) {
            std::swap(safeThis->cachedFxOrder[static_cast<size_t>(slot)],
                      safeThis->cachedFxOrder[static_cast<size_t>(slot - 1)]);
        } else if (result == 2 && slot < 3) {
            std::swap(safeThis->cachedFxOrder[static_cast<size_t>(slot)],
                      safeThis->cachedFxOrder[static_cast<size_t>(slot + 1)]);
        } else if (result == 3) {
            safeThis->cachedFxOrder = kDefaultFxOrder;
        } else {
            return;
        }

        safeThis->proc.setFxOrder(safeThis->cachedFxOrder);
        safeThis->layoutLowerDeck();
        safeThis->repaint(safeThis->lowerDeckBounds);
    });
}

void MonolithAudioProcessorEditor::mouseMove(const juce::MouseEvent& e) {
    const int hit = hitTestFxTitleBar(e.getPosition());
    if (hit != hoveredFxStage) {
        hoveredFxStage = hit;
        setMouseCursor(hit >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        repaint(lowerDeckBounds);
    }
}

void MonolithAudioProcessorEditor::mouseExit(const juce::MouseEvent&) {
    if (!dragStarted && draggingFxStage < 0 && hoveredFxStage >= 0) {
        hoveredFxStage = -1;
        setMouseCursor(juce::MouseCursor::NormalCursor);
        repaint(lowerDeckBounds);
    }
}

void MonolithAudioProcessorEditor::mouseDown(const juce::MouseEvent& e) {
    const int hit = hitTestFxTitleBar(e.getPosition());
    if (hit < 0)
        return;

    if (e.mods.isPopupMenu()) {
        showFxOrderMenu(hit);
        return;
    }

    draggingFxStage = hit;
    dragStartX      = e.x;
    dragCurrentX    = e.x;
    dragStarted     = false;
    setMouseCursor(juce::MouseCursor::DraggingHandCursor);
    repaint(lowerDeckBounds);
}

void MonolithAudioProcessorEditor::mouseDrag(const juce::MouseEvent& e) {
    if (draggingFxStage < 0)
        return;

    dragCurrentX = e.x;
    if (!dragStarted && std::abs(e.x - dragStartX) > 6)
        dragStarted = true;

    if (dragStarted) {
        int curSlot = -1;
        for (int i = 0; i < 4; ++i) {
            if (cachedFxOrder[static_cast<size_t>(i)] == draggingFxStage) {
                curSlot = i;
                break;
            }
        }

        if (curSlot >= 0) {
            if (curSlot > 0) {
                const auto leftBounds = getFxPanelBounds(cachedFxOrder[static_cast<size_t>(curSlot - 1)]);
                if (e.x < leftBounds.getCentreX() - 4) {
                    std::swap(cachedFxOrder[static_cast<size_t>(curSlot)],
                              cachedFxOrder[static_cast<size_t>(curSlot - 1)]);
                    proc.setFxOrder(cachedFxOrder);
                    layoutLowerDeck();
                }
            }
            if (curSlot < 3) {
                const auto rightBounds = getFxPanelBounds(cachedFxOrder[static_cast<size_t>(curSlot + 1)]);
                if (e.x > rightBounds.getCentreX() + 4) {
                    std::swap(cachedFxOrder[static_cast<size_t>(curSlot)],
                              cachedFxOrder[static_cast<size_t>(curSlot + 1)]);
                    proc.setFxOrder(cachedFxOrder);
                    layoutLowerDeck();
                }
            }
        }
        repaint(lowerDeckBounds);
    }
}

void MonolithAudioProcessorEditor::mouseUp(const juce::MouseEvent& e) {
    if (draggingFxStage < 0)
        return;

    draggingFxStage = -1;
    dragStarted     = false;
    hoveredFxStage  = hitTestFxTitleBar(e.getPosition());
    setMouseCursor(hoveredFxStage >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    repaint(lowerDeckBounds);
}

} // namespace monolith
