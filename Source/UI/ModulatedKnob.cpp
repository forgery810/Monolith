#include "ModulatedKnob.h"
#include "../DSP/DspUtils.h"
#include <cmath>

namespace monolith::ui {

// ============================================================================
// ModDepthMenuItem (inline -100%..+100% depth control inside context menus)
// ============================================================================
ModDepthMenuItem::ModDepthMenuItem(dsp::ModulationMatrix& matrix,
                                   int slotIndex,
                                   const juce::String& label,
                                   float initialDepth,
                                   std::function<void()> onDepthChanged,
                                   std::function<void()> onRemoved)
    : juce::PopupMenu::CustomComponent(false),
      modMatrix(matrix),
      slot(slotIndex),
      depthChangedCb(std::move(onDepthChanged)),
      removedCb(std::move(onRemoved))
{
    nameLabel.setText(label, juce::dontSendNotification);
    nameLabel.setFont(BrutalistLookAndFeel::uiFont(10.5f, true));
    nameLabel.setColour(juce::Label::textColourId, Palette::textPrimary);
    nameLabel.setJustificationType(juce::Justification::centredLeft);
    addAndMakeVisible(nameLabel);

    depthSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    depthSlider.setRange(-100.0, 100.0, 1.0);
    depthSlider.setValue(static_cast<double>(std::round(initialDepth * 100.0f)), juce::dontSendNotification);
    depthSlider.setDoubleClickReturnValue(true, 0.0);
    depthSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 50, 20);
    depthSlider.setTextValueSuffix("%");
    depthSlider.onValueChange = [this]() {
        modMatrix.setSlotDepth(slot, static_cast<float>(depthSlider.getValue() * 0.01));
        if (depthChangedCb)
            depthChangedCb();
    };
    addAndMakeVisible(depthSlider);

    removeBtn.setColour(juce::TextButton::buttonColourId, Palette::bayDark);
    removeBtn.onClick = [this]() {
        modMatrix.removeSlot(slot);
        if (removedCb)
            removedCb();
        juce::PopupMenu::dismissAllActiveMenus();
    };
    addAndMakeVisible(removeBtn);
}

void ModDepthMenuItem::getIdealSize(int& idealWidth, int& idealHeight) {
    idealWidth  = 280;
    idealHeight = 28;
}

void ModDepthMenuItem::resized() {
    auto b = getLocalBounds().reduced(6, 2);
    nameLabel.setBounds(b.removeFromLeft(86));
    b.removeFromLeft(4);
    removeBtn.setBounds(b.removeFromRight(22));
    b.removeFromRight(4);
    depthSlider.setBounds(b);
}

void ModDepthMenuItem::paint(juce::Graphics& g) {
    g.setColour(Palette::steel);
    g.fillAll();
}

// ============================================================================
// ModulatedKnob
// ============================================================================
ModulatedKnob::ModulatedKnob(juce::AudioProcessorValueTreeState& state,
                             dsp::ModulationMatrix& matrix,
                             const juce::String& id,
                             const juce::String& shortLabel,
                             ModTarget target)
    : apvts(state),
      modMatrix(matrix),
      paramId(id),
      labelText(shortLabel),
      modTarget(target)
{
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    slider.setPopupMenuEnabled(false);
    slider.setDoubleClickReturnValue(true,
        apvts.getParameter(paramId) ? apvts.getParameter(paramId)->convertFrom0to1(apvts.getParameter(paramId)->getDefaultValue()) : 0.0f);
    slider.addMouseListener(this, false);
    slider.onValueChange = [this]() { repaint(); };
    addAndMakeVisible(slider);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, paramId, slider);
    repaint();
}

ModulatedKnob::~ModulatedKnob() {
    slider.removeMouseListener(this);
}

void ModulatedKnob::resized() {
    auto b = getLocalBounds();
    b.removeFromTop(15);
    b.removeFromBottom(14);
    slider.setBounds(b);
}

void ModulatedKnob::refreshTelemetry() {
    if (modTarget == ModTarget::None)
        return;

    const float prevNeg = cachedNegDepth;
    const float prevPos = cachedPosDepth;
    const float prevOff = cachedModOffset;

    modMatrix.getUiTargetDepthBounds(modTarget, cachedNegDepth, cachedPosDepth);
    cachedModOffset = modMatrix.getUiTargetOffset(modTarget);

    if (std::abs(prevNeg - cachedNegDepth) > 1.0e-3f ||
        std::abs(prevPos - cachedPosDepth) > 1.0e-3f ||
        std::abs(prevOff - cachedModOffset) > 1.0e-3f) {
        repaint();
    }
}

