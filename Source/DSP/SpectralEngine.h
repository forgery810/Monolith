#pragma once

#include <JuceHeader.h>
#include "DspUtils.h"
#include <array>
#include <vector>

namespace monolith::dsp {

struct SpectralParams {
    bool  enabled = true;
    bool  freeze  = false;
    float smear   = 0.35f; // 0..1
    float shiftSt = 0.0f;  // -12..+12 semitones
    float tilt    = 0.0f;  // -1..+1
    float mix     = 0.45f; // 0..1
};

struct WaterfallFrame {
    static constexpr int kNumDisplayBins = 128;
    std::array<float, kNumDisplayBins> bins {};
};

class WaterfallFifo {
public:
    static constexpr int kCapacity = 64;

    void push(const WaterfallFrame& frame) noexcept {
        int start1, size1, start2, size2;
        fifo.prepareToWrite(1, start1, size1, start2, size2);
        if (size1 > 0)
            frames[static_cast<size_t>(start1)] = frame;
        fifo.finishedWrite(size1);
    }

    int popAll(std::vector<WaterfallFrame>& out) {
        out.clear();
        const int ready = fifo.getNumReady();
        if (ready <= 0)
            return 0;

        int start1, size1, start2, size2;
        fifo.prepareToRead(ready, start1, size1, start2, size2);
        for (int i = 0; i < size1; ++i)
            out.push_back(frames[static_cast<size_t>(start1 + i)]);
        for (int i = 0; i < size2; ++i)
            out.push_back(frames[static_cast<size_t>(start2 + i)]);
        fifo.finishedRead(size1 + size2);
        return size1 + size2;
    }

private:
    juce::AbstractFifo fifo { kCapacity };
    std::array<WaterfallFrame, kCapacity> frames {};
};

class SpectralEngine {
public:
    static constexpr int kFftOrder = 11;
    static constexpr int kFftSize  = 1 << kFftOrder; // 2048
    static constexpr int kHopSize  = kFftSize / 4;   // 512
    static constexpr int kNumBins  = kFftSize / 2 + 1;

    SpectralEngine();

    void prepare(double sampleRate);
    void reset();

    void processBlock(float* left, float* right, int numSamples,
                      const SpectralParams& params,
                      WaterfallFifo* waterfallOut = nullptr) noexcept;

    int getLatencySamples() const noexcept { return kFftSize; }

private:
    void processFftFrame(const SpectralParams& params, WaterfallFifo* waterfallOut) noexcept;
    void processBypassedWaterfallFrame(WaterfallFifo* waterfallOut) noexcept;
    void pushWaterfallFromMagnitudes(const float* magL, const float* magR, WaterfallFifo* waterfallOut) noexcept;
    void processChannelFrame(int ch, const SpectralParams& params, std::array<float, kNumBins>& outMag) noexcept;
    void updateTiltTable(float tiltParam) noexcept;

    double sr = 48000.0;
    juce::dsp::FFT fft { kFftOrder };
    FastRng rng;

    std::array<float, kFftSize> hannWindow {};
    std::array<float, kNumBins> tiltTable {};
    float cachedTilt = -99.0f;

    // Per-channel circular input & OLA output accumulation buffers
    std::array<std::array<float, kFftSize>, 2> inRing {};
    std::array<std::array<float, kFftSize>, 2> outRing {};
    std::array<std::array<float, kFftSize>, 2> dryDelayRing {};
    int ringWriteIdx = 0;
    int hopCounter = 0;
    int waterfallSkipCounter = 0;
    bool wasFrozen = false;
    bool bypassSeeded = false;
    bool wetNeedsReset = false;
    float wetEnableGain = 1.0f;
    float wetFadeStep = 1.0f / 480.0f;
    OnePoleSmooth smoothMix;
    bool mixSeeded = false;

    // Spectral state per channel
    std::array<std::array<float, kNumBins>, 2> prevInPhase {};
    std::array<std::array<float, kNumBins>, 2> synthPhase {};
    std::array<std::array<float, kNumBins>, 2> storedMag {};
    std::array<std::array<float, kNumBins>, 2> tempMag {};
    std::array<std::array<float, kNumBins>, 2> tempFreq {};

    // Pre-allocated Real-Only FFT scratch buffer (size 2 * N as required by JUCE FFT)
    std::array<float, kFftSize * 2> realFftBuf {};

    // Precomputed log-spaced bin mapping for 128-band waterfall display
    std::array<int, WaterfallFrame::kNumDisplayBins + 1> displayBinEdges {};
};

} // namespace monolith::dsp
