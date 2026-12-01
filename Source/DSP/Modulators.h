#pragma once

#include "DspUtils.h"
#include "../Parameters.h"
#include <array>
#include <atomic>

namespace monolith::dsp {

struct ModulatorParams {
    float lfo1Rate    = 0.08f;
    int   lfo1Shape   = 3;
    float lfo2Rate    = 0.025f;
    int   lfo2Shape   = 0;

    int   chaosType   = 0; // 0: Lorenz, 1: Rossler
    float chaosSpeed  = 0.65f;

    float turingRate  = 2.2f;
    float turingLock  = 0.65f;
    float turingSlew  = 0.25f;

    float envAttack   = 0.018f;
    float envRelease  = 0.28f;
    int   envSource   = 0; // 0: Synth Bus, 1: Live Input
};

struct ModulatorSnapshot {
    std::array<float, static_cast<size_t>(ModSource::Count)> values {};
    float chaosPlotX = 0.0f;
    float chaosPlotY = 0.0f;
    uint16_t turingBits = 0xA953u;
};

class ModulatorBank {
public:
    void prepare(double sampleRate);
    void reset();

    void setMidiModInputs(float aftertouch01, float modWheel01, float slide01) noexcept;

    // Tick modulators over a sub-block / block of `numSamples` with audio peak input
    void process(const ModulatorParams& p, int numSamples,
                 float synthPeak, float extPeak) noexcept;

    float getValue(ModSource s) const noexcept {
        return currentValues[static_cast<size_t>(s)];
    }

    const std::array<float, static_cast<size_t>(ModSource::Count)>& getAllValues() const noexcept {
        return currentValues;
    }

    // Lock-free telemetry reads for UI thread
    float getUiValue(ModSource s) const noexcept {
        return uiValues[static_cast<size_t>(s)].load(std::memory_order_relaxed);
    }
    float getUiChaosX() const noexcept { return uiChaosX.load(std::memory_order_relaxed); }
    float getUiChaosY() const noexcept { return uiChaosY.load(std::memory_order_relaxed); }
    uint16_t getUiTuringBits() const noexcept { return uiTuringBits.load(std::memory_order_relaxed); }

private:
    struct LfoState {
        float phase = 0.0f;
        float r0 = 0.0f, r1 = 0.0f, r2 = 0.0f, r3 = 0.0f;
        float shVal = 0.0f;
        float tick(float rateHz, int shape, float dtSec, FastRng& rng) noexcept;
    };

    double sr = 48000.0;
    FastRng rng;

    LfoState lfo1, lfo2;

    // Chaos attractor state
    double cx = 1.0, cy = 1.0, cz = 20.0;
    double rx = 0.5, ry = 0.5, rz = 0.5;
    int prevChaosType = 0;

    // Turing shift register
    float turingPhase = 0.0f;
    uint16_t turingReg = 0xA953u;
    float turingRaw = 0.0f;
    float turingSmoothed = 0.0f;

    // Envelope follower
    float envState = 0.0f;

    // MIDI / MPE smoothed CV
    float midiTarget = 0.0f;
    float midiSmoothed = 0.0f;

    std::array<float, static_cast<size_t>(ModSource::Count)> currentValues {};

    // Atomic UI telemetry
    std::array<std::atomic<float>, static_cast<size_t>(ModSource::Count)> uiValues {};
    std::atomic<float> uiChaosX { 0.0f };
    std::atomic<float> uiChaosY { 0.0f };
    std::atomic<uint16_t> uiTuringBits { 0xA953u };
};

} // namespace monolith::dsp
