#include "ModMatrixPanel.h"
#include "../DSP/DspUtils.h"
#include <cmath>

namespace monolith::ui {

// ============================================================================
// ModBadge
// ============================================================================
ModBadge::ModBadge(ModSource src, const dsp::ModulatorBank& bank)
    : source(src), modBank(bank)
{
    setMouseCursor(juce::MouseCursor::DraggingHandCursor);
    setTooltip("Drag onto any knob or X/Y pad to assign " + juce::String(modSourceName(src)));
}

void ModBadge::paint(juce::Graphics& g) {
    auto b = getLocalBounds().toFloat().reduced(0.5f);
    const float cv = modBank.getUiValue(source);
    const float absCv = dsp::clamp01(std::abs(cv));

    g.setColour(Palette::bayDark);
    g.fillRect(b);

    // Live CV indicator fill bar along bottom
    const auto barCol = cv >= 0.0f ? Palette::accent : Palette::oxideRed;
    g.setColour(barCol.withAlpha(0.35f + 0.60f * absCv));
    g.fillRect(b.getX() + 1.0f, b.getBottom() - 3.0f, (b.getWidth() - 2.0f) * absCv, 2.0f);

    g.setColour(Palette::panelBorder);
    g.drawRect(b, 1.0f);

    g.setFont(BrutalistLookAndFeel::uiFont(9.8f, true));
    g.setColour(Palette::textPrimary);
    g.drawText(modSourceShort(source), b.withTrimmedBottom(2.0f), juce::Justification::centred, false);
}

void ModBadge::mouseDown(const juce::MouseEvent&) {
    dragStarted = false;
}

void ModBadge::mouseDrag(const juce::MouseEvent& e) {
    if (!dragStarted && e.getDistanceFromDragStart() > 3) {
        dragStarted = true;
        if (auto* dnd = juce::DragAndDropContainer::findParentDragContainerFor(this)) {
            const juce::String payload = "MONOLITH_MOD:" + juce::String(static_cast<int>(source));
            dnd->startDragging(payload, this);
        }
    }
}

// ============================================================================
// ChaosVisualizer
// ============================================================================
ChaosVisualizer::ChaosVisualizer(const dsp::ModulatorBank& bank)
    : modBank(bank)
{
}

void ChaosVisualizer::tick() {
    points.push_back({ modBank.getUiChaosX(), modBank.getUiChaosY() });
    while (points.size() > 70)
        points.pop_front();
    repaint();
}

void ChaosVisualizer::paint(juce::Graphics& g) {
    auto b = getLocalBounds().toFloat();
    g.setColour(Palette::bayDark);
    g.fillRect(b);
    g.setColour(Palette::gridDim);
    g.drawRect(b, 0.8f);
    g.drawLine(b.getCentreX(), b.getY(), b.getCentreX(), b.getBottom(), 0.5f);
    g.drawLine(b.getX(), b.getCentreY(), b.getRight(), b.getCentreY(), 0.5f);

    if (points.size() < 2)
        return;

    auto toPx = [&](juce::Point<float> p) -> juce::Point<float> {
        return {
            b.getCentreX() + dsp::clampf(p.x, -1.0f, 1.0f) * (b.getWidth() * 0.44f),
            b.getCentreY() - dsp::clampf(p.y, -1.0f, 1.0f) * (b.getHeight() * 0.44f)
        };
    };

    for (size_t i = 1; i < points.size(); ++i) {
        const float alpha = static_cast<float>(i) / static_cast<float>(points.size());
        g.setColour(Palette::amber.withAlpha(0.15f + 0.70f * alpha));
        g.drawLine(juce::Line<float>(toPx(points[i - 1]), toPx(points[i])), 1.1f);
    }

    const auto head = toPx(points.back());
    g.setColour(Palette::textPrimary);
    g.fillEllipse(head.x - 2.0f, head.y - 2.0f, 4.0f, 4.0f);
}

// ============================================================================
// TuringLeds
// ============================================================================
TuringLeds::TuringLeds(const dsp::ModulatorBank& bank)
    : modBank(bank)
{
}

void TuringLeds::paint(juce::Graphics& g) {
    auto b = getLocalBounds().toFloat();
    g.setColour(Palette::bayDark);
    g.fillRect(b);
    g.setColour(Palette::gridDim);
    g.drawRect(b, 0.8f);

    const uint16_t bits = modBank.getUiTuringBits();
    const float cellW = (b.getWidth() - 4.0f) / 16.0f;
    for (int i = 0; i < 16; ++i) {
        const bool on = (bits >> (15 - i)) & 1u;
        auto cell = juce::Rectangle<float>(b.getX() + 2.0f + static_cast<float>(i) * cellW + 0.8f,
                                           b.getY() + 2.0f,
                                           std::max(1.5f, cellW - 1.6f),
                                           b.getHeight() - 4.0f);
        if (on) {
            g.setColour(i == 0 ? Palette::textPrimary : Palette::accent);
            g.fillRect(cell);
        } else {
            g.setColour(Palette::gridDim);
            g.drawRect(cell, 0.7f);
        }
    }
}

// ============================================================================
// ModMatrixDrawer
// ============================================================================
ModMatrixDrawer::RowWidget::RowWidget(dsp::ModulationMatrix& m, const dsp::ModRoute& r, std::function<void()> onChanged)
    : matrix(m), slotIndex(r.slotIndex), changedCb(std::move(onChanged))
{
    srcLabel.setText(modSourceName(r.source), juce::dontSendNotification);
    srcLabel.setFont(BrutalistLookAndFeel::uiFont(11.0f, true));
    srcLabel.setColour(juce::Label::textColourId, Palette::accent);
    addAndMakeVisible(srcLabel);

    tgtLabel.setText(modTargetLabel(r.target), juce::dontSendNotification);
    tgtLabel.setFont(BrutalistLookAndFeel::uiFont(11.0f, false));
    tgtLabel.setColour(juce::Label::textColourId, Palette::textPrimary);
    addAndMakeVisible(tgtLabel);

    depthSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    depthSlider.setRange(-100.0, 100.0, 1.0);
    depthSlider.setValue(static_cast<double>(r.depth * 100.0f), juce::dontSendNotification);
    depthSlider.setDoubleClickReturnValue(true, 0.0);
    depthSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 48, 18);
    depthSlider.setTextValueSuffix("%");
    depthSlider.onValueChange = [this]() {
        matrix.setSlotDepth(slotIndex, static_cast<float>(depthSlider.getValue() * 0.01));
    };
    addAndMakeVisible(depthSlider);

