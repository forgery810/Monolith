#include "WaterfallSpectrogram.h"
#include "../DSP/DspUtils.h"
#include <algorithm>
#include <cmath>

namespace monolith::ui {

WaterfallSpectrogram::WaterfallSpectrogram(dsp::WaterfallFifo& fifo)
    : waterfallFifo(fifo)
{
    pendingFrames.reserve(64);
    waterfallImg = juce::Image(juce::Image::ARGB, kImgWidth, kImgHeight, true);
    resetCanvas();
}

juce::Colour WaterfallSpectrogram::mapIntensity(float v) noexcept {
    const float t = dsp::clamp01(v);
    if (t < 0.015f)
        return Palette::wfStop0;
    if (t < 0.42f) {
        const float u = (t - 0.015f) / 0.405f;
        return Palette::wfStop0.interpolatedWith(Palette::wfStop1, u);
    }
    if (t < 0.76f) {
        const float u = (t - 0.42f) / 0.34f;
        return Palette::wfStop1.interpolatedWith(Palette::wfStop2, u);
    }
    const float u = (t - 0.76f) / 0.24f;
    return Palette::wfStop2.interpolatedWith(Palette::wfStop3, u);
}

void WaterfallSpectrogram::rebuildPaletteLut() {
    for (int i = 0; i < 256; ++i) {
        const juce::Colour c = mapIntensity(static_cast<float>(i) / 255.0f);
        colourLut[static_cast<size_t>(i)] = c;

        juce::PixelARGB px;
        px.setARGB(c.getAlpha(), c.getRed(), c.getGreen(), c.getBlue());
        px.premultiply();
        pixelLut[static_cast<size_t>(i)] = px;
    }
}

void WaterfallSpectrogram::renderHistoryToImage() {
    if (waterfallImg.isNull())
        return;

    juce::Image::BitmapData bd(waterfallImg, juce::Image::BitmapData::writeOnly);

    if (bd.pixelFormat == juce::Image::ARGB && bd.pixelStride == static_cast<int>(sizeof(juce::PixelARGB))) {
        for (int y = 0; y < kImgHeight; ++y) {
            const int srcRow = (headRow + y) % kImgHeight;
            const auto& rowData = history[static_cast<size_t>(srcRow)];
            auto* dstRow = reinterpret_cast<juce::PixelARGB*>(bd.getLinePointer(y));
            for (int x = 0; x < kImgWidth; ++x)
                dstRow[x] = pixelLut[rowData[static_cast<size_t>(x)]];
        }
    } else {
        for (int y = 0; y < kImgHeight; ++y) {
            const int srcRow = (headRow + y) % kImgHeight;
            const auto& rowData = history[static_cast<size_t>(srcRow)];
            for (int x = 0; x < kImgWidth; ++x)
                bd.setPixelColour(x, y, colourLut[rowData[static_cast<size_t>(x)]]);
        }
    }
}

void WaterfallSpectrogram::resetCanvas() {
    for (auto& row : history)
        row.fill(0);
    headRow = 0;
    rebuildPaletteLut();
    renderHistoryToImage();
    repaint();
}

void WaterfallSpectrogram::refreshTheme() {
    rebuildPaletteLut();
    renderHistoryToImage();
    repaint();
}

void WaterfallSpectrogram::tick() {
    const int n = waterfallFifo.popAll(pendingFrames);
    if (n <= 0)
        return;

    for (const auto& frame : pendingFrames) {
        headRow = (headRow == 0) ? (kImgHeight - 1) : (headRow - 1);
        auto& dstRow = history[static_cast<size_t>(headRow)];
        for (int x = 0; x < kImgWidth; ++x) {
            const float norm = dsp::clamp01(frame.bins[static_cast<size_t>(x)]);
            const int q = std::max(0, std::min(255, static_cast<int>(std::lround(norm * 255.0f))));
            dstRow[static_cast<size_t>(x)] = static_cast<uint8_t>(q);
        }
    }

    renderHistoryToImage();
    repaint();
}

void WaterfallSpectrogram::paint(juce::Graphics& g) {
    auto b = getLocalBounds().toFloat();
    g.setColour(Palette::bayDark);
    g.fillRect(b);

    g.setImageResamplingQuality(juce::Graphics::mediumResamplingQuality);
    g.drawImage(waterfallImg, b);

    // Log-frequency grid markers matching SpectralEngine displayBinEdges (35 Hz .. 18000 Hz)
    struct FreqMark { float hz; const char* lbl; };
    static constexpr std::array<FreqMark, 4> kMarks {{
        { 100.0f,  "100" },
        { 500.0f,  "500" },
        { 2000.0f, "2k" },
        { 8000.0f, "8k" }
    }};

    const float logMin = std::log(35.0f);
    const float logMax = std::log(18000.0f);

    g.setFont(BrutalistLookAndFeel::monoFont(9.5f, true));
    for (const auto& m : kMarks) {
        const float norm = (std::log(m.hz) - logMin) / (logMax - logMin);
        const float gx = b.getX() + norm * b.getWidth();
        g.setColour(Palette::gridLine.withAlpha(0.22f));
        g.drawLine(gx, b.getY(), gx, b.getBottom(), 0.8f);
        g.setColour(Palette::textMuted);
        g.drawText(m.lbl, juce::Rectangle<float>(gx + 3.0f, b.getBottom() - 14.0f, 32.0f, 13.0f),
                   juce::Justification::centredLeft, false);
    }

    // Subtle dark pill behind title so it remains legible over bright spectral activity
    const float pillW = std::min(142.0f, std::max(40.0f, b.getWidth() - 8.0f));
    auto titleRect = juce::Rectangle<float>(b.getX() + 4.0f, b.getY() + 4.0f, pillW, 15.0f);
    g.setColour(Palette::bayDark.withAlpha(0.68f));
    g.fillRect(titleRect);

    g.setFont(BrutalistLookAndFeel::uiFont(10.0f, true));
    g.setColour(Palette::textMuted);
    g.drawText("SPECTRAL WATERFALL", titleRect.reduced(3.0f, 0.0f), juce::Justification::centredLeft, false);

    g.setColour(Palette::panelBorder);
    g.drawRect(b, 1.0f);
}

} // namespace monolith::ui
