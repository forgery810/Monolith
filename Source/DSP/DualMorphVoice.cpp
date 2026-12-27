#include "DualMorphVoice.h"

#include <algorithm>
#include <cmath>

namespace monolith::dsp {

void DualMorphVoice::XConvBand::setFreq(float freqHz, float q, float sr) noexcept {
    const float fc = clampf(freqHz, 30.0f, sr * 0.43f);
    g = fastTanPi(fc / sr);
    k = 1.0f / clampf(q, 0.4f, 12.0f);
    a1 = 1.0f / (1.0f + g * (g + k));
    a2 = g * a1;
    a3 = g * a2;
}

void DualMorphVoice::XConvBand::processBand(float inL, float inR, float& bpL, float& bpR) noexcept {
    const float v3L = inL - ic2L;
    const float v1L = a1 * ic1L + a2 * v3L;
    const float v2L = ic2L + a2 * ic1L + a3 * v3L;
    ic1L = sanitizeState(2.0f * v1L - ic1L, 6.0f);
    ic2L = sanitizeState(2.0f * v2L - ic2L, 6.0f);
    bpL = v1L;

    const float v3R = inR - ic2R;
    const float v1R = a1 * ic1R + a2 * v3R;
    const float v2R = ic2R + a2 * ic1R + a3 * v3R;
    ic1R = sanitizeState(2.0f * v1R - ic1R, 6.0f);
    ic2R = sanitizeState(2.0f * v2R - ic2R, 6.0f);
    bpR = v1R;
}

void DualMorphVoice::prepare(double sampleRate, int voiceIndex) {
    sr = std::max(8000.0, sampleRate);
    voiceIdx = voiceIndex;
    rng.seed(0x13572468u + static_cast<uint32_t>(voiceIndex) * 997u);

    layerA.prepare(sr, static_cast<uint32_t>(voiceIndex * 2 + 1));
    layerB.prepare(sr, static_cast<uint32_t>(voiceIndex * 2 + 2));

    smoothMorphX.setTimeMs(10.0f, sr);
    smoothMorphY.setTimeMs(10.0f, sr);
    smoothLevelA.setTimeMs(10.0f, sr);
    smoothLevelB.setTimeMs(10.0f, sr);
    smoothBaseFreq1.setTimeMs(10.0f, sr);
    smoothBaseFreq2.setTimeMs(10.0f, sr);
    powerFadeStep = 1.0f / std::max(64.0f, static_cast<float>(sr * 0.010));
    morphModeFadeStep = 1.0f / std::max(64.0f, static_cast<float>(sr * 0.008));

    static constexpr std::array<float, 4> kBandFreqs { 180.0f, 620.0f, 1900.0f, 5400.0f };
    for (int i = 0; i < 4; ++i) {
        xconvA[static_cast<size_t>(i)].setFreq(kBandFreqs[static_cast<size_t>(i)], 2.2f, static_cast<float>(sr));
        xconvB[static_cast<size_t>(i)].setFreq(kBandFreqs[static_cast<size_t>(i)], 2.2f, static_cast<float>(sr));
    }

    reset();
}

void DualMorphVoice::reset() {
    layerA.reset();
    layerB.reset();
    for (auto& b : xconvA) b.reset();
    for (auto& b : xconvB) b.reset();

    stage = Stage::Idle;
    gateOpen = false;
    envLevel = 0.0f;
    ageCounter = 0;
    mpeBendSt = 0.0f;
    mpePressure = 0.0f;
    mpeSlide = 0.0f;
    driftPhaseA = rng.nextFloat();
    driftPhaseB = rng.nextFloat();
    driftValA = 0.0f;
    driftValB = 0.0f;
    smoothersSeeded = false;
    baseFreqSeeded = false;
    powerSeeded = false;
    powerGainA = 1.0f;
    powerGainB = 1.0f;
    layerANeedsReset = false;
    layerBNeedsReset = false;
    activeMorphMode = -1;
    pendingMorphMode = -1;
    morphModeFadePhase = 0;
    morphModeFadeGain = 1.0f;
}

void DualMorphVoice::noteOn(int note, float velocity, int channel, float unisonDetuneCents, float panPos) {
    const bool wasAudible = (stage != Stage::Idle && envLevel > 1.0e-4f);

    midiNote = note;
    midiChannel = channel;
    velocityGain = clampf(velocity, 0.05f, 1.0f);
    unisonCents = unisonDetuneCents;
    voicePan = clamp01(panPos);
    gateOpen = true;
    stage = Stage::Attack;
    ageCounter = 0;
    mpeBendSt = 0.0f;
    mpePressure = 0.0f;
    mpeSlide = 0.0f;

    // Only randomize oscillator phases and snap smoothers when starting from silence.
    // Retriggering an already-audible voice (e.g. voice stealing or live drone retrigger)
    // must keep phases continuous to avoid waveform-discontinuity clicks.
    if (!wasAudible) {
        const uint32_t trigSeed = static_cast<uint32_t>(note * 131 + voiceIdx * 37 + channel * 17);
        layerA.triggerNote(trigSeed);
        layerB.triggerNote(trigSeed + 503u);
        smoothersSeeded = false;
        baseFreqSeeded = false;
        powerSeeded = false;
        layerANeedsReset = false;
        layerBNeedsReset = false;
        activeMorphMode = -1;
        pendingMorphMode = -1;
        morphModeFadePhase = 0;
        morphModeFadeGain = 1.0f;
    }
}

void DualMorphVoice::noteOff() {
    gateOpen = false;
    if (stage != Stage::Idle)
        stage = Stage::Release;
}

void DualMorphVoice::forceSilent() {
    gateOpen = false;
    stage = Stage::Idle;
    envLevel = 0.0f;
    baseFreqSeeded = false;
}

void DualMorphVoice::setUnisonOffsets(float detuneCents, float panPos) noexcept {
    unisonCents = detuneCents;
    voicePan = clamp01(panPos);
}

void DualMorphVoice::renderBlockAccum(const VoiceRenderParams& vp,
                                      const MicrotonalTuning& tuning,
                                      const float* extInL, const float* extInR,
                                      float stereoSpread, float voiceScale,
                                      float* outL, float* outR, int numSamples) noexcept {
    if (stage == Stage::Idle || numSamples <= 0)
        return;

    const float invSr = 1.0f / static_cast<float>(sr);
    const float atkStep = invSr / std::max(0.002f, vp.ampAttackSec);
    const float relCoeff = std::exp(-6.9f * invSr / std::max(0.015f, vp.ampReleaseSec));
    const float xconvEnvDecay = std::exp(-invSr / 0.014f);

    const float targetMx = clamp01(vp.morphX);
    const float targetMy = clamp01(vp.morphY);
    if (!smoothersSeeded) {
        smoothMorphX.reset(targetMx);
        smoothMorphY.reset(targetMy);
        smoothLevelA.reset(vp.aLevel);
        smoothLevelB.reset(vp.bLevel);
        smoothersSeeded = true;
    }

    if (activeMorphMode < 0) {
        activeMorphMode = vp.morphMode;
        pendingMorphMode = vp.morphMode;
        morphModeFadePhase = 0;
        morphModeFadeGain = 1.0f;
    } else if (vp.morphMode != activeMorphMode && vp.morphMode != pendingMorphMode) {
        pendingMorphMode = vp.morphMode;
        if (morphModeFadePhase != 1)
            morphModeFadePhase = 1;
    }

    const float p = lerpf(0.5f, voicePan, clamp01(stereoSpread));
    const float panL = fastCos01(p * 0.25f) * 1.4142135f * voiceScale;
    const float panR = fastSin01(p * 0.25f) * 1.4142135f * voiceScale;
    const float velModGain = velocityGain * (1.0f + 0.25f * mpePressure);

    if (!powerSeeded) {
        powerGainA = vp.aEnabled ? 1.0f : 0.0f;
        powerGainB = vp.bEnabled ? 1.0f : 0.0f;
        layerANeedsReset = vp.aEnabled;
        layerBNeedsReset = vp.bEnabled;
        powerSeeded = true;
    }

    const bool runA = vp.aEnabled || (powerGainA > 0.0f);
    const bool runB = vp.bEnabled || (powerGainB > 0.0f);
    const bool bothEnabled = runA && runB;

    if (!runA && layerANeedsReset) {
        layerA.reset();
        layerANeedsReset = false;
    }
    if (!runB && layerBNeedsReset) {
        layerB.reset();
        layerBNeedsReset = false;
    }

    constexpr int kChunk = 64;
    for (int offset = 0; offset < numSamples; offset += kChunk) {
        if (stage == Stage::Idle)
            break;

        const int slice = std::min(kChunk, numSamples - offset);

        // Advance per-voice slow analog drift once per slice
        const float sliceDt = static_cast<float>(slice) * invSr;
        driftPhaseA += (0.07f + 0.03f * static_cast<float>(voiceIdx)) * sliceDt;
        driftPhaseB += (0.09f + 0.025f * static_cast<float>(voiceIdx)) * sliceDt;
        if (driftPhaseA >= 1.0f) { driftPhaseA -= 1.0f; driftTargetA = rng.nextBipolar(); }
        if (driftPhaseB >= 1.0f) { driftPhaseB -= 1.0f; driftTargetB = rng.nextBipolar(); }
        const float driftAlpha = clamp01(0.0004f * static_cast<float>(slice));
        driftValA += driftAlpha * (driftTargetA - driftValA);
        driftValB += driftAlpha * (driftTargetB - driftValB);

        const float driftCentsA = driftValA * 18.0f * clamp01(vp.analogDrift);
        const float driftCentsB = driftValB * 21.0f * clamp01(vp.analogDrift);

        const float baseBend = vp.globalBendSt + mpeBendSt;
        const float semiA = baseBend + vp.aPitchSt + (vp.aFineCents + unisonCents + driftCentsA) * 0.01f;
        const float semiB = baseBend + vp.bPitchSt + (vp.bFineCents + unisonCents * 1.03f + driftCentsB) * 0.01f;

        const float targetBaseHz = tuning.getFrequency(midiNote, 0.0f);
        if (!baseFreqSeeded) {
            smoothBaseFreq1.reset(targetBaseHz);
            smoothBaseFreq2.reset(targetBaseHz);
            baseFreqSeeded = true;
        }
        const float ratioA = (std::abs(semiA) < 1.0e-5f) ? 1.0f : std::pow(2.0f, semiA / 12.0f);
        const float ratioB = (std::abs(semiB) < 1.0e-5f) ? 1.0f : std::pow(2.0f, semiB / 12.0f);

        EngineParams epA;
        if (runA) {
            epA.algo    = vp.aAlgo;
            epA.freqHz  = clampf(smoothBaseFreq2.state * ratioA, 8.0f, 18000.0f);
            epA.tone    = clamp01(vp.aTone + 0.25f * mpeSlide);
            epA.texture = clamp01(vp.aTexture + 0.25f * mpePressure);
            layerA.prepareBlock(epA);
        }

        EngineParams epB;
        if (runB) {
            epB.algo    = vp.bAlgo;
            epB.freqHz  = clampf(smoothBaseFreq2.state * ratioB, 8.0f, 18000.0f);
            epB.tone    = clamp01(vp.bTone + 0.25f * mpeSlide);
            epB.texture = clamp01(vp.bTexture + 0.25f * mpePressure);
            layerB.prepareBlock(epB);
        }

        for (int s = 0; s < slice; ++s) {
            ++ageCounter;
            if (stage == Stage::Attack) {
                envLevel += atkStep;
                if (envLevel >= 1.0f) {
                    envLevel = 1.0f;
                    stage = gateOpen ? Stage::Sustain : Stage::Release;
                }
            } else if (stage == Stage::Sustain) {
                if (!gateOpen)
                    stage = Stage::Release;
            } else if (stage == Stage::Release) {
                envLevel *= relCoeff;
                if (envLevel < 1.0e-5f) {
                    envLevel = 0.0f;
                    stage = Stage::Idle;
                    break;
                }
            }

            if (!runA && !runB)
                continue;

            const int idx = offset + s;
            const float inL = extInL ? extInL[idx] : 0.0f;
            const float inR = extInR ? extInR[idx] : 0.0f;

            const float mx = smoothMorphX.process(targetMx);
            const float my = smoothMorphY.process(targetMy);
            const float curLevelA = smoothLevelA.process(vp.aLevel);
            const float curLevelB = smoothLevelB.process(vp.bLevel);

            if (morphModeFadePhase == 1) {
                morphModeFadeGain -= morphModeFadeStep;
                if (morphModeFadeGain <= 0.0f) {
                    morphModeFadeGain = 0.0f;
                    activeMorphMode = pendingMorphMode;
                    morphModeFadePhase = 2;
                }
            } else if (morphModeFadePhase == 2) {
                morphModeFadeGain += morphModeFadeStep;
                if (morphModeFadeGain >= 1.0f) {
                    morphModeFadeGain = 1.0f;
                    morphModeFadePhase = (pendingMorphMode != activeMorphMode) ? 1 : 0;
                }
            }

            if (vp.aEnabled) {
                if (powerGainA < 1.0f)
                    powerGainA = std::min(1.0f, powerGainA + powerFadeStep);
                layerANeedsReset = true;
            } else if (powerGainA > 0.0f) {
                powerGainA = std::max(0.0f, powerGainA - powerFadeStep);
            }

            if (vp.bEnabled) {
                if (powerGainB < 1.0f)
                    powerGainB = std::min(1.0f, powerGainB + powerFadeStep);
                layerBNeedsReset = true;
            } else if (powerGainB > 0.0f) {
                powerGainB = std::max(0.0f, powerGainB - powerFadeStep);
            }

            const float pA = powerGainA * powerGainA * (3.0f - 2.0f * powerGainA);
            const float pB = powerGainB * powerGainB * (3.0f - 2.0f * powerGainB);

            const float curBaseHz = smoothBaseFreq2.process(smoothBaseFreq1.process(targetBaseHz));

            float morphedL = 0.0f, morphedR = 0.0f;

            if (bothEnabled) {
                epA.freqHz = clampf(curBaseHz * ratioA, 8.0f, 18000.0f);
                epB.freqHz = clampf(curBaseHz * ratioB, 8.0f, 18000.0f);
                epA.extInL = inL; epA.extInR = inR;
                epB.extInL = inL; epB.extInR = inR;

                float aL = 0.0f, aR = 0.0f, bL = 0.0f, bR = 0.0f;
                layerA.processSample(epA, aL, aR);
                layerB.processSample(epB, bL, bR);

                const float scaledAL = aL * curLevelA * pA;
                const float scaledAR = aR * curLevelA * pA;
                const float scaledBL = bL * curLevelB * pB;
                const float scaledBR = bR * curLevelB * pB;

                const float gainA = fastCos01(mx * 0.25f);
                const float gainB = fastSin01(mx * 0.25f);

                const float blendL = scaledAL * gainA + scaledBL * gainB;
                const float blendR = scaledAR * gainA + scaledBR * gainB;

                const float ringL = fastTanh((scaledAL * scaledBL) * 2.4f);
                const float ringR = fastTanh((scaledAR * scaledBR) * 2.4f);

                const bool needXConv = (activeMorphMode == 3) || (activeMorphMode == 0 && my > 0.45f);
                float xconvL = 0.0f, xconvR = 0.0f;
                if (needXConv) {
                    for (int b = 0; b < 4; ++b) {
                        float bpAL, bpAR, bpBL, bpBR;
                        xconvA[static_cast<size_t>(b)].processBand(scaledAL, scaledAR, bpAL, bpAR);
                        xconvB[static_cast<size_t>(b)].processBand(scaledBL, scaledBR, bpBL, bpBR);

                        auto& stA = xconvA[static_cast<size_t>(b)];
                        auto& stB = xconvB[static_cast<size_t>(b)];

                        const float absAL = std::abs(bpAL), absAR = std::abs(bpAR);
                        const float absBL = std::abs(bpBL), absBR = std::abs(bpBR);

                        stA.envL = absAL > stA.envL ? lerpf(stA.envL, absAL, 0.25f) : stA.envL * xconvEnvDecay;
                        stA.envR = absAR > stA.envR ? lerpf(stA.envR, absAR, 0.25f) : stA.envR * xconvEnvDecay;
                        stB.envL = absBL > stB.envL ? lerpf(stB.envL, absBL, 0.25f) : stB.envL * xconvEnvDecay;
                        stB.envR = absBR > stB.envR ? lerpf(stB.envR, absBR, 0.25f) : stB.envR * xconvEnvDecay;

                        const float convAL = bpAL * clampf(stB.envL * 3.8f, 0.0f, 2.2f);
                        const float convAR = bpAR * clampf(stB.envR * 3.8f, 0.0f, 2.2f);
                        const float convBL = bpBL * clampf(stA.envL * 3.8f, 0.0f, 2.2f);
                        const float convBR = bpBR * clampf(stA.envR * 3.8f, 0.0f, 2.2f);

                        xconvL += lerpf(convAL, convBL, mx);
                        xconvR += lerpf(convAR, convBR, mx);
                    }
                    xconvL = fastTanh(xconvL * 1.4f);
                    xconvR = fastTanh(xconvR * 1.4f);
                }

                switch (activeMorphMode) {
                    case 0: {
                        if (my <= 0.5f) {
                            const float rAmt = my * 2.0f;
                            morphedL = lerpf(blendL, ringL, rAmt * 0.85f);
                            morphedR = lerpf(blendR, ringR, rAmt * 0.85f);
                        } else {
                            const float cAmt = (my - 0.5f) * 2.0f;
                            morphedL = lerpf(lerpf(blendL, ringL, 0.85f), xconvL, cAmt);
                            morphedR = lerpf(lerpf(blendR, ringR, 0.85f), xconvR, cAmt);
                        }
                        break;
                    }
                    case 1: {
                        const float drive = 1.0f + 1.8f * my;
                        morphedL = fastTanh(blendL * drive);
                        morphedR = fastTanh(blendR * drive);
                        break;
                    }
                    case 2: {
                        morphedL = lerpf(blendL, ringL, my);
                        morphedR = lerpf(blendR, ringR, my);
                        break;
                    }
                    case 3: {
                        morphedL = lerpf(blendL, xconvL, my);
                        morphedR = lerpf(blendR, xconvR, my);
                        break;
                    }
                    default:
                        morphedL = blendL;
                        morphedR = blendR;
                        break;
                }

                if (morphModeFadePhase != 0) {
                    const float mg = morphModeFadeGain * morphModeFadeGain * (3.0f - 2.0f * morphModeFadeGain);
                    morphedL *= mg;
                    morphedR *= mg;
                }

                const float bothWeight = pA * pB;
                if (bothWeight < 1.0f) {
                    const float soloL = scaledAL + scaledBL;
                    const float soloR = scaledAR + scaledBR;
                    morphedL = lerpf(soloL, morphedL, bothWeight);
                    morphedR = lerpf(soloR, morphedR, bothWeight);
                }
            } else if (runA) {
                epA.freqHz = clampf(curBaseHz * ratioA, 8.0f, 18000.0f);
                epA.extInL = inL; epA.extInR = inR;
                float aL = 0.0f, aR = 0.0f;
                layerA.processSample(epA, aL, aR);
                morphedL = aL * curLevelA * pA;
                morphedR = aR * curLevelA * pA;
            } else {
                epB.freqHz = clampf(curBaseHz * ratioB, 8.0f, 18000.0f);
                epB.extInL = inL; epB.extInR = inR;
                float bL = 0.0f, bR = 0.0f;
                layerB.processSample(epB, bL, bR);
                morphedL = bL * curLevelB * pB;
                morphedR = bR * curLevelB * pB;
            }

            const float envAmp = envLevel * velModGain;
            outL[idx] += sanitize(morphedL * panL * envAmp);
            outR[idx] += sanitize(morphedR * panR * envAmp);
        }
    }
}

void DualMorphVoice::renderSample(const VoiceRenderParams& vp,
                                  const MicrotonalTuning& tuning,
                                  float extInL, float extInR,
                                  float stereoSpread,
                                  float& outL, float& outR) noexcept {
    outL = 0.0f;
    outR = 0.0f;
    renderBlockAccum(vp, tuning, &extInL, &extInR, stereoSpread, 1.0f, &outL, &outR, 1);
}

} // namespace monolith::dsp