    delButton.setColour(juce::TextButton::buttonColourId, Palette::bayDark);
    delButton.onClick = [this]() {
        matrix.removeSlot(slotIndex);
        if (changedCb) changedCb();
    };
    addAndMakeVisible(delButton);
}

void ModMatrixDrawer::RowWidget::resized() {
    auto b = getLocalBounds().reduced(4, 2);
    srcLabel.setBounds(b.removeFromLeft(90));
    b.removeFromLeft(6);
    tgtLabel.setBounds(b.removeFromLeft(110));
    b.removeFromLeft(6);
    delButton.setBounds(b.removeFromRight(26));
    b.removeFromRight(6);
    depthSlider.setBounds(b);
}

void ModMatrixDrawer::RowWidget::paint(juce::Graphics& g) {
    g.setColour(Palette::bayDark);
    g.fillRect(getLocalBounds().reduced(1));
    g.setColour(Palette::gridDim);
    g.drawRect(getLocalBounds().reduced(1).toFloat(), 0.7f);
}

ModMatrixDrawer::ModMatrixDrawer(dsp::ModulationMatrix& matrix)
    : modMatrix(matrix)
{
    for (int s = 0; s < static_cast<int>(ModSource::Count); ++s)
        addSourceBox.addItem(modSourceName(static_cast<ModSource>(s)), s + 1);
    addSourceBox.setSelectedId(1, juce::dontSendNotification);
    addAndMakeVisible(addSourceBox);

    for (int t = 0; t < static_cast<int>(ModTarget::Count); ++t)
        addTargetBox.addItem(modTargetLabel(static_cast<ModTarget>(t)), t + 1);
    addTargetBox.setSelectedId(11, juce::dontSendNotification);
    addAndMakeVisible(addTargetBox);

    addDepthSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    addDepthSlider.setRange(-100.0, 100.0, 1.0);
    addDepthSlider.setValue(35.0, juce::dontSendNotification);
    addDepthSlider.setDoubleClickReturnValue(true, 0.0);
    addDepthSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 48, 18);
    addDepthSlider.setTextValueSuffix("%");
    addAndMakeVisible(addDepthSlider);

    addBtn.onClick = [this]() {
        const auto s = static_cast<ModSource>(addSourceBox.getSelectedId() - 1);
        const auto t = static_cast<ModTarget>(addTargetBox.getSelectedId() - 1);
        const float depth = static_cast<float>(addDepthSlider.getValue() * 0.01);
        modMatrix.addOrUpdateRoute(s, t, depth);
        rebuildRows();
    };
    addAndMakeVisible(addBtn);

    defaultsBtn.onClick = [this]() {
        modMatrix.initFactoryDefaults();
        rebuildRows();
    };
    addAndMakeVisible(defaultsBtn);

    clearBtn.onClick = [this]() {
        modMatrix.clearAll();
        rebuildRows();
    };
    addAndMakeVisible(clearBtn);

    closeBtn.onClick = [this]() {
        if (onCloseRequested) onCloseRequested();
    };
    addAndMakeVisible(closeBtn);

    viewport.setViewedComponent(&rowsContainer, false);
    viewport.setScrollBarsShown(true, false);
    addAndMakeVisible(viewport);

    rebuildRows();
}

