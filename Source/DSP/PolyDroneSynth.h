#pragma once

#include "DualMorphVoice.h"
#include "MicrotonalTuning.h"
#include <array>
#include <atomic>

namespace monolith::dsp {

struct SynthControlState {
    int   voiceMode         = 1;      // 0: Poly 6V, 1: Monolith Drone
    bool  droneLatch        = true;
    int   droneRootNote     = 36;
    float unisonDetuneCents = 22.0f;
    float stereoSpread      = 0.72f;
    VoiceRenderParams voiceParams;
};

class PolyDroneSynth {
public:
    static constexpr int kNumVoices = 6;

    void prepare(double sampleRate);
    void reset();
    void setVoiceMode(int mode, bool latch) noexcept {
        if (prevVoiceMode == -1) {
            prevVoiceMode = mode;
            prevDroneLatch = latch;
        }
    }

    void handleNoteOn(int channel, int midiNote, float velocity);
    void handleNoteOff(int channel, int midiNote);
    void handleSustainPedal(bool down);
    void handlePitchBend(int channel, int pitchWheelValue14);
    void handleChannelPressure(int channel, float pressure01);
    void handleSlideCC74(int channel, float slide01);
    void allNotesOff();

    void renderBlock(const SynthControlState& state,
                     const MicrotonalTuning& tuning,
                     const float* extInL, const float* extInR,
                     float* outL, float* outR,
                     int numSamples) noexcept;

    uint32_t getActiveVoiceMask() const noexcept {
        return activeVoiceMask.load(std::memory_order_relaxed);
    }

private:
    void triggerMonolithChord(int rootNote, float velocity, float detuneCents);
    void retuneMonolithChord(int rootNote) noexcept;
    void releaseMonolithVoices();
    int  allocatePolyVoice(int midiNote);

    double sr = 48000.0;
    std::array<DualMorphVoice, kNumVoices> voices {};
    std::array<bool, kNumVoices> sustainedByPedal {};
    DualMorphVoice extFxVoice;

    bool sustainDown = false;
    int  prevVoiceMode = -1;
    bool prevDroneLatch = false;
    int  currentDroneNote = 36;
    float globalBendSemis = 0.0f;
    std::atomic<uint32_t> activeVoiceMask { 0 };
};

} // namespace monolith::dsp
