#include "PolyDroneSynth.h"
#include "../Parameters.h"

#include <algorithm>

namespace monolith::dsp {

namespace {
constexpr std::array<float, PolyDroneSynth::kNumVoices> kUnisonSpreadFactor {
    -1.00f, -0.58f, -0.20f, 0.20f, 0.58f, 1.00f
};
constexpr std::array<float, PolyDroneSynth::kNumVoices> kVoicePanPositions {
    0.06f, 0.24f, 0.42f, 0.58f, 0.76f, 0.94f
};
} // namespace

void PolyDroneSynth::prepare(double sampleRate) {
    sr = std::max(8000.0, sampleRate);
    for (int i = 0; i < kNumVoices; ++i) {
        voices[static_cast<size_t>(i)].prepare(sr, i);
        sustainedByPedal[static_cast<size_t>(i)] = false;
    }
    extFxVoice.prepare(sr, kNumVoices);
    reset();
}

void PolyDroneSynth::reset() {
    for (int i = 0; i < kNumVoices; ++i) {
        voices[static_cast<size_t>(i)].reset();
        sustainedByPedal[static_cast<size_t>(i)] = false;
    }
    extFxVoice.reset();
    sustainDown = false;
    prevVoiceMode = -1;
    prevDroneLatch = false;
    globalBendSemis = 0.0f;
    activeVoiceMask.store(0, std::memory_order_relaxed);
}

void PolyDroneSynth::triggerMonolithChord(int rootNote, float velocity, float detuneCents) {
    currentDroneNote = std::max(0, std::min(127, rootNote));
    for (int i = 0; i < kNumVoices; ++i) {
        const float detune = kUnisonSpreadFactor[static_cast<size_t>(i)] * detuneCents;
        const float pan    = kVoicePanPositions[static_cast<size_t>(i)];
        voices[static_cast<size_t>(i)].noteOn(currentDroneNote, velocity, 1, detune, pan);
        sustainedByPedal[static_cast<size_t>(i)] = false;
    }
}

void PolyDroneSynth::retuneMonolithChord(int rootNote) noexcept {
    currentDroneNote = std::max(0, std::min(127, rootNote));
    for (int i = 0; i < kNumVoices; ++i)
        voices[static_cast<size_t>(i)].setMidiNote(currentDroneNote);
}

void PolyDroneSynth::releaseMonolithVoices() {
    for (int i = 0; i < kNumVoices; ++i) {
        voices[static_cast<size_t>(i)].noteOff();
        sustainedByPedal[static_cast<size_t>(i)] = false;
    }
}

int PolyDroneSynth::allocatePolyVoice(int midiNote) {
    // 1. Reuse voice already playing the same note
    for (int i = 0; i < kNumVoices; ++i) {
        if (voices[static_cast<size_t>(i)].isActive() &&
            voices[static_cast<size_t>(i)].getMidiNote() == midiNote) {
            return i;
        }
    }
    // 2. Find an idle voice
    for (int i = 0; i < kNumVoices; ++i) {
        if (!voices[static_cast<size_t>(i)].isActive())
            return i;
    }
    // 3. Steal oldest releasing voice
    int bestIdx = -1;
    uint64_t oldestAge = 0;
    for (int i = 0; i < kNumVoices; ++i) {
        if (!voices[static_cast<size_t>(i)].isHeld() &&
            voices[static_cast<size_t>(i)].getAge() >= oldestAge) {
            oldestAge = voices[static_cast<size_t>(i)].getAge();
            bestIdx = i;
        }
    }
    if (bestIdx >= 0)
        return bestIdx;

    // 4. Steal oldest active voice
    oldestAge = 0;
    bestIdx = 0;
    for (int i = 0; i < kNumVoices; ++i) {
        if (voices[static_cast<size_t>(i)].getAge() >= oldestAge) {
            oldestAge = voices[static_cast<size_t>(i)].getAge();
            bestIdx = i;
        }
    }
    return bestIdx;
}

void PolyDroneSynth::handleNoteOn(int channel, int midiNote, float velocity) {
    if (velocity <= 0.0f) {
        handleNoteOff(channel, midiNote);
        return;
    }

    currentDroneNote = std::max(0, std::min(127, midiNote));

    if (prevVoiceMode == 1) { // Monolith Drone unison mode
        triggerMonolithChord(midiNote, velocity, 20.0f);
        return;
    }

    const int idx = allocatePolyVoice(midiNote);
    sustainedByPedal[static_cast<size_t>(idx)] = false;
    const float pan = kVoicePanPositions[static_cast<size_t>(idx)];
    voices[static_cast<size_t>(idx)].noteOn(midiNote, velocity, channel, 0.0f, pan);
}

void PolyDroneSynth::handleNoteOff(int channel, int midiNote) {
    if (prevVoiceMode == 1) {
        if (!prevDroneLatch && midiNote == currentDroneNote)
            releaseMonolithVoices();
        return;
    }

    for (int i = 0; i < kNumVoices; ++i) {
        auto& v = voices[static_cast<size_t>(i)];
        if (v.isActive() && v.getMidiNote() == midiNote &&
            (channel <= 1 || v.getMidiChannel() == channel)) {
            if (sustainDown) {
                sustainedByPedal[static_cast<size_t>(i)] = true;
            } else {
                v.noteOff();
            }
        }
    }
}

void PolyDroneSynth::handleSustainPedal(bool down) {
    sustainDown = down;
    if (!down) {
        for (int i = 0; i < kNumVoices; ++i) {
            if (sustainedByPedal[static_cast<size_t>(i)]) {
                sustainedByPedal[static_cast<size_t>(i)] = false;
                voices[static_cast<size_t>(i)].noteOff();
            }
        }
    }
}

void PolyDroneSynth::handlePitchBend(int channel, int pitchWheelValue14) {
    const float norm = (static_cast<float>(pitchWheelValue14) - 8192.0f) / 8192.0f;
    const float semis = norm * 2.0f; // +/- 2 semitones standard (MPE bend also routed per channel)
    if (channel <= 1) {
        globalBendSemis = semis;
    } else {
        for (auto& v : voices) {
            if (v.isActive() && v.getMidiChannel() == channel)
                v.setMpePitch(norm * 24.0f);
        }
    }
}

void PolyDroneSynth::handleChannelPressure(int channel, float pressure01) {
    for (auto& v : voices) {
        if (v.isActive() && (channel <= 1 || v.getMidiChannel() == channel))
            v.setMpePressure(pressure01);
    }
}

void PolyDroneSynth::handleSlideCC74(int channel, float slide01) {
    for (auto& v : voices) {
        if (v.isActive() && (channel <= 1 || v.getMidiChannel() == channel))
            v.setMpeSlide(slide01);
    }
}

void PolyDroneSynth::allNotesOff() {
    sustainDown = false;
    for (int i = 0; i < kNumVoices; ++i) {
        sustainedByPedal[static_cast<size_t>(i)] = false;
        voices[static_cast<size_t>(i)].noteOff();
    }
}

void PolyDroneSynth::renderBlock(const SynthControlState& state,
                                 const MicrotonalTuning& tuning,
                                 const float* extInL, const float* extInR,
                                 float* outL, float* outR,
                                 int numSamples) noexcept {
    // Handle Voice Mode / Drone Latch transitions cleanly
    if (prevVoiceMode == -1) {
        prevVoiceMode = state.voiceMode;
        prevDroneLatch = state.droneLatch;
        if (state.voiceMode == 1 && state.droneLatch)
            triggerMonolithChord(state.droneRootNote, 0.88f, state.unisonDetuneCents);
    } else if (state.voiceMode != prevVoiceMode) {
        if (state.voiceMode == 1) {
            // Switched into Monolith Drone
            if (state.droneLatch) {
                triggerMonolithChord(state.droneRootNote, 0.88f, state.unisonDetuneCents);
            } else {
                allNotesOff();
            }
        } else {
            // Switched into Poly 6V
            allNotesOff();
        }
        prevVoiceMode = state.voiceMode;
        prevDroneLatch = state.droneLatch;
    }

    if (state.voiceMode == 1) {
        if (state.droneLatch && !prevDroneLatch) {
            triggerMonolithChord(state.droneRootNote, 0.88f, state.unisonDetuneCents);
        } else if (!state.droneLatch && prevDroneLatch) {
            releaseMonolithVoices();
        } else if (state.droneLatch) {
            // Keep drone root synced if user adjusts Drone Root parameter while latched
            bool anyHeld = false;
            for (const auto& v : voices) {
                if (v.isHeld()) {
                    anyHeld = true;
                    break;
                }
            }
            if (!anyHeld) {
                triggerMonolithChord(state.droneRootNote, 0.88f, state.unisonDetuneCents);
            } else if (currentDroneNote != state.droneRootNote) {
                retuneMonolithChord(state.droneRootNote);
            }
        }
        prevDroneLatch = state.droneLatch;

        // Live-update unison detune spread
        for (int i = 0; i < kNumVoices; ++i) {
            voices[static_cast<size_t>(i)].setUnisonOffsets(
                kUnisonSpreadFactor[static_cast<size_t>(i)] * state.unisonDetuneCents,
                kVoicePanPositions[static_cast<size_t>(i)]);
        }
    } else {
        for (int i = 0; i < kNumVoices; ++i) {
            voices[static_cast<size_t>(i)].setUnisonOffsets(0.0f, kVoicePanPositions[static_cast<size_t>(i)]);
        }
    }

    VoiceRenderParams vp = state.voiceParams;
    vp.globalBendSt = globalBendSemis;

    // Polyphonic headroom scaling (~1/sqrt(6) ~ 0.42)
    constexpr float kVoiceScale = 0.42f;
    std::fill(outL, outL + numSamples, 0.0f);
    std::fill(outR, outR + numSamples, 0.0f);

    bool anySynthVoiceActive = false;
    for (int i = 0; i < kNumVoices; ++i) {
        if (!voices[static_cast<size_t>(i)].isActive())
            continue;
        anySynthVoiceActive = true;
        voices[static_cast<size_t>(i)].renderBlockAccum(
            vp, tuning, extInL, extInR, state.stereoSpread, kVoiceScale, outL, outR, numSamples);
    }

    // Free-run external stereo FX processing for algorithms 13..16 (indices 12..15)
    // when no MIDI/drone synth voices are active so live audio passes through immediately.
    const bool aIsExt = vp.aEnabled && isExternalInputAlgo(vp.aAlgo);
    const bool bIsExt = vp.bEnabled && isExternalInputAlgo(vp.bAlgo);
    if (!anySynthVoiceActive && (aIsExt || bIsExt) && extInL != nullptr) {
        if (!extFxVoice.isHeld())
            extFxVoice.noteOn(state.droneRootNote, 1.0f, 1, 0.0f, 0.5f);
        VoiceRenderParams fxVp = vp;
        fxVp.aEnabled      = aIsExt;
        fxVp.bEnabled      = bIsExt;
        fxVp.ampAttackSec  = 0.01f;
        fxVp.ampReleaseSec = 0.12f;
        extFxVoice.renderBlockAccum(fxVp, tuning, extInL, extInR, state.stereoSpread, 1.0f, outL, outR, numSamples);
    } else if (extFxVoice.isHeld()) {
        extFxVoice.noteOff();
    }

    uint32_t mask = 0;
    for (int i = 0; i < kNumVoices; ++i) {
        if (voices[static_cast<size_t>(i)].isActive() && voices[static_cast<size_t>(i)].getEnvLevel() > 0.01f)
            mask |= (1u << static_cast<uint32_t>(i));
    }
    activeVoiceMask.store(mask, std::memory_order_relaxed);
}

} // namespace monolith::dsp