juce::String ModulatedKnob::formatCurrentValue() const {
    if (auto* p = apvts.getParameter(paramId)) {
        const float val = static_cast<float>(slider.getValue());
        const juce::String lbl = p->getLabel();
        if (lbl == "Hz") {
            if (val >= 1000.0f)
                return juce::String(val / 1000.0f, 2) + "k";
            if (val < 1.0f)
                return juce::String(val, 3) + "Hz";
            return juce::String(static_cast<int>(std::round(val))) + "Hz";
        }
        if (lbl == "s") {
            if (val < 0.1f)
                return juce::String(static_cast<int>(std::round(val * 1000.0f))) + "ms";
            return juce::String(val, 2) + "s";
        }
        if (lbl == "st" || lbl == "ct" || lbl == "dB") {
            return juce::String(val, 1) + lbl;
        }
        return juce::String(val, 2);
    }
    return {};
}

void ModulatedKnob::paint(juce::Graphics& g) {
    auto b = getLocalBounds();
    auto top = b.removeFromTop(15);
    auto bot = b.removeFromBottom(14);

    if (isDragHover) {
        g.setColour(Palette::accent.withAlpha(0.18f));
        g.fillRect(getLocalBounds().toFloat());
        g.setColour(Palette::accent);
        g.drawRect(getLocalBounds().toFloat().reduced(0.5f), 1.2f);
    }

    g.setFont(BrutalistLookAndFeel::uiFont(10.8f, true));
    g.setColour(Palette::textMuted);
    g.drawText(labelText, top, juce::Justification::centred, true);

    g.setFont(BrutalistLookAndFeel::monoFont(10.2f, true));
    g.setColour(Palette::textPrimary);
    g.drawText(formatCurrentValue(), bot, juce::Justification::centred, true);
}

void ModulatedKnob::paintOverChildren(juce::Graphics& g) {
    if (modTarget == ModTarget::None)
        return;

    const bool hasRoutes = (cachedNegDepth < -0.001f || cachedPosDepth > 0.001f);
    if (!hasRoutes && std::abs(cachedModOffset) < 0.001f)
        return;

    const auto sb = slider.getBounds().toFloat();
    const float radius = std::min(sb.getWidth(), sb.getHeight()) * 0.40f + 4.5f;
    const float cx = sb.getCentreX();
    const float cy = sb.getCentreY();

    const auto rp = slider.getRotaryParameters();
    const float startAng = rp.startAngleRadians;
    const float endAng   = rp.endAngleRadians;
    const float span     = endAng - startAng;

    const float baseNorm = static_cast<float>(slider.valueToProportionOfLength(slider.getValue()));
    const float baseAng  = startAng + baseNorm * span;

    // Animated Bipolar Modulation Range Rings (-100%..+100%)
    // Solid accent for positive modulation; dashed secondary accent for negative modulation
    if (cachedPosDepth > 0.001f) {
        const float maxNorm = dsp::clamp01(baseNorm + cachedPosDepth);
        const float maxAng  = startAng + maxNorm * span;
        if (maxAng > baseAng + 0.005f) {
            juce::Path posArc;
            posArc.addCentredArc(cx, cy, radius, radius, 0.0f, baseAng, maxAng, true);
            g.setColour(Palette::accent);
            g.strokePath(posArc, juce::PathStrokeType(1.6f));
        }
    }

    if (cachedNegDepth < -0.001f) {
        const float minNorm = dsp::clamp01(baseNorm + cachedNegDepth);
        const float minAng  = startAng + minNorm * span;
        if (minAng < baseAng - 0.005f) {
            juce::Path negArc, dashedNeg;
            negArc.addCentredArc(cx, cy, radius, radius, 0.0f, minAng, baseAng, true);
            const float dashPattern[2] = { 3.5f, 2.5f };
            juce::PathStrokeType(1.6f).createDashedStroke(dashedNeg, negArc, dashPattern, 2);
            g.setColour(Palette::oxideRed);
            g.fillPath(dashedNeg);
        }
    }

    // Live modulated value marker (crisp hollow outlined square on the outer ring)
    const float modNorm = dsp::clamp01(baseNorm + cachedModOffset);
    const float modAng  = startAng + modNorm * span;
    const float dx = cx + std::sin(modAng) * radius;
    const float dy = cy - std::cos(modAng) * radius;
    g.setColour(Palette::bayDark);
    g.fillRect(dx - 2.5f, dy - 2.5f, 5.0f, 5.0f);
    g.setColour(cachedModOffset >= 0.0f ? Palette::textPrimary : Palette::oxideRed);
    g.drawRect(dx - 2.5f, dy - 2.5f, 5.0f, 5.0f, 1.1f);
}

