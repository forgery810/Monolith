#include "MorphXYPad.h"
#include "ModulatedKnob.h"
#include "../DSP/DspUtils.h"

namespace monolith::ui {

MorphXYPad::MorphXYPad(juce::AudioProcessorValueTreeState& state, dsp::ModulationMatrix& matrix)
    : apvts(state), modMatrix(matrix)
{
    if (auto* px = apvts.getParameter(ParamID::morphX)) {
        attachX = std::make_unique<juce::ParameterAttachment>(*px, [this](float val) {
            baseX = dsp::clamp01(val);
            repaint();
        });
        attachX->sendInitialUpdate();
    }
    if (auto* py = apvts.getParameter(ParamID::morphY)) {
        attachY = std::make_unique<juce::ParameterAttachment>(*py, [this](float val) {
            baseY = dsp::clamp01(val);
            repaint();
        });
        attachY->sendInitialUpdate();
    }
}

void MorphXYPad::refreshTelemetry() {
    const float nextX = modMatrix.getUiTargetOffset(ModTarget::MorphX);
    const float nextY = modMatrix.getUiTargetOffset(ModTarget::MorphY);

    const float liveX = dsp::clamp01(baseX + nextX);
    const float liveY = dsp::clamp01(baseY + nextY);
    const bool changed = std::abs(nextX - modOffX) > 1.5e-3f || std::abs(nextY - modOffY) > 1.5e-3f;

    if (changed || trail.empty()) {
        trail.push_back({ liveX, liveY });
        while (trail.size() > 16)
            trail.pop_front();
        modOffX = nextX;
        modOffY = nextY;
        repaint();
    }
}

void MorphXYPad::paint(juce::Graphics& g) {
    auto b = getLocalBounds().toFloat();
    g.setColour(Palette::bayDark);
    g.fillRect(b);

    // 4x4 precision technical grid
    g.setColour(Palette::gridDim);
    for (int i = 1; i < 4; ++i) {
        const float f = static_cast<float>(i) * 0.25f;
        const float gx = b.getX() + f * b.getWidth();
        const float gy = b.getY() + f * b.getHeight();
        g.drawLine(gx, b.getY(), gx, b.getBottom(), i == 2 ? 1.0f : 0.7f);
        g.drawLine(b.getX(), gy, b.getRight(), gy, i == 2 ? 1.0f : 0.7f);
    }

    // Subtle diagonal crosshairs
    g.setColour(Palette::gridDim.withAlpha(0.55f));
    g.drawLine(b.getX(), b.getY(), b.getRight(), b.getBottom(), 0.6f);
    g.drawLine(b.getRight(), b.getY(), b.getX(), b.getBottom(), 0.6f);

    // Quadrant & axis telemetry annotations
    g.setFont(BrutalistLookAndFeel::uiFont(9.8f, true));
    g.setColour(Palette::textMuted);
    g.drawText("X-CONV", b.reduced(5.0f), juce::Justification::topLeft, false);
    g.drawText("B // RING", b.reduced(5.0f), juce::Justification::topRight, false);
    g.drawText("A // BASE", b.reduced(5.0f), juce::Justification::bottomLeft, false);
    g.drawText("B // BASE", b.reduced(5.0f), juce::Justification::bottomRight, false);

    // Phosphor modulation trail
    if (trail.size() > 1) {
        for (size_t i = 1; i < trail.size(); ++i) {
            const float alpha = static_cast<float>(i) / static_cast<float>(trail.size());
            const auto p0 = trail[i - 1];
            const auto p1 = trail[i];
            const float x0 = b.getX() + p0.x * b.getWidth();
            const float y0 = b.getBottom() - p0.y * b.getHeight();
            const float x1 = b.getX() + p1.x * b.getWidth();
            const float y1 = b.getBottom() - p1.y * b.getHeight();
            g.setColour(Palette::textMuted.withAlpha(0.45f * alpha));
            g.drawLine(x0, y0, x1, y1, 1.1f);
        }
    }

    // Base user point
    const float ux = b.getX() + baseX * b.getWidth();
    const float uy = b.getBottom() - baseY * b.getHeight();
    g.setColour(Palette::gridLine.withAlpha(0.45f));
    g.drawEllipse(ux - 5.0f, uy - 5.0f, 10.0f, 10.0f, 1.0f);

    // Live modulated crosshair reticle
    const float mx = b.getX() + dsp::clamp01(baseX + modOffX) * b.getWidth();
    const float my = b.getBottom() - dsp::clamp01(baseY + modOffY) * b.getHeight();

    g.setColour(Palette::accent.withAlpha(0.45f));
    g.drawLine(mx, b.getY(), mx, b.getBottom(), 0.8f);
    g.drawLine(b.getX(), my, b.getRight(), my, 0.8f);

    g.setColour(Palette::bayDark);
    g.fillRect(mx - 5.5f, my - 5.5f, 11.0f, 11.0f);
    g.setColour(Palette::accent);
    g.drawRect(mx - 5.5f, my - 5.5f, 11.0f, 11.0f, 1.1f);
    g.fillRect(mx - 1.5f, my - 1.5f, 3.0f, 3.0f);

    // Coordinate readout top-center
    g.setFont(BrutalistLookAndFeel::monoFont(10.0f, true));
    g.setColour(Palette::textPrimary);
    g.drawText("X:" + juce::String(baseX, 2) + "  Y:" + juce::String(baseY, 2),
               b.reduced(4.0f).removeFromTop(14.0f), juce::Justification::centred, false);

    // Frame border
    g.setColour(isDragHover ? Palette::accent : Palette::panelBorder);
    g.drawRect(b, isDragHover ? 1.5f : 1.0f);
}

void MorphXYPad::updateFromMouse(juce::Point<float> pos) {
    const float nx = dsp::clamp01(pos.x / std::max(1.0f, static_cast<float>(getWidth())));
    const float ny = dsp::clamp01(1.0f - (pos.y / std::max(1.0f, static_cast<float>(getHeight()))));
    baseX = nx;
    baseY = ny;
    if (attachX) attachX->setValueAsPartOfGesture(nx);
    if (attachY) attachY->setValueAsPartOfGesture(ny);
    repaint();
}

void MorphXYPad::mouseDown(const juce::MouseEvent& e) {
    if (e.mods.isPopupMenu()) {
        showContextMenu();
        return;
    }
    isDragging = true;
    if (attachX) attachX->beginGesture();
    if (attachY) attachY->beginGesture();
    updateFromMouse(e.position);
}

void MorphXYPad::mouseDrag(const juce::MouseEvent& e) {
    if (isDragging)
        updateFromMouse(e.position);
}

void MorphXYPad::mouseUp(const juce::MouseEvent&) {
    if (isDragging) {
        isDragging = false;
        if (attachX) attachX->endGesture();
        if (attachY) attachY->endGesture();
    }
}

void MorphXYPad::mouseDoubleClick(const juce::MouseEvent&) {
    if (attachX) attachX->setValueAsCompleteGesture(0.5f);
    if (attachY) attachY->setValueAsCompleteGesture(0.5f);
    repaint();
}

bool MorphXYPad::isInterestedInDragSource(const SourceDetails& dragSourceDetails) {
    return dragSourceDetails.description.toString().startsWith("MONOLITH_MOD:");
}

void MorphXYPad::itemDragEnter(const SourceDetails&) {
    isDragHover = true;
    repaint();
}

void MorphXYPad::itemDragExit(const SourceDetails&) {
    isDragHover = false;
    repaint();
}

void MorphXYPad::itemDropped(const SourceDetails& dragSourceDetails) {
    isDragHover = false;
    const auto desc = dragSourceDetails.description.toString();
    if (desc.startsWith("MONOLITH_MOD:")) {
        const int srcInt = desc.fromFirstOccurrenceOf(":", false, false).getIntValue();
        if (srcInt >= 0 && srcInt < static_cast<int>(ModSource::Count)) {
            modMatrix.addRouteIfMissing(static_cast<ModSource>(srcInt), ModTarget::MorphX, 0.35f);
            refreshTelemetry();
            repaint();
        }
    }
}

void MorphXYPad::showContextMenu() {
    juce::PopupMenu menu;
    menu.setLookAndFeel(&getLookAndFeel());
    juce::Component::SafePointer<MorphXYPad> safeThis(this);

    const auto routesX = modMatrix.getRoutesForTarget(ModTarget::MorphX);
    const auto routesY = modMatrix.getRoutesForTarget(ModTarget::MorphY);
    if (!routesX.empty() || !routesY.empty()) {
        menu.addSectionHeader("ACTIVE MODULATION (-100%..+100%)");
        auto addRouteSlider = [&](const dsp::ModRoute& r, const juce::String& prefix) {
            menu.addCustomItem(1000 + r.slotIndex,
                               std::make_unique<ModDepthMenuItem>(
                                   modMatrix,
                                   r.slotIndex,
                                   prefix + modSourceShort(r.source),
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
        };
        for (const auto& r : routesX)
            addRouteSlider(r, "X: ");
        for (const auto& r : routesY)
            addRouteSlider(r, "Y: ");
        menu.addSeparator();
    }

    juce::PopupMenu assignXPos, assignXNeg, assignYPos, assignYNeg;
    for (int s = 0; s < static_cast<int>(ModSource::Count); ++s) {
        const auto src = static_cast<ModSource>(s);
        assignXPos.addItem(modSourceName(src), [safeThis, src]() {
            if (safeThis) {
                safeThis->modMatrix.addOrUpdateRoute(src, ModTarget::MorphX, 0.35f);
                safeThis->refreshTelemetry();
                safeThis->repaint();
            }
        });
        assignXNeg.addItem(modSourceName(src), [safeThis, src]() {
            if (safeThis) {
                safeThis->modMatrix.addOrUpdateRoute(src, ModTarget::MorphX, -0.35f);
                safeThis->refreshTelemetry();
                safeThis->repaint();
            }
        });
        assignYPos.addItem(modSourceName(src), [safeThis, src]() {
            if (safeThis) {
                safeThis->modMatrix.addOrUpdateRoute(src, ModTarget::MorphY, 0.35f);
                safeThis->refreshTelemetry();
                safeThis->repaint();
            }
        });
        assignYNeg.addItem(modSourceName(src), [safeThis, src]() {
            if (safeThis) {
                safeThis->modMatrix.addOrUpdateRoute(src, ModTarget::MorphY, -0.35f);
                safeThis->refreshTelemetry();
                safeThis->repaint();
            }
        });
    }
    menu.addSubMenu("Assign to Morph X (Positive)", assignXPos);
    menu.addSubMenu("Assign to Morph X (Inverted)", assignXNeg);
    menu.addSubMenu("Assign to Morph Y (Positive)", assignYPos);
    menu.addSubMenu("Assign to Morph Y (Inverted)", assignYNeg);
    menu.addSeparator();
    menu.addItem("Clear Morph X Modulation", [safeThis]() {
        if (safeThis) {
            safeThis->modMatrix.removeRoutesForTarget(ModTarget::MorphX);
            safeThis->refreshTelemetry();
            safeThis->repaint();
        }
    });
    menu.addItem("Clear Morph Y Modulation", [safeThis]() {
        if (safeThis) {
            safeThis->modMatrix.removeRoutesForTarget(ModTarget::MorphY);
            safeThis->refreshTelemetry();
            safeThis->repaint();
        }
    });
    menu.addSeparator();
    menu.addItem("Center X/Y (0.50, 0.50)", [safeThis]() {
        if (safeThis) {
            if (safeThis->attachX) safeThis->attachX->setValueAsCompleteGesture(0.5f);
            if (safeThis->attachY) safeThis->attachY->setValueAsCompleteGesture(0.5f);
        }
    });

    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this));
}

} // namespace monolith::ui
