#pragma once

#include "DspUtils.h"
#include <array>
#include <vector>

namespace monolith::dsp {

struct ReverbParams {
    float size       = 1.15f; // 0.2..2.0
    float decay      = 0.78f; // 0..1.0
    float damp       = 0.55f; // 0..1.0
    float shimmer    = 0.32f; // 0..1.0
    float loopPitchSt = -12.0f; // semitones
    float mix        = 0.42f; // 0..1.0
};

class AbyssalReverb {
public:
    static constexpr int kNumLines       = 8;
    static constexpr int kMaxLineSamples = 65536;
    static constexpr int kLoopBufSamples = 32768;

    void prepare(double sampleRate);
    void reset();
    void processBlock(float* left, float* right, int numSamples, const ReverbParams& p) noexcept;

private:
    static void hadamard8(std::array<float, kNumLines>& x) noexcept;

    double sr = 48000.0;
    float invSr = 1.0f / 48000.0f;

    // 8-channel FDN buffers & states
    std::array<std::vector<float>, kNumLines> delayLines;
    std::array<int, kNumLines> writeIdx {};
    std::array<float, kNumLines> lpfState {};
    std::array<float, kNumLines> hpfPrevIn {};
    std::array<float, kNumLines> hpfState {};
    std::array<float, kNumLines> lfoPhases {};

    // Stereo dual-head granular pitch-shifting micro-looper
    std::vector<float> loopBufL;
    std::vector<float> loopBufR;
    int loopWriteIdx = 0;
    float grainPhase = 0.0f;
    float shimmerFbL = 0.0f;
    float shimmerFbR = 0.0f;
    float shimmerLpL = 0.0f;
    float shimmerLpR = 0.0f;

    OnePoleSmooth smoothSize, smoothDecay, smoothDamp, smoothShimmer, smoothMix;
    bool smoothersSeeded = false;
};

} // namespace monolith::dsp