void ModMatrixDrawer::rebuildRows() {
    rows.clear();
    const auto active = modMatrix.getActiveRoutes();
    const int w = std::max(440, viewport.getWidth() - 14);
    int y = 2;
    for (const auto& r : active) {
        auto* row = rows.add(new RowWidget(modMatrix, r, [this]() { rebuildRows(); }));
        row->setBounds(2, y, w, 26);
        rowsContainer.addAndMakeVisible(row);
        y += 28;
    }
    rowsContainer.setSize(w, std::max(y + 4, viewport.getHeight()));
    repaint();
}

void ModMatrixDrawer::paint(juce::Graphics& g) {
    auto b = getLocalBounds().toFloat();
    g.setColour(Palette::obsidian.withAlpha(0.96f));
    g.fillRect(b);
    g.setColour(Palette::amber);
    g.drawRect(b, 1.2f);

    auto hdr = b.removeFromTop(26.0f);
    g.setColour(Palette::headerBg);
    g.fillRect(hdr);
    g.setColour(Palette::accent);
    g.setFont(BrutalistLookAndFeel::uiFont(12.0f, true));
    g.drawText("MODULATION MATRIX // BIPOLAR ROUTING PATCHBAY (-100% TO +100%)",
               hdr.reduced(8.0f, 0.0f), juce::Justification::centredLeft, false);
}

void ModMatrixDrawer::resized() {
    auto b = getLocalBounds().reduced(6);
    auto hdr = b.removeFromTop(22);
    closeBtn.setBounds(hdr.removeFromRight(62));

    b.removeFromTop(6);
    auto addBar = b.removeFromTop(24);
    addSourceBox.setBounds(addBar.removeFromLeft(108));
    addBar.removeFromLeft(4);
    addTargetBox.setBounds(addBar.removeFromLeft(132));
    addBar.removeFromLeft(4);
    addDepthSlider.setBounds(addBar.removeFromLeft(136));
    addBar.removeFromLeft(4);
    addBtn.setBounds(addBar.removeFromLeft(74));
    addBar.removeFromLeft(10);
    defaultsBtn.setBounds(addBar.removeFromLeft(78));
    addBar.removeFromLeft(4);
    clearBtn.setBounds(addBar.removeFromLeft(62));

    b.removeFromTop(6);
    viewport.setBounds(b);
    rebuildRows();
}