bool ModulatedKnob::isInterestedInDragSource(const SourceDetails& dragSourceDetails) {
    if (modTarget == ModTarget::None)
        return false;
    return dragSourceDetails.description.toString().startsWith("MONOLITH_MOD:");
}

void ModulatedKnob::itemDragEnter(const SourceDetails&) {
    isDragHover = true;
    repaint();
}

void ModulatedKnob::itemDragExit(const SourceDetails&) {
    isDragHover = false;
    repaint();
}

void ModulatedKnob::itemDropped(const SourceDetails& dragSourceDetails) {
    isDragHover = false;
    const auto desc = dragSourceDetails.description.toString();
    if (desc.startsWith("MONOLITH_MOD:") && modTarget != ModTarget::None) {
        const int srcInt = desc.fromFirstOccurrenceOf(":", false, false).getIntValue();
        if (srcInt >= 0 && srcInt < static_cast<int>(ModSource::Count)) {
            modMatrix.addRouteIfMissing(static_cast<ModSource>(srcInt), modTarget, 0.35f);
            refreshTelemetry();
            repaint();
        }
    }
}

void ModulatedKnob::mouseDown(const juce::MouseEvent& e) {
    if (e.mods.isPopupMenu()) {
        showContextMenu();
    }
}

void ModulatedKnob::showContextMenu() {
    juce::PopupMenu menu;
    menu.setLookAndFeel(&getLookAndFeel());
    juce::Component::SafePointer<ModulatedKnob> safeThis(this);

    if (modTarget != ModTarget::None) {
        auto routes = modMatrix.getRoutesForTarget(modTarget);
        if (!routes.empty()) {
            menu.addSectionHeader("ACTIVE MODULATION (-100%..+100%)");
            for (const auto& r : routes) {
                menu.addCustomItem(1000 + r.slotIndex,
                                   std::make_unique<ModDepthMenuItem>(
                                       modMatrix,
                                       r.slotIndex,
                                       modSourceName(r.source),
                                       r.depth,
                                       [safeThis]() {
                                           if (safeThis) {
                                               safeThis->refreshTelemetry();
                                               safeThis->repaint();
                                           }
                                       },
                                       [safeThis]() {
                                           if (safeThis) {
                                               safeThis->refreshTelemetry();
                                               safeThis->repaint();
                                           }
                                       }));
            }
            menu.addItem("Clear All Routes on " + labelText, [safeThis]() {
                if (safeThis) {
                    safeThis->modMatrix.removeRoutesForTarget(safeThis->modTarget);
                    safeThis->refreshTelemetry();
                    safeThis->repaint();
                }
            });
            menu.addSeparator();
        }

        juce::PopupMenu assignPos;
        juce::PopupMenu assignNeg;
        for (int s = 0; s < static_cast<int>(ModSource::Count); ++s) {
            const auto src = static_cast<ModSource>(s);
            assignPos.addItem(modSourceName(src), [safeThis, src]() {
                if (safeThis) {
                    safeThis->modMatrix.addOrUpdateRoute(src, safeThis->modTarget, 0.35f);
                    safeThis->refreshTelemetry();
                    safeThis->repaint();
                }
            });
            assignNeg.addItem(modSourceName(src), [safeThis, src]() {
                if (safeThis) {
                    safeThis->modMatrix.addOrUpdateRoute(src, safeThis->modTarget, -0.35f);
                    safeThis->refreshTelemetry();
                    safeThis->repaint();
                }
            });
        }
        menu.addSubMenu("Assign Modulator (Positive)", assignPos);
        menu.addSubMenu("Assign Modulator (Inverted)", assignNeg);
        menu.addSeparator();
    }

    menu.addItem("Reset " + labelText + " to Default", [safeThis]() {
        if (safeThis) {
            if (auto* p = safeThis->apvts.getParameter(safeThis->paramId))
                p->setValueNotifyingHost(p->getDefaultValue());
        }
    });

    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this));
}

} // namespace monolith::ui
