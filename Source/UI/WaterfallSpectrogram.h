#pragma once

#include <JuceHeader.h>
#include "../DSP/SpectralEngine.h"
#include "BrutalistLookAndFeel.h"
#include <array>
#include <cstdint>
#include <vector>

namespace monolith::ui {

class WaterfallSpectrogram : public juce::Component {
public:
    static constexpr int kImgWidth  = dsp::WaterfallFrame::kNumDisplayBins; // 128
    static constexpr int kImgHeight = 140;

    explicit WaterfallSpectrogram(dsp::WaterfallFifo& fifo);

    void tick();
    void resetCanvas();
    void refreshTheme();
    void paint(juce::Graphics& g) override;

private:
    static juce::Colour mapIntensity(float v) noexcept;
    void rebuildPaletteLut();
    void renderHistoryToImage();

    dsp::WaterfallFifo& waterfallFifo;
    std::vector<dsp::WaterfallFrame> pendingFrames;
    std::array<std::array<uint8_t, kImgWidth>, kImgHeight> history {};
    int headRow = 0;

    std::array<juce::Colour, 256> colourLut {};
    std::array<juce::PixelARGB, 256> pixelLut {};
    juce::Image waterfallImg;
};

} // namespace monolith::ui