// ============================================================================
// ModMatrixPanel
// ============================================================================
ModMatrixPanel::ModMatrixPanel(juce::AudioProcessorValueTreeState& state,
                               const dsp::ModulatorBank& bank,
                               dsp::ModulationMatrix& matrix)
    : apvts(state),
      modBank(bank),
      modMatrix(matrix),
      lfo1RateKnob(state, matrix, ParamID::lfo1Rate, "RATE"),
      lfo2RateKnob(state, matrix, ParamID::lfo2Rate, "RATE"),
      chaosSpeedKnob(state, matrix, ParamID::chaosSpeed, "SPEED"),
      chaosVis(bank),
      turingRateKnob(state, matrix, ParamID::turingRate, "CLOCK"),
      turingLockKnob(state, matrix, ParamID::turingLock, "LOCK"),
      turingSlewKnob(state, matrix, ParamID::turingSlew, "SLEW"),
      turingLeds(bank),
      envAtkKnob(state, matrix, ParamID::envAttack, "ATK"),
      envRelKnob(state, matrix, ParamID::envRelease, "REL"),
      badgeLfo1(ModSource::Lfo1, bank),
      badgeLfo2(ModSource::Lfo2, bank),
      badgeChaosX(ModSource::ChaosX, bank),
      badgeChaosY(ModSource::ChaosY, bank),
      badgeChaosZ(ModSource::ChaosZ, bank),
      badgeTuring(ModSource::Turing, bank),
      badgeEnv(ModSource::EnvFollower, bank),
      badgeMpe(ModSource::MpeAftertouch, bank)
{
    addAndMakeVisible(lfo1RateKnob);
    lfo1ShapeBox.addItemList(getLfoShapeChoices(), 1);
    addAndMakeVisible(lfo1ShapeBox);
    lfo1ShapeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamID::lfo1Shape, lfo1ShapeBox);

    addAndMakeVisible(lfo2RateKnob);
    lfo2ShapeBox.addItemList(getLfoShapeChoices(), 1);
    addAndMakeVisible(lfo2ShapeBox);
    lfo2ShapeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamID::lfo2Shape, lfo2ShapeBox);

    chaosTypeBox.addItemList(getChaosTypeChoices(), 1);
    addAndMakeVisible(chaosTypeBox);
    chaosTypeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamID::chaosType, chaosTypeBox);
    addAndMakeVisible(chaosSpeedKnob);
    addAndMakeVisible(chaosVis);

    addAndMakeVisible(turingRateKnob);
    addAndMakeVisible(turingLockKnob);
    addAndMakeVisible(turingSlewKnob);
    addAndMakeVisible(turingLeds);

    addAndMakeVisible(envAtkKnob);
    addAndMakeVisible(envRelKnob);
    envSrcBox.addItemList({ "Synth Bus", "Live In" }, 1);
    addAndMakeVisible(envSrcBox);
    envSrcAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamID::envSource, envSrcBox);

    addAndMakeVisible(badgeLfo1);
    addAndMakeVisible(badgeLfo2);
    addAndMakeVisible(badgeChaosX);
    addAndMakeVisible(badgeChaosY);
    addAndMakeVisible(badgeChaosZ);
    addAndMakeVisible(badgeTuring);
    addAndMakeVisible(badgeEnv);
    addAndMakeVisible(badgeMpe);

    modPowerBtn.setName("POWER_TOGGLE");
    modPowerBtn.setTooltip("Enable/Bypass Modulation Matrix");
    addAndMakeVisible(modPowerBtn);
    modPowerAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, ParamID::modEnabled, modPowerBtn);

    matrixToggleBtn.onClick = [this]() {
        if (onToggleDrawer) onToggleDrawer();
    };
    addAndMakeVisible(matrixToggleBtn);
}

