#pragma once

#include <JuceHeader.h>
#include "../PluginProcessor.h"
#include "BrutalistLookAndFeel.h"
#include <vector>

namespace monolith::ui {

class LissajousScope : public juce::Component {
public:
    explicit LissajousScope(ScopeFifo& fifo);

    void tick();
    void resetCanvas();
    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    ScopeFifo& scopeFifo;
    std::vector<ScopeSamplePair> sampleBuf;
    juce::Image phosphorImage;
    float correlation = 1.0f;
};

} // namespace monolith::ui
