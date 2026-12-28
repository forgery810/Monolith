#pragma once

#include "DspUtils.h"
#include <array>
#include <vector>

namespace monolith::dsp {

struct EngineParams {
    int   algo     = 0;     // 0..17
    float freqHz   = 110.0f;
    float tone     = 0.5f;  // 0..1
    float texture  = 0.5f;  // 0..1
    float extInL   = 0.0f;
    float extInR   = 0.0f;
};

class SoundEngine {
public:
    static constexpr int kMaxDelaySamples = 32768;
    static constexpr int kDelayMask       = kMaxDelaySamples - 1;

    SoundEngine() = default;

    void prepare(double sampleRate, uint32_t seedOffset = 1);
    void reset();
    void triggerNote(uint32_t seedOffset);

    void prepareBlock(const EngineParams& p) noexcept;
    void processSample(const EngineParams& p, float& outL, float& outR) noexcept;
    void processBlock(const EngineParams& p, const float* extInL, const float* extInR,
                      float* outL, float* outR, int numSamples) noexcept;

private:
    struct BiquadBp {
        float b0 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
        float z1L = 0.0f, z2L = 0.0f;
        float z1R = 0.0f, z2R = 0.0f;

        void setBandpass(float freq, float q, float sr) noexcept;
        void reset() noexcept { z1L = z2L = z1R = z2R = 0.0f; }
        void processStereo(float inL, float inR, float& outL, float& outR) noexcept;
    };

    struct ModalResonator {
        float y1 = 0.0f, y2 = 0.0f;
        float a1 = 0.0f, a2 = 0.0f, gain = 0.0f;
        void setFreq(float freq, float r, float sr) noexcept;
        void reset() noexcept { y1 = y2 = 0.0f; }
        float process(float x) noexcept;
    };

    void processBowedWaveguide(const EngineParams& p, float& outL, float& outR) noexcept;
    void processSawPulseSwarm(const EngineParams& p, float& outL, float& outR) noexcept;
    void processSubHarmOrgan(const EngineParams& p, float& outL, float& outR) noexcept;
    void processPhaseModBells(const EngineParams& p, float& outL, float& outR) noexcept;
    void processFormantChoir(const EngineParams& p, float& outL, float& outR) noexcept;
    void processHarmonicChord(const EngineParams& p, float& outL, float& outR) noexcept;

    void processGeigerCloud(const EngineParams& p, float& outL, float& outR) noexcept;
    void processTapeHiss(const EngineParams& p, float& outL, float& outR) noexcept;
    void processBitCrushHum(const EngineParams& p, float& outL, float& outR) noexcept;
    void processMetallicTube(const EngineParams& p, float& outL, float& outR) noexcept;
    void processHydroCavitation(const EngineParams& p, float& outL, float& outR) noexcept;
    void processIndustrialScrape(const EngineParams& p, float& outL, float& outR) noexcept;

    void processTubeOverdrive(const EngineParams& p, float& outL, float& outR) noexcept;
    void processPitchResonator(const EngineParams& p, float& outL, float& outR) noexcept;
    void processVocoder(const EngineParams& p, float& outL, float& outR) noexcept;
    void processFeedbackTank(const EngineParams& p, float& outL, float& outR) noexcept;

    void processLabSineOsc(const EngineParams& p, float& outL, float& outR) noexcept;
    void processHeterodyneDrift(const EngineParams& p, float& outL, float& outR) noexcept;

    void resetAlgorithmState(int oldAlgo, int newAlgo) noexcept;
    void prepareBlockForAlgo(const EngineParams& p, int algo) noexcept;

    double sr = 48000.0;
    float invSr = 1.0f / 48000.0f;
    FastRng rng;

    // Click-free algorithm switching state
    int   activeAlgo    = -1;
    int   pendingAlgo   = -1;
    int   algoFadePhase = 0;     // 0 = steady, 1 = fading out, 2 = fading in
    float algoFadeGain  = 1.0f;
    float algoFadeStep  = 1.0f / 576.0f;

    // Multi-oscillator phases
    std::array<float, 8> phasesL {};
    std::array<float, 8> phasesR {};
    std::array<float, 4> fmFeedback {};

    // Power-of-2 waveguide & feedback tank delay buffers
    std::vector<float> delayBufL;
    std::vector<float> delayBufR;
    int delayWriteIdx = 0;
    float wgLpL = 0.0f, wgLpR = 0.0f;

    // Formant & Filter banks
    std::array<BiquadBp, 3> formantFilters {};
    std::array<ModalResonator, 6> modalL {};
    std::array<ModalResonator, 6> modalR {};

    // Geiger / Cavitation state
    float geigerEnvL = 0.0f, geigerEnvR = 0.0f;
    float geigerOscPhaseL = 0.0f, geigerOscPhaseR = 0.0f;
    float geigerOscFreqL = 800.0f, geigerOscFreqR = 900.0f;
    float pinkStateL[3] {}, pinkStateR[3] {};

    // Bit-crush & S&H state
    float crushHoldL = 0.0f, crushHoldR = 0.0f;
    float crushCounter = 0.0f;

    // Cavitation bubbles
    struct Bubble {
        float phase = 0.0f;
        float freq  = 300.0f;
        float env   = 0.0f;
        float pan   = 0.5f;
    };
    std::array<Bubble, 4> bubbles {};

    // Input processors
    float prevExtL = 0.0f, prevExtR = 0.0f;
    float osLpL = 0.0f, osLpR = 0.0f;

    // Zero-crossing period tracker
    float ptEnv = 0.0f;
    float ptPrevSample = 0.0f;
    int   ptSamplesSinceZc = 0;
    float ptDetectedFreq = 110.0f;

    // 8-band Vocoder
    std::array<BiquadBp, 8> vocAnalysis {};
    std::array<BiquadBp, 8> vocSynthesis {};
    std::array<float, 8> vocEnvL {};
    std::array<float, 8> vocEnvR {};

    // Block-cached coefficients & transcendental results
    bool blockPrepared = false;
    float cachedGeigerDecay = 0.99f;
    float cachedBubbleDecay = 0.99f;
    float cachedOverdriveGain = 2.0f;
    float cachedOverdriveInvSqrt = 0.7f;
    float cachedVocEnvDecay = 0.998f;
    float cachedBowDelayL = 400.0f;
    float cachedBowDelayR = 402.0f;
    OnePoleSmooth smoothBowDelayL, smoothBowDelayR;
    OnePoleSmooth smoothOverdriveGain, smoothTankDelay, smoothResonDelay;
    bool bowDelaySeeded = false;
    bool overdriveSeeded = false;
    bool tankDelaySeeded = false;
    bool resonDelaySeeded = false;

    // Lab Sine Osc (12) & Heterodyne Drift (13) state
    float labBeatPhase = 0.0f;
    float labQuadSmooth = 0.0f;
    float labToneSmooth = 0.5f;
    bool  labSmoothSeeded = false;

    float hetVibPhaseL = 0.0f;
    float hetVibPhaseR = 0.25f;
    float hetWanderPhaseA = 0.0f;
    float hetWanderPhaseB = 0.37f;
    float hetVibRate = 5.1f;
    float hetToneSmooth = 0.5f;
    float hetTexSmooth = 0.5f;
    float hetPullL = 0.0f;
    float hetPullR = 0.0f;
    bool  hetSmoothSeeded = false;

    // Output tone / DC cleanup
    float toneLpL = 0.0f, toneLpR = 0.0f;
    DcBlocker dcL, dcR;
};

} // namespace monolith::dsp
