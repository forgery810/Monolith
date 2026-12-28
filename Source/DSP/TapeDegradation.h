#pragma once

#include "DspUtils.h"
#include <array>

namespace monolith::dsp {

struct TapeParams {
    float wow      = 0.20f; // 0..1
    float wear     = 0.12f; // 0..1 (dropouts + mechanical grit)
    float sat      = 0.30f; // 0..1 (bias saturation)
    float decimate = 0.05f; // 0..1 (variable sample-rate decimation)
};

class TapeDegradation {
public:
    static constexpr int kDelayBufSize = 4096;

    void prepare(double sampleRate);
    void reset();
    void processBlock(float* left, float* right, int numSamples, const TapeParams& p) noexcept;

private:
    double sr = 48000.0;
    float invSr = 1.0f / 48000.0f;
    FastRng rng;

    std::array<float, kDelayBufSize> bufL {};
    std::array<float, kDelayBufSize> bufR {};
    int writeIdx = 0;

    float wowPhaseL = 0.0f, wowPhaseR = 0.22f;
    float flutterPhaseL = 0.0f, flutterPhaseR = 0.41f;

    // Oxide dropout state
    int dropoutSamplesLeft = 0;
    float dropoutTargetGain = 1.0f;
    float dropoutEnv = 1.0f;
    float wearLpL = 0.0f, wearLpR = 0.0f;
    float signalEnv = 0.0f;
    float signalEnvRelCoeff = 0.9999f;

    // Pre/de-emphasis saturation filter state
    float preHistL = 0.0f, preHistR = 0.0f;
    float deHistL  = 0.0f, deHistR  = 0.0f;

    // Decimator state
    float decCounter = 0.0f;
    float holdL = 0.0f, holdR = 0.0f;
    float decLpL = 0.0f, decLpR = 0.0f;

    // Click-free parameter smoothers
    OnePoleSmooth smoothWow, smoothWear, smoothSat, smoothDec;
    bool smoothersSeeded = false;
};

} // namespace monolith::dsp
