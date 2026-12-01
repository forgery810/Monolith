#include "LissajousScope.h"
#include "../DSP/DspUtils.h"
#include <cmath>

namespace monolith::ui {

LissajousScope::LissajousScope(ScopeFifo& fifo)
    : scopeFifo(fifo)
{
    sampleBuf.reserve(1024);
}

void LissajousScope::resetCanvas() {
    if (!phosphorImage.isNull()) {
        juce::Graphics ig(phosphorImage);
        ig.fillAll(Palette::bayDark);
    }
    repaint();
}

void LissajousScope::resized() {
    const int w = std::max(32, getWidth());
    const int h = std::max(32, getHeight());
    phosphorImage = juce::Image(juce::Image::ARGB, w, h, true);
    resetCanvas();
}

void LissajousScope::tick() {
    if (phosphorImage.isNull())
        return;

    const int n = scopeFifo.popAvailable(sampleBuf, 768);

    juce::Graphics ig(phosphorImage);
    // Phosphor persistence decay
    ig.setColour(Palette::bayDark.withAlpha(0.24f));
    ig.fillAll();

    if (n <= 1) {
        repaint();
        return;
    }

    const float w = static_cast<float>(phosphorImage.getWidth());
    const float h = static_cast<float>(phosphorImage.getHeight() - 12); // reserve bottom 12px for correlation meter
    const float cx = w * 0.5f;
    const float cy = h * 0.5f;
    const float scale = std::min(w, h) * 0.44f;

    float sumLR = 0.0f, sumLL = 1.0e-7f, sumRR = 1.0e-7f;

    auto toPoint = [&](const ScopeSamplePair& s) noexcept -> juce::Point<float> {
        // 45-degree rotated Mid/Side Lissajous coordinates
        const float mid  = (s.l + s.r) * 0.7071f;
        const float side = (s.l - s.r) * 0.7071f;
        const float px = cx + dsp::clampf(side, -1.1f, 1.1f) * scale;
        const float py = cy - dsp::clampf(mid,  -1.1f, 1.1f) * scale;
        return { px, py };
    };

    juce::Path trace;
    auto prevPt = toPoint(sampleBuf[0]);
    trace.startNewSubPath(prevPt);

    for (int i = 0; i < n; ++i) {
        const auto& s = sampleBuf[static_cast<size_t>(i)];
        sumLR += s.l * s.r;
        sumLL += s.l * s.l;
        sumRR += s.r * s.r;

        if (i > 0 && (i & 1) == 0) {
            const auto pt = toPoint(s);
            trace.lineTo(pt);
        }
    }

    const float instantCorr = sumLR / std::sqrt(sumLL * sumRR);
    if (std::isfinite(instantCorr))
        correlation = dsp::lerpf(correlation, dsp::clampf(instantCorr, -1.0f, 1.0f), 0.18f);

    // Outer subtle phosphor bloom + crisp trace
    ig.setColour(Palette::scopeGlow.withAlpha(0.38f));
    ig.strokePath(trace, juce::PathStrokeType(2.0f));
    ig.setColour(Palette::scopeCore.withAlpha(0.92f));
    ig.strokePath(trace, juce::PathStrokeType(1.0f));

    repaint();
}

void LissajousScope::paint(juce::Graphics& g) {
    auto b = getLocalBounds().toFloat();
    g.setColour(Palette::bayDark);
    g.fillRect(b);

    if (!phosphorImage.isNull())
        g.drawImageAt(phosphorImage, 0, 0);

    auto plotArea = b.withTrimmedBottom(12.0f);
    const float cx = plotArea.getCentreX();
    const float cy = plotArea.getCentreY();

    // Technical axis ticks & L/R diagonal grid
    g.setColour(Palette::gridDim.withAlpha(0.65f));
    g.drawLine(cx, plotArea.getY(), cx, plotArea.getBottom(), 0.7f);
    g.drawLine(plotArea.getX(), cy, plotArea.getRight(), cy, 0.7f);
    g.drawLine(plotArea.getX() + 6.0f, plotArea.getY() + 6.0f,
               plotArea.getRight() - 6.0f, plotArea.getBottom() - 6.0f, 0.5f);
    g.drawLine(plotArea.getRight() - 6.0f, plotArea.getY() + 6.0f,
               plotArea.getX() + 6.0f, plotArea.getBottom() - 6.0f, 0.5f);
    g.drawEllipse(plotArea.reduced(10.0f), 0.6f);

    // Label top-left
    g.setFont(BrutalistLookAndFeel::uiFont(10.0f, true));
    g.setColour(Palette::textMuted);
    g.drawText("XY PHASE", plotArea.reduced(5.0f).removeFromTop(13.0f), juce::Justification::topLeft, false);

    // Bottom correlation meter (-1 .. 0 .. +1)
    auto corrBar = b.removeFromBottom(14.0f).reduced(2.0f, 2.0f);
    g.setColour(Palette::obsidian);
    g.fillRect(corrBar);
    g.setColour(Palette::gridDim);
    g.drawRect(corrBar, 0.8f);

    const float midX = corrBar.getCentreX();
    const float halfW = corrBar.getWidth() * 0.5f;
    const float barLen = std::abs(correlation) * halfW;
    g.setColour(correlation >= 0.0f ? Palette::accent : Palette::oxideRed);
    if (correlation >= 0.0f)
        g.fillRect(midX, corrBar.getY() + 1.0f, barLen, corrBar.getHeight() - 2.0f);
    else
        g.fillRect(midX - barLen, corrBar.getY() + 1.0f, barLen, corrBar.getHeight() - 2.0f);

    g.setColour(Palette::gridLine.withAlpha(0.6f));
    g.drawLine(midX, corrBar.getY(), midX, corrBar.getBottom(), 1.0f);

    g.setFont(BrutalistLookAndFeel::monoFont(9.0f, true));
    g.setColour(Palette::textPrimary);
    g.drawText("-1", corrBar.reduced(3.0f, 0.0f), juce::Justification::centredLeft, false);
    g.drawText("+1", corrBar.reduced(3.0f, 0.0f), juce::Justification::centredRight, false);

    g.setColour(Palette::panelBorder);
    g.drawRect(getLocalBounds().toFloat(), 1.0f);
}

} // namespace monolith::ui
