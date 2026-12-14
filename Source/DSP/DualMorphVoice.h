#pragma once

#include "DspUtils.h"
#include "EngineAlgorithms.h"
#include "MicrotonalTuning.h"
#include <array>

namespace monolith::dsp {

struct VoiceRenderParams {
    bool  aEnabled     = true;
    int   aAlgo        = 0;
    float aPitchSt     = 0.0f;
    float aFineCents   = 0.0f;
    float aTone        = 0.5f;
    float aTexture     = 0.5f;
    float aLevel       = 0.85f;

    bool  bEnabled     = true;
    int   bAlgo        = 10;
    float bPitchSt     = -12.0f;
    float bFineCents   = 0.0f;
    float bTone        = 0.5f;
    float bTexture     = 0.5f;
    float bLevel       = 0.80f;

    float morphX       = 0.5f;
    float morphY       = 0.35f;
    int   morphMode    = 0; // 0: Auto X/Y, 1: Blend Only, 2: Ring Mod, 3: Spectral X-Conv

    float analogDrift  = 0.25f;
    float ampAttackSec = 0.3f;
    float ampReleaseSec= 1.5f;
    float globalBendSt = 0.0f;
};

class DualMorphVoice {
public:
    void prepare(double sampleRate, int voiceIndex);
    void reset();

    void noteOn(int midiNote, float velocity, int channel, float unisonDetuneCents, float panPos);
    void noteOff();
    void forceSilent();

    void setUnisonOffsets(float detuneCents, float panPos) noexcept;
    void setMidiNote(int note) noexcept { midiNote = note; }
    void setMpePitch(float bendSemis) noexcept { mpeBendSt = bendSemis; }
    void setMpePressure(float pressure) noexcept { mpePressure = clamp01(pressure); }
    void setMpeSlide(float slide) noexcept { mpeSlide = clamp01(slide); }

    bool isActive() const noexcept { return stage != Stage::Idle; }
    bool isHeld() const noexcept { return gateOpen; }
    int  getMidiNote() const noexcept { return midiNote; }
    int  getMidiChannel() const noexcept { return midiChannel; }
    uint64_t getAge() const noexcept { return ageCounter; }
    float getEnvLevel() const noexcept { return envLevel; }

    void renderSample(const VoiceRenderParams& vp,
                      const MicrotonalTuning& tuning,
                      float extInL, float extInR,
                      float stereoSpread,
                      float& outL, float& outR) noexcept;

    void renderBlockAccum(const VoiceRenderParams& vp,
                          const MicrotonalTuning& tuning,
                          const float* extInL, const float* extInR,
                          float stereoSpread, float voiceScale,
                          float* outL, float* outR, int numSamples) noexcept;

private:
    enum class Stage { Idle, Attack, Sustain, Release };

    // 2-pole State Variable Bandpass / Cross-Convolver band
    struct XConvBand {
        float ic1L = 0.0f, ic2L = 0.0f;
        float ic1R = 0.0f, ic2R = 0.0f;
        float g = 0.1f, k = 0.7f, a1 = 0.0f, a2 = 0.0f, a3 = 0.0f;
        float envL = 0.0f, envR = 0.0f;

        void setFreq(float freqHz, float q, float sr) noexcept;
        void reset() noexcept { ic1L = ic2L = ic1R = ic2R = envL = envR = 0.0f; }
        void processBand(float inL, float inR, float& bpL, float& bpR) noexcept;
    };

    double sr = 48000.0;
    int voiceIdx = 0;
    int midiNote = 36;
    int midiChannel = 1;
    float velocityGain = 1.0f;
    float unisonCents = 0.0f;
    float voicePan = 0.5f; // 0 = left, 1 = right
    bool gateOpen = false;
    Stage stage = Stage::Idle;
    float envLevel = 0.0f;
    uint64_t ageCounter = 0;

    float mpeBendSt   = 0.0f;
    float mpePressure = 0.0f;
    float mpeSlide    = 0.0f;

    // Analog drift oscillators
    float driftPhaseA = 0.0f;
    float driftPhaseB = 0.37f;
    float driftTargetA = 0.0f;
    float driftTargetB = 0.0f;
    float driftValA = 0.0f;
    float driftValB = 0.0f;
    FastRng rng;

    SoundEngine layerA;
    SoundEngine layerB;

    // Per-voice parameter smoothers & click-free morphMode / generator power transitions
    OnePoleSmooth smoothMorphX, smoothMorphY, smoothLevelA, smoothLevelB;
    OnePoleSmooth smoothBaseFreq1, smoothBaseFreq2;
    bool smoothersSeeded = false;
    bool baseFreqSeeded = false;
    bool powerSeeded = false;
    float powerGainA = 1.0f;
    float powerGainB = 1.0f;
    float powerFadeStep = 1.0f / 480.0f;
    bool layerANeedsReset = false;
    bool layerBNeedsReset = false;
    int   activeMorphMode = -1;
    int   pendingMorphMode = -1;
    int   morphModeFadePhase = 0; // 0 = steady, 1 = fading out, 2 = fading in
    float morphModeFadeGain  = 1.0f;
    float morphModeFadeStep  = 1.0f / 384.0f;

    // 4-band stereo Spectral Cross-Convolver banks for A & B
    std::array<XConvBand, 4> xconvA {};
    std::array<XConvBand, 4> xconvB {};
};

} // namespace monolith::dsp