void ModMatrixPanel::tick() {
    const bool modOn = modPowerBtn.getToggleState();
    if (modOn != lastModOn) {
        lastModOn = modOn;
        const float a = modOn ? 1.0f : 0.42f;
        lfo1RateKnob.setAlpha(a); lfo1ShapeBox.setAlpha(a);
        lfo2RateKnob.setAlpha(a); lfo2ShapeBox.setAlpha(a);
        chaosTypeBox.setAlpha(a); chaosSpeedKnob.setAlpha(a); chaosVis.setAlpha(a);
        turingRateKnob.setAlpha(a); turingLockKnob.setAlpha(a); turingSlewKnob.setAlpha(a); turingLeds.setAlpha(a);
        envAtkKnob.setAlpha(a); envRelKnob.setAlpha(a); envSrcBox.setAlpha(a);
        repaint();
    }

    if (modOn) {
        chaosVis.tick();
        turingLeds.repaint();
    }

    badgeLfo1.repaint();
    badgeLfo2.repaint();
    badgeChaosX.repaint();
    badgeChaosY.repaint();
    badgeChaosZ.repaint();
    badgeTuring.repaint();
    badgeEnv.repaint();
    badgeMpe.repaint();

    const int routeCount = static_cast<int>(modMatrix.getActiveRoutes().size());
    if (routeCount != lastRouteCount) {
        lastRouteCount = routeCount;
        matrixToggleBtn.setButtonText("MATRIX [" + juce::String(routeCount) + "]");
    }

    const float curMpe = dsp::clamp01(modBank.getUiValue(ModSource::MpeAftertouch));
    if (std::abs(curMpe - lastMpeVal) > 0.01f) {
        lastMpeVal = curMpe;
        repaint(cardBounds[5]);
    }
}

void ModMatrixPanel::paint(juce::Graphics& g) {
    static constexpr std::array<const char*, 6> kTitles {{
        "MOD 01 // LFO 1",
        "MOD 02 // LFO 2",
        "MOD 03 // CHAOS",
        "MOD 04 // TURING",
        "MOD 05 // ENV FOL",
        "MOD 06 // MPE / MATRIX"
    }};

    const bool modOn = modPowerBtn.getToggleState();

    for (size_t i = 0; i < 6; ++i) {
        auto cb = cardBounds[i].toFloat();
        g.setColour(modOn ? Palette::steel : Palette::bayDark);
        g.fillRect(cb);
        g.setColour(modOn ? Palette::panelBorder : Palette::panelBorderDim);
        g.drawRect(cb, 1.0f);

        auto hdr = cb.removeFromTop(20.0f);
        g.setColour(modOn ? Palette::headerBg : Palette::bayDark);
        g.fillRect(hdr);
        g.setColour(modOn ? Palette::panelBorder : Palette::panelBorderDim);
        g.drawLine(hdr.getX(), hdr.getBottom(), hdr.getRight(), hdr.getBottom(), 0.8f);

        g.setFont(BrutalistLookAndFeel::uiFont(10.5f, true));
        g.setColour(modOn ? Palette::textPrimary : Palette::textMuted.withAlpha(0.45f));
        g.drawText(kTitles[i], hdr.reduced(5.0f, 0.0f).withTrimmedRight(i == 5 ? 38.0f : 0.0f),
                   juce::Justification::centredLeft, true);
    }

    // Draw MPE live level bar inside card 5
    auto mpeArea = cardBounds[5].toFloat().withTrimmedTop(24.0f).reduced(8.0f, 4.0f);
    auto meterBox = mpeArea.removeFromTop(16.0f);
    g.setColour(Palette::bayDark);
    g.fillRect(meterBox);
    g.setColour(Palette::panelBorder);
    g.drawRect(meterBox, 0.9f);
    const float mpeVal = dsp::clamp01(modBank.getUiValue(ModSource::MpeAftertouch));
    g.setColour(Palette::accent.withAlpha(0.65f));
    g.fillRect(meterBox.reduced(1.5f).withWidth((meterBox.getWidth() - 3.0f) * mpeVal));
    g.setFont(BrutalistLookAndFeel::uiFont(9.5f, true));
    g.setColour(Palette::textPrimary);
    g.drawText("PRESSURE / AT / CC74", meterBox, juce::Justification::centred, false);
}

