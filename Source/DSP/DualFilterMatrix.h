#pragma once

#include "DspUtils.h"
#include <array>
#include <vector>

namespace monolith::dsp {

struct FilterMatrixParams {
    int   topology   = 0;      // 0: Series, 1: Parallel, 2: Stereo Split
    int   flt1Type   = 0;      // 0: LP, 1: BP, 2: HP, 3: Notch, 4: Comb
    float flt1Cutoff = 2400.0f;
    float flt1Res    = 0.28f;
    int   flt2Type   = 1;
    float flt2Cutoff = 780.0f;
    float flt2Res    = 0.35f;
    float drive      = 0.22f;
};

class DualFilterMatrix {
public:
    void prepare(double sampleRate);
    void reset();
    void processBlock(float* left, float* right, int numSamples, const FilterMatrixParams& p) noexcept;

private:
    struct StereoFilterUnit {
        static constexpr int kMaxCombSamples = 16384;
        static constexpr int kCombMask       = kMaxCombSamples - 1;

        double sr = 48000.0;
        float invSr = 1.0f / 48000.0f;
        float ic1L = 0.0f, ic2L = 0.0f;
        float ic1R = 0.0f, ic2R = 0.0f;

        // Cached SVF tuning coefficients
        float cachedCut = -1.0f, cachedRes = -1.0f;
        float g = 0.1f, k = 1.4f, a1 = 0.5f, a2 = 0.05f, a3 = 0.005f;

        std::vector<float> combL;
        std::vector<float> combR;
        int combIdx = 0;

        int   activeType    = -1;
        int   pendingType   = -1;
        int   typeFadePhase = 0;
        float typeFadeGain  = 1.0f;
        float typeFadeStep  = 1.0f / 384.0f;

        void prepare(double sampleRate);
        void reset();
        void processSample(int type, float cutoffHz, float res, float preDrive, float invSqrtPreDrive,
                           float inL, float inR, float& outL, float& outR) noexcept;
    };

    double sr = 48000.0;
    StereoFilterUnit filter1;
    StereoFilterUnit filter2;
    OnePoleSmooth smoothCut1, smoothCut2, smoothRes1, smoothRes2, smoothDrive;
    bool smoothersSeeded = false;

    int   activeTopology    = -1;
    int   pendingTopology   = -1;
    int   topoFadePhase     = 0;
    float topoFadeGain      = 1.0f;
    float topoFadeStep      = 1.0f / 384.0f;
};

} // namespace monolith::dsp