void ModMatrixPanel::resized() {
    auto b = getLocalBounds();
    const int gap = 6;
    const int totalW = b.getWidth() - gap * 5;
    const int wLfo1   = static_cast<int>(totalW * 0.145f);
    const int wLfo2   = static_cast<int>(totalW * 0.145f);
    const int wChaos  = static_cast<int>(totalW * 0.215f);
    const int wTuring = static_cast<int>(totalW * 0.205f);
    const int wEnv    = static_cast<int>(totalW * 0.155f);
    const int wMpe    = totalW - (wLfo1 + wLfo2 + wChaos + wTuring + wEnv);

    int x = b.getX();
    auto takeCard = [&](int w, size_t idx) {
        cardBounds[idx] = juce::Rectangle<int>(x, b.getY(), w, b.getHeight());
        x += w + gap;
        return cardBounds[idx].withTrimmedTop(21).reduced(5, 4);
    };

    // Card 0: LFO 1
    {
        auto c = takeCard(wLfo1, 0);
        auto topRow = c.removeFromTop(21);
        badgeLfo1.setBounds(topRow.removeFromRight(30));
        topRow.removeFromRight(4);
        lfo1ShapeBox.setBounds(topRow);
        c.removeFromTop(3);
        lfo1RateKnob.setBounds(c);
    }

    // Card 1: LFO 2
    {
        auto c = takeCard(wLfo2, 1);
        auto topRow = c.removeFromTop(21);
        badgeLfo2.setBounds(topRow.removeFromRight(30));
        topRow.removeFromRight(4);
        lfo2ShapeBox.setBounds(topRow);
        c.removeFromTop(3);
        lfo2RateKnob.setBounds(c);
    }

    // Card 2: Chaos Attractor
    {
        auto c = takeCard(wChaos, 2);
        auto topRow = c.removeFromTop(21);
        badgeChaosZ.setBounds(topRow.removeFromRight(28));
        topRow.removeFromRight(2);
        badgeChaosY.setBounds(topRow.removeFromRight(28));
        topRow.removeFromRight(2);
        badgeChaosX.setBounds(topRow.removeFromRight(28));
        topRow.removeFromRight(4);
        chaosTypeBox.setBounds(topRow);
        c.removeFromTop(4);
        chaosSpeedKnob.setBounds(c.removeFromLeft(66));
        c.removeFromLeft(4);
        chaosVis.setBounds(c);
    }

    // Card 3: Turing Register
    {
        auto c = takeCard(wTuring, 3);
        auto topRow = c.removeFromTop(19);
        badgeTuring.setBounds(topRow.removeFromRight(30));
        topRow.removeFromRight(4);
        turingLeds.setBounds(topRow);
        c.removeFromTop(3);
        const int kw = c.getWidth() / 3;
        turingRateKnob.setBounds(c.removeFromLeft(kw));
        turingLockKnob.setBounds(c.removeFromLeft(kw));
        turingSlewKnob.setBounds(c);
    }

    // Card 4: Env Follower
    {
        auto c = takeCard(wEnv, 4);
        auto topRow = c.removeFromTop(21);
        badgeEnv.setBounds(topRow.removeFromRight(30));
        topRow.removeFromRight(4);
        envSrcBox.setBounds(topRow);
        c.removeFromTop(3);
        const int kw = c.getWidth() / 2;
        envAtkKnob.setBounds(c.removeFromLeft(kw));
        envRelKnob.setBounds(c);
    }

    // Card 5: MPE + Matrix Button + Header Power Toggle
    {
        auto c = takeCard(wMpe, 5);
        auto hdrArea = cardBounds[5].withHeight(20);
        modPowerBtn.setBounds(hdrArea.removeFromRight(38).reduced(3, 2));

        c.removeFromTop(22);
        auto badgeRow = c.removeFromTop(21);
        badgeMpe.setBounds(badgeRow.removeFromLeft(48));
        c.removeFromTop(6);
        matrixToggleBtn.setBounds(c);
    }
}

} // namespace monolith::ui
