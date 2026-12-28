#include "EngineAlgorithms.h"

#include <algorithm>
#include <cmath>

namespace monolith::dsp {

namespace {

inline float wrapPhase(float p) noexcept {
    return wrapPhase01(p);
}

inline float readDelayHermite(const std::vector<float>& buf, int writeIdx, float delaySamples) noexcept {
    constexpr int mask = SoundEngine::kDelayMask;
    const float maxD = static_cast<float>(SoundEngine::kMaxDelaySamples - 6);
    if (!isFiniteBits(delaySamples))
        delaySamples = 4.0f;
    const float d = clampf(delaySamples, 1.0f, maxD);
    const float readPos = static_cast<float>(writeIdx) - d;
    const float fl = std::floor(readPos);
    const int i1 = static_cast<int>(fl) & mask;
    const float frac = readPos - fl;
    const int i0 = (i1 - 1) & mask;
    const int i2 = (i1 + 1) & mask;
    const int i3 = (i1 + 2) & mask;
    return cubicHermite(buf[static_cast<size_t>(i0)],
                        buf[static_cast<size_t>(i1)],
                        buf[static_cast<size_t>(i2)],
                        buf[static_cast<size_t>(i3)],
                        frac);
}

inline float fastNegExp(float u) noexcept {
    // Fast smooth rational decay on [0, inf) replacing std::exp(-u)
    const float x = std::max(0.0f, u);
    return 1.0f / (1.0f + x + 0.48f * x * x);
}

} // namespace

void SoundEngine::BiquadBp::setBandpass(float freq, float q, float sr) noexcept {
    const float fc = clampf(freq, 20.0f, sr * 0.44f);
    const float qClamped = clampf(q, 0.5f, 32.0f);
    const float phase = fc / sr;
    const float sinW0 = fastSin01(phase);
    const float cosW0 = fastCos01(phase);
    const float alpha = sinW0 / (2.0f * qClamped);
    const float a0Inv = 1.0f / (1.0f + alpha);

    b0 = alpha * a0Inv;
    b2 = -alpha * a0Inv;
    a1 = (-2.0f * cosW0) * a0Inv;
    a2 = (1.0f - alpha) * a0Inv;
}

void SoundEngine::BiquadBp::processStereo(float inL, float inR, float& outL, float& outR) noexcept {
    const float yL = b0 * inL + z1L;
    z1L = sanitizeState(z2L - a1 * yL, 12.0f);
    z2L = sanitizeState(b2 * inL - a2 * yL, 12.0f);
    outL = sanitizeState(yL, 12.0f);

    const float yR = b0 * inR + z1R;
    z1R = sanitizeState(z2R - a1 * yR, 12.0f);
    z2R = sanitizeState(b2 * inR - a2 * yR, 12.0f);
    outR = sanitizeState(yR, 12.0f);
}

void SoundEngine::ModalResonator::setFreq(float freq, float r, float sr) noexcept {
    const float fc = clampf(freq, 18.0f, sr * 0.44f);
    const float radius = clampf(r, 0.80f, 0.9992f);
    a1 = 2.0f * radius * fastCos01(fc / sr);
    a2 = -(radius * radius);
    gain = (1.0f - radius) * 0.65f;
}

float SoundEngine::ModalResonator::process(float x) noexcept {
    const float y = gain * x + a1 * y1 + a2 * y2;
    y2 = y1;
    y1 = sanitizeState(y, 12.0f);
    return y1;
}

void SoundEngine::prepare(double sampleRate, uint32_t seedOffset) {
    sr = isFiniteDouble(sampleRate) ? std::max(8000.0, sampleRate) : 48000.0;
    invSr = 1.0f / static_cast<float>(sr);
    algoFadeStep = 1.0f / std::max(64.0f, static_cast<float>(sr * 0.012));
    rng.seed(0x4D4F4E4Fu + seedOffset * 7919u);

    delayBufL.assign(kMaxDelaySamples, 0.0f);
    delayBufR.assign(kMaxDelaySamples, 0.0f);
    smoothBowDelayL.setTimeMs(3.0f, sr);
    smoothBowDelayR.setTimeMs(3.0f, sr);
    smoothOverdriveGain.setTimeMs(14.0f, sr);
    smoothTankDelay.setTimeMs(20.0f, sr);
    smoothResonDelay.setTimeMs(12.0f, sr);
    dcL.prepare(sr, 10.0f);
    dcR.prepare(sr, 10.0f);
    reset();
}

void SoundEngine::reset() {
    std::fill(delayBufL.begin(), delayBufL.end(), 0.0f);
    std::fill(delayBufR.begin(), delayBufR.end(), 0.0f);
    delayWriteIdx = 0;
    wgLpL = wgLpR = 0.0f;
    bowDelaySeeded = false;
    overdriveSeeded = false;
    tankDelaySeeded = false;
    resonDelaySeeded = false;

    for (int i = 0; i < 8; ++i) {
        phasesL[static_cast<size_t>(i)] = rng.nextFloat();
        phasesR[static_cast<size_t>(i)] = rng.nextFloat();
        vocEnvL[static_cast<size_t>(i)] = 0.0f;
        vocEnvR[static_cast<size_t>(i)] = 0.0f;
        vocAnalysis[static_cast<size_t>(i)].reset();
        vocSynthesis[static_cast<size_t>(i)].reset();
    }
    fmFeedback.fill(0.0f);
    for (auto& f : formantFilters) f.reset();
    for (auto& m : modalL) m.reset();
    for (auto& m : modalR) m.reset();

    geigerEnvL = geigerEnvR = 0.0f;
    geigerOscPhaseL = geigerOscPhaseR = 0.0f;
    for (int i = 0; i < 3; ++i) {
        pinkStateL[i] = 0.0f;
        pinkStateR[i] = 0.0f;
    }
    crushHoldL = crushHoldR = 0.0f;
    crushCounter = 0.0f;
    for (auto& b : bubbles) b = Bubble{};

    prevExtL = prevExtR = 0.0f;
    osLpL = osLpR = 0.0f;
    ptEnv = 0.0f;
    ptPrevSample = 0.0f;
    ptSamplesSinceZc = 0;
    ptDetectedFreq = 110.0f;
    labBeatPhase = 0.0f;
    labQuadSmooth = 0.0f;
    labToneSmooth = 0.5f;
    labSmoothSeeded = false;
    hetVibPhaseL = rng.nextFloat();
    hetVibPhaseR = wrapPhase(hetVibPhaseL + 0.18f + 0.14f * rng.nextFloat());
    hetWanderPhaseA = rng.nextFloat();
    hetWanderPhaseB = rng.nextFloat();
    hetVibRate = 4.6f + 1.1f * rng.nextFloat();
    hetToneSmooth = 0.5f;
    hetTexSmooth = 0.5f;
    hetPullL = hetPullR = 0.0f;
    hetSmoothSeeded = false;
    toneLpL = toneLpR = 0.0f;
    blockPrepared = false;
    activeAlgo = -1;
    pendingAlgo = -1;
    algoFadePhase = 0;
    algoFadeGain = 1.0f;
    dcL.reset();
    dcR.reset();
}

void SoundEngine::resetAlgorithmState(int oldAlgo, int newAlgo) noexcept {
    // Only zero the large delay buffers when entering/leaving delay-based algorithms (0: Bowed Waveguide, 15: Pitch Reson, 17: Feedback Tank)
    const bool usesDelay = (oldAlgo == 0 || oldAlgo == 15 || oldAlgo == 17
                         || newAlgo == 0 || newAlgo == 15 || newAlgo == 17);
    if (usesDelay) {
        std::fill(delayBufL.begin(), delayBufL.end(), 0.0f);
        std::fill(delayBufR.begin(), delayBufR.end(), 0.0f);
        delayWriteIdx = 0;
        wgLpL = wgLpR = 0.0f;
        bowDelaySeeded = false;
    }

    fmFeedback.fill(0.0f);
    for (auto& f : formantFilters) f.reset();
    for (auto& m : modalL) m.reset();
    for (auto& m : modalR) m.reset();
    for (int i = 0; i < 8; ++i) {
        vocEnvL[static_cast<size_t>(i)] = 0.0f;
        vocEnvR[static_cast<size_t>(i)] = 0.0f;
        vocAnalysis[static_cast<size_t>(i)].reset();
        vocSynthesis[static_cast<size_t>(i)].reset();
    }

    geigerEnvL = geigerEnvR = 0.0f;
    for (int i = 0; i < 3; ++i) {
        pinkStateL[i] = 0.0f;
        pinkStateR[i] = 0.0f;
    }
    crushHoldL = crushHoldR = 0.0f;
    crushCounter = 0.0f;
    for (auto& b : bubbles) b = Bubble{};

    osLpL = osLpR = 0.0f;
    overdriveSeeded = false;
    tankDelaySeeded = false;
    resonDelaySeeded = false;
    labBeatPhase = 0.0f;
    labSmoothSeeded = false;
    hetPullL = hetPullR = 0.0f;
    hetSmoothSeeded = false;
    toneLpL = toneLpR = 0.0f;
    dcL.reset();
    dcR.reset();
}

void SoundEngine::triggerNote(uint32_t seedOffset) {
    rng.seed(0x91A2B3C5u ^ (seedOffset * 2654435761u));
    for (int i = 0; i < 8; ++i) {
        phasesL[static_cast<size_t>(i)] = rng.nextFloat();
        phasesR[static_cast<size_t>(i)] = wrapPhase(phasesL[static_cast<size_t>(i)] + 0.17f + 0.09f * rng.nextFloat());
    }
    labBeatPhase = 0.0f;
    labSmoothSeeded = false;
    hetVibPhaseL = rng.nextFloat();
    hetVibPhaseR = wrapPhase(hetVibPhaseL + 0.18f + 0.14f * rng.nextFloat());
    hetWanderPhaseA = rng.nextFloat();
    hetWanderPhaseB = rng.nextFloat();
    hetVibRate = 4.6f + 1.1f * rng.nextFloat();
    hetPullL = hetPullR = 0.0f;
    hetSmoothSeeded = false;
    activeAlgo = -1;
    pendingAlgo = -1;
    algoFadePhase = 0;
    algoFadeGain = 1.0f;
    blockPrepared = false;
    bowDelaySeeded = false;
}

void SoundEngine::prepareBlock(const EngineParams& p) noexcept {
    if (activeAlgo < 0) {
        activeAlgo = p.algo;
        pendingAlgo = p.algo;
        algoFadePhase = 0;
        algoFadeGain = 1.0f;
    } else if (p.algo != activeAlgo) {
        pendingAlgo = p.algo;
        if (algoFadePhase != 1)
            algoFadePhase = 1;
    }
    prepareBlockForAlgo(p, activeAlgo);
}

void SoundEngine::prepareBlockForAlgo(const EngineParams& rawP, int algo) noexcept {
    blockPrepared = true;
    const float srF = static_cast<float>(sr);
    EngineParams p = rawP;
    p.freqHz  = clampf(rawP.freqHz, 8.0f, srF * 0.44f);
    p.tone    = clamp01(rawP.tone);
    p.texture = clamp01(rawP.texture);

    switch (algo) {
        case 0: {
            const float f = clampf(p.freqHz, 18.0f, srF * 0.25f);
            cachedBowDelayL = clampf(srF / f - 0.5f, 4.0f, static_cast<float>(kMaxDelaySamples - 8));
            const float detuneRatio = 1.0f + 0.0045f * (0.2f + p.texture);
            cachedBowDelayR = clampf(cachedBowDelayL * detuneRatio, 4.0f, static_cast<float>(kMaxDelaySamples - 8));
            if (!bowDelaySeeded) {
                smoothBowDelayL.reset(cachedBowDelayL);
                smoothBowDelayR.reset(cachedBowDelayR);
                bowDelaySeeded = true;
            }
            break;
        }
        case 4: {
            const float t = clamp01(p.tone);
            const float f1 = lerpf(320.0f, 750.0f, fastSin01(t * 0.375f));
            const float f2 = lerpf(680.0f, 2150.0f, t * t);
            const float f3 = lerpf(2200.0f, 2950.0f, t);
            const float q  = 4.5f + 7.0f * p.texture;
            formantFilters[0].setBandpass(f1, q, srF);
            formantFilters[1].setBandpass(f2, q * 1.15f, srF);
            formantFilters[2].setBandpass(f3, q * 1.3f, srF);
            break;
        }
        case 6: {
            cachedGeigerDecay = std::exp(-invSr / (0.0025f + 0.022f * p.tone));
            break;
        }
        case 7: {
            const float center = clampf(p.freqHz * (1.0f + 16.0f * p.tone * p.tone), 70.0f, 9500.0f);
            const float q = 1.2f + 12.0f * p.texture;
            formantFilters[0].setBandpass(center * 0.78f, q, srF);
            formantFilters[1].setBandpass(center * 1.32f, q, srF);
            break;
        }
        case 9: {
            static constexpr std::array<float, 6> kModeRatios {
                1.0f, 2.756f, 5.404f, 8.933f, 13.34f, 18.64f
            };
            const float stretch = 1.0f + 0.14f * p.texture;
            const float baseR = lerpf(0.9965f, 0.9990f, p.tone);
            for (int i = 0; i < 6; ++i) {
                const float ratio = std::pow(kModeRatios[static_cast<size_t>(i)], stretch);
                const float freqL = p.freqHz * ratio;
                const float freqR = freqL * (1.0f + 0.006f * static_cast<float>(i + 1));
                const float r = clampf(baseR - 0.0004f * static_cast<float>(i), 0.90f, 0.9991f);
                modalL[static_cast<size_t>(i)].setFreq(freqL, r, srF);
                modalR[static_cast<size_t>(i)].setFreq(freqR, r, srF);
            }
            break;
        }
        case 10: {
            cachedBubbleDecay = std::exp(-invSr / (0.015f + 0.055f * p.tone));
            break;
        }
        case 14: {
            const float driveDb = 6.0f + 30.0f * clamp01(p.texture);
            cachedOverdriveGain = dbToGain(driveDb);
            break;
        }
        case 16: {
            static constexpr std::array<float, 8> kBandFreqs {
                110.0f, 220.0f, 390.0f, 680.0f, 1150.0f, 1950.0f, 3300.0f, 5600.0f
            };
            const float shiftScale = std::pow(2.0f, (p.tone - 0.5f) * 2.0f);
            cachedVocEnvDecay = std::exp(-invSr / 0.018f);
            for (int i = 0; i < 8; ++i) {
                const float fAna = kBandFreqs[static_cast<size_t>(i)];
                const float fSyn = clampf(fAna * shiftScale, 60.0f, srF * 0.42f);
                vocAnalysis[static_cast<size_t>(i)].setBandpass(fAna, 4.8f, srF);
                vocSynthesis[static_cast<size_t>(i)].setBandpass(fSyn, 5.2f, srF);
            }
            break;
        }
        default:
            break;
    }
}

void SoundEngine::processSample(const EngineParams& rawP, float& outL, float& outR) noexcept {
    EngineParams p = rawP;
    p.freqHz  = clampf(rawP.freqHz, 8.0f, static_cast<float>(sr) * 0.44f);
    p.tone    = clamp01(rawP.tone);
    p.texture = clamp01(rawP.texture);
    p.extInL  = sanitizeState(rawP.extInL, 16.0f);
    p.extInR  = sanitizeState(rawP.extInR, 16.0f);

    if (activeAlgo < 0) {
        activeAlgo = p.algo;
        pendingAlgo = p.algo;
        algoFadePhase = 0;
        algoFadeGain = 1.0f;
    } else if (p.algo != activeAlgo && p.algo != pendingAlgo) {
        pendingAlgo = p.algo;
        if (algoFadePhase != 1)
            algoFadePhase = 1;
    }

    if (!blockPrepared)
        prepareBlockForAlgo(p, activeAlgo);

    if (algoFadePhase == 1) {
        algoFadeGain -= algoFadeStep;
        if (algoFadeGain <= 0.0f) {
            algoFadeGain = 0.0f;
            const int oldAlgo = activeAlgo;
            activeAlgo = pendingAlgo;
            resetAlgorithmState(oldAlgo, activeAlgo);
            prepareBlockForAlgo(p, activeAlgo);
            algoFadePhase = 2;
        }
    } else if (algoFadePhase == 2) {
        algoFadeGain += algoFadeStep;
        if (algoFadeGain >= 1.0f) {
            algoFadeGain = 1.0f;
            if (pendingAlgo != activeAlgo)
                algoFadePhase = 1;
            else
                algoFadePhase = 0;
        }
    }

    outL = 0.0f;
    outR = 0.0f;

    switch (activeAlgo) {
        case 0:  processBowedWaveguide(p, outL, outR); break;
        case 1:  processSawPulseSwarm(p, outL, outR); break;
        case 2:  processSubHarmOrgan(p, outL, outR); break;
        case 3:  processPhaseModBells(p, outL, outR); break;
        case 4:  processFormantChoir(p, outL, outR); break;
        case 5:  processHarmonicChord(p, outL, outR); break;
        case 6:  processGeigerCloud(p, outL, outR); break;
        case 7:  processTapeHiss(p, outL, outR); break;
        case 8:  processBitCrushHum(p, outL, outR); break;
        case 9:  processMetallicTube(p, outL, outR); break;
        case 10: processHydroCavitation(p, outL, outR); break;
        case 11: processIndustrialScrape(p, outL, outR); break;
        case 12: processLabSineOsc(p, outL, outR); break;
        case 13: processHeterodyneDrift(p, outL, outR); break;
        case 14: processTubeOverdrive(p, outL, outR); break;
        case 15: processPitchResonator(p, outL, outR); break;
        case 16: processVocoder(p, outL, outR); break;
        case 17: processFeedbackTank(p, outL, outR); break;
        default: processSawPulseSwarm(p, outL, outR); break;
    }

    outL = dcL.process(sanitize(outL));
    outR = dcR.process(sanitize(outR));

    if (algoFadePhase != 0) {
        const float g = algoFadeGain * algoFadeGain * (3.0f - 2.0f * algoFadeGain);
        outL *= g;
        outR *= g;
    }
}

void SoundEngine::processBlock(const EngineParams& p, const float* extInL, const float* extInR,
                               float* outL, float* outR, int numSamples) noexcept {
    prepareBlock(p);
    EngineParams sp = p;
    for (int i = 0; i < numSamples; ++i) {
        sp.extInL = extInL ? extInL[i] : 0.0f;
        sp.extInR = extInR ? extInR[i] : 0.0f;
        processSample(sp, outL[i], outR[i]);
    }
}

// 0: Bowed Metallic Waveguide
void SoundEngine::processBowedWaveguide(const EngineParams& p, float& outL, float& outR) noexcept {
    const float dL = smoothBowDelayL.process(cachedBowDelayL);
    const float dR = smoothBowDelayR.process(cachedBowDelayR);
    const float tapL = readDelayHermite(delayBufL, delayWriteIdx, dL);
    const float tapR = readDelayHermite(delayBufR, delayWriteIdx, dR);

    const float bowVel = 0.22f + 0.35f * p.texture;
    const float rosinL = rng.nextBipolar() * (0.045f + 0.095f * p.texture);
    const float rosinR = rng.nextBipolar() * (0.045f + 0.095f * p.texture);

    const float vDiffL = bowVel - tapL;
    const float vDiffR = bowVel - tapR;
    const float bowFriction = 2.8f + 4.5f * p.texture;
    const float excL = vDiffL * fastNegExp(bowFriction * std::abs(vDiffL)) + rosinL;
    const float excR = vDiffR * fastNegExp(bowFriction * std::abs(vDiffR)) + rosinR;

    const float damp = lerpf(0.70f, 0.10f, clamp01(p.tone));
    const float fbGain = 0.996f;
    const float rawL = fastTanh((tapL * 0.96f + excL * 0.68f) * fbGain);
    const float rawR = fastTanh((tapR * 0.96f + excR * 0.68f) * fbGain);

    wgLpL = sanitize(rawL + damp * (wgLpL - rawL));
    wgLpR = sanitize(rawR + damp * (wgLpR - rawR));

    const float cross = 0.05f * p.texture;
    delayBufL[static_cast<size_t>(delayWriteIdx)] = sanitize(wgLpL - cross * wgLpR);
    delayBufR[static_cast<size_t>(delayWriteIdx)] = sanitize(wgLpR + cross * wgLpL);
    delayWriteIdx = (delayWriteIdx + 1) & kDelayMask;

    outL = wgLpL * 1.45f;
    outR = wgLpR * 1.45f;
}

// 1: 8-Voice Saw/Pulse Swarm
void SoundEngine::processSawPulseSwarm(const EngineParams& p, float& outL, float& outR) noexcept {
    static constexpr std::array<float, 8> kDetuneOffsets {
        -0.110f, -0.062f, -0.029f, -0.008f, 0.009f, 0.031f, 0.065f, 0.113f
    };
    static constexpr std::array<float, 8> kPan {
        0.10f, 0.88f, 0.25f, 0.74f, 0.38f, 0.62f, 0.15f, 0.85f
    };

    const float detuneScale = 0.02f + 0.55f * p.texture;
    const float pulseWidth = lerpf(0.50f, 0.14f, clamp01(p.texture));
    const float pulseBlend = clamp01(p.texture * 1.15f);
    const float baseDt = p.freqHz * invSr;

    float sumL = 0.0f, sumR = 0.0f;
    for (int i = 0; i < 8; ++i) {
        const float ratio = 1.0f + kDetuneOffsets[static_cast<size_t>(i)] * detuneScale;
        const float dt = clampf(baseDt * ratio, 1.0e-5f, 0.45f);
        float ph = wrapPhase(phasesL[static_cast<size_t>(i)] + dt);
        phasesL[static_cast<size_t>(i)] = ph;

        float saw = (2.0f * ph - 1.0f) - polyBlep(ph, dt);
        float pulse = (ph < pulseWidth) ? 1.0f : -1.0f;
        pulse += polyBlep(ph, dt);
        pulse -= polyBlep(wrapPhase(ph - pulseWidth + 1.0f), dt);

        const float sig = lerpf(saw, pulse, pulseBlend);
        const float panR = kPan[static_cast<size_t>(i)];
        sumL += sig * (1.0f - panR);
        sumR += sig * panR;
    }

    sumL *= 0.22f;
    sumR *= 0.22f;

    const float lpAlpha = lerpf(0.035f, 0.92f, clamp01(p.tone));
    toneLpL = sanitize(toneLpL + lpAlpha * (sumL - toneLpL));
    toneLpR = sanitize(toneLpR + lpAlpha * (sumR - toneLpR));
    outL = toneLpL;
    outR = toneLpR;
}

// 2: Sub-Harmonic Organ Cluster
void SoundEngine::processSubHarmOrgan(const EngineParams& p, float& outL, float& outR) noexcept {
    static constexpr std::array<float, 8> kRatios {
        0.25f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f, 3.0f, 4.0f
    };

    float sumL = 0.0f, sumR = 0.0f;
    const float spread = 0.0025f * (0.2f + p.texture);
    const float baseDt = p.freqHz * invSr;

    for (int i = 0; i < 8; ++i) {
        const float ratio = kRatios[static_cast<size_t>(i)];
        const float sSign = (i & 1) ? 1.0f : -0.7f;
        const float dtL = clampf(baseDt * ratio * (1.0f - spread * sSign), 1.0e-5f, 0.45f);
        const float dtR = clampf(baseDt * ratio * (1.0f + spread * sSign), 1.0e-5f, 0.45f);

        phasesL[static_cast<size_t>(i)] = wrapPhase(phasesL[static_cast<size_t>(i)] + dtL);
        phasesR[static_cast<size_t>(i)] = wrapPhase(phasesR[static_cast<size_t>(i)] + dtR);

        float w = 1.0f;
        if (i < 3) w = lerpf(0.45f, 1.15f, p.texture);
        else if (i > 4) w = lerpf(0.08f, 0.85f, p.tone);

        sumL += w * fastSin01(phasesL[static_cast<size_t>(i)]);
        sumR += w * fastSin01(phasesR[static_cast<size_t>(i)]);
    }

    const float drive = 1.0f + 2.2f * p.texture;
    outL = fastTanh(sumL * 0.16f * drive);
    outR = fastTanh(sumR * 0.16f * drive);
}

// 3: Phase-Mod Sine Bells
void SoundEngine::processPhaseModBells(const EngineParams& p, float& outL, float& outR) noexcept {
    const float baseDt = clampf(p.freqHz * invSr, 1.0e-5f, 0.42f);
    const float modRatio1 = 1.4142135f + 0.06f * p.texture;
    const float modRatio2 = 2.756f;

    phasesL[0] = wrapPhase(phasesL[0] + baseDt);
    phasesL[1] = wrapPhase(phasesL[1] + clampf(baseDt * modRatio1, 1.0e-5f, 0.45f));
    phasesL[2] = wrapPhase(phasesL[2] + clampf(baseDt * modRatio2, 1.0e-5f, 0.45f));
    phasesR[0] = wrapPhase(phasesR[0] + baseDt * 1.0031f);
    phasesR[1] = wrapPhase(phasesR[1] + clampf(baseDt * (modRatio1 + 0.008f), 1.0e-5f, 0.45f));
    phasesR[2] = wrapPhase(phasesR[2] + clampf(baseDt * (modRatio2 - 0.006f), 1.0e-5f, 0.45f));

    const float fbAmt = 0.65f * p.texture * kInvTwoPi;
    const float mod1L = fastSin01(phasesL[1] + fbAmt * fmFeedback[0]);
    const float mod1R = fastSin01(phasesR[1] + fbAmt * fmFeedback[1]);
    fmFeedback[0] = mod1L;
    fmFeedback[1] = mod1R;

    const float mod2L = fastSin01(phasesL[2]);
    const float mod2R = fastSin01(phasesR[2]);

    const float indexNorm = (0.25f + 3.2f * p.tone) * kInvTwoPi;
    const float carL = fastSin01(phasesL[0] + indexNorm * (0.7f * mod1L + 0.35f * mod2L));
    const float carR = fastSin01(phasesR[0] + indexNorm * (0.7f * mod1R + 0.35f * mod2R));

    outL = carL * 0.65f;
    outR = carR * 0.65f;
}

// 4: Spectral Formant Choir
void SoundEngine::processFormantChoir(const EngineParams& p, float& outL, float& outR) noexcept {
    const float dt1 = clampf(p.freqHz * 0.996f * invSr, 1.0e-5f, 0.42f);
    const float dt2 = clampf(p.freqHz * 1.0045f * invSr, 1.0e-5f, 0.42f);
    phasesL[0] = wrapPhase(phasesL[0] + dt1);
    phasesR[0] = wrapPhase(phasesR[0] + dt2);

    const float sawL = (2.0f * phasesL[0] - 1.0f) - polyBlep(phasesL[0], dt1);
    const float sawR = (2.0f * phasesR[0] - 1.0f) - polyBlep(phasesR[0], dt2);
    const float breath = 0.14f * p.texture;
    const float srcL = sawL * 0.65f + breath * rng.nextBipolar();
    const float srcR = sawR * 0.65f + breath * rng.nextBipolar();

    float b0L, b0R, b1L, b1R, b2L, b2R;
    formantFilters[0].processStereo(srcL, srcR, b0L, b0R);
    formantFilters[1].processStereo(srcL, srcR, b1L, b1R);
    formantFilters[2].processStereo(srcL, srcR, b2L, b2R);

    outL = fastTanh((b0L * 1.2f + b1L * 0.9f + b2L * 0.55f) * 1.6f);
    outR = fastTanh((b0R * 1.2f + b1R * 0.9f + b2R * 0.55f) * 1.6f);
}

// 5: Harmonic Drone Chord
void SoundEngine::processHarmonicChord(const EngineParams& p, float& outL, float& outR) noexcept {
    const float thirdRatio = lerpf(1.189207f, 1.122462f, p.texture);
    const std::array<float, 4> ratios { 1.0f, thirdRatio, 1.498307f, 2.0f };

    float sumL = 0.0f, sumR = 0.0f;
    const float foldCycles = (1.0f + 3.2f * p.tone) * 0.25f;
    const float baseDt = p.freqHz * invSr;

    for (int i = 0; i < 4; ++i) {
        const float dtL = clampf(baseDt * ratios[static_cast<size_t>(i)] * (1.0f - 0.002f * i), 1.0e-5f, 0.44f);
        const float dtR = clampf(baseDt * ratios[static_cast<size_t>(i)] * (1.0f + 0.0022f * i), 1.0e-5f, 0.44f);
        phasesL[static_cast<size_t>(i)] = wrapPhase(phasesL[static_cast<size_t>(i)] + dtL);
        phasesR[static_cast<size_t>(i)] = wrapPhase(phasesR[static_cast<size_t>(i)] + dtR);

        const float triL = 1.0f - 4.0f * std::abs(phasesL[static_cast<size_t>(i)] - 0.5f);
        const float triR = 1.0f - 4.0f * std::abs(phasesR[static_cast<size_t>(i)] - 0.5f);

        const float foldL = fastSin01(triL * foldCycles);
        const float foldR = fastSin01(triR * foldCycles);

        const float pan = 0.15f + 0.70f * (static_cast<float>(i) / 3.0f);
        sumL += foldL * (1.0f - 0.4f * pan);
        sumR += foldR * (0.6f + 0.4f * pan);
    }

    outL = sumL * 0.24f;
    outR = sumR * 0.24f;
}

// 6: Geiger Impulse Cloud
void SoundEngine::processGeigerCloud(const EngineParams& p, float& outL, float& outR) noexcept {
    const float rateHz = 4.0f + 260.0f * (p.texture * p.texture);
    const float prob = clampf(rateHz * invSr, 0.0f, 0.15f);

    if (rng.nextFloat() < prob) {
        geigerEnvL = 0.5f + 0.5f * rng.nextFloat();
        geigerOscFreqL = clampf(p.freqHz * (1.5f + 7.0f * p.tone) * (0.6f + 1.1f * rng.nextFloat()), 80.0f, 12000.0f);
    }
    if (rng.nextFloat() < prob) {
        geigerEnvR = 0.5f + 0.5f * rng.nextFloat();
        geigerOscFreqR = clampf(p.freqHz * (1.5f + 7.0f * p.tone) * (0.6f + 1.1f * rng.nextFloat()), 80.0f, 12000.0f);
    }

    geigerOscPhaseL = wrapPhase(geigerOscPhaseL + geigerOscFreqL * invSr);
    geigerOscPhaseR = wrapPhase(geigerOscPhaseR + geigerOscFreqR * invSr);

    geigerEnvL *= cachedGeigerDecay;
    geigerEnvR *= cachedGeigerDecay;

    const float pingL = fastSin01(geigerOscPhaseL) + 0.4f * rng.nextBipolar();
    const float pingR = fastSin01(geigerOscPhaseR) + 0.4f * rng.nextBipolar();

    outL = fastTanh(geigerEnvL * pingL * 1.4f) * 0.72f;
    outR = fastTanh(geigerEnvR * pingR * 1.4f) * 0.72f;
}

// 7: Bandpass Tape Hiss
void SoundEngine::processTapeHiss(const EngineParams& p, float& outL, float& outR) noexcept {
    auto pink = [&](float white, float state[3]) noexcept -> float {
        state[0] = 0.99765f * state[0] + white * 0.0990460f;
        state[1] = 0.96300f * state[1] + white * 0.2965164f;
        state[2] = 0.57000f * state[2] + white * 1.0526913f;
        return (state[0] + state[1] + state[2] + white * 0.1848f) * 0.14f;
    };

    float nL = pink(rng.nextBipolar(), pinkStateL);
    float nR = pink(rng.nextBipolar(), pinkStateR);

    if (rng.nextFloat() < 0.0025f * p.texture)
        nL += rng.nextBipolar() * 0.9f;
    if (rng.nextFloat() < 0.0025f * p.texture)
        nR += rng.nextBipolar() * 0.9f;

    float aL, aR, bL, bR;
    formantFilters[0].processStereo(nL, nR, aL, aR);
    formantFilters[1].processStereo(nL, nR, bL, bR);

    outL = fastTanh((aL + bL) * (1.2f + 1.5f * p.texture)) * 0.75f;
    outR = fastTanh((aR + bR) * (1.2f + 1.5f * p.texture)) * 0.75f;
}

// 8: Bit-Crushed Power Hum
void SoundEngine::processBitCrushHum(const EngineParams& p, float& outL, float& outR) noexcept {
    const float humFreq = lerpf(50.0f, clampf(p.freqHz, 30.0f, 220.0f), 0.35f);
    const float dt = humFreq * invSr;
    phasesL[0] = wrapPhase(phasesL[0] + dt);
    phasesR[0] = wrapPhase(phasesR[0] + dt * 1.002f);
    phasesL[1] = wrapPhase(phasesL[1] + dt * 3.0f);
    phasesR[1] = wrapPhase(phasesR[1] + dt * 5.0f);

    const float rawL = 0.65f * fastSin01(phasesL[0])
                     + 0.35f * fastSin01(phasesL[1])
                     + 0.08f * rng.nextBipolar();
    const float rawR = 0.65f * fastSin01(phasesR[0])
                     + 0.35f * fastSin01(phasesR[1])
                     + 0.08f * rng.nextBipolar();

    const float holdSamples = 1.0f + 42.0f * (p.texture * p.texture);
    crushCounter += 1.0f;
    if (crushCounter >= holdSamples) {
        crushCounter -= holdSamples;
        const float levels = lerpf(64.0f, 3.0f, p.texture);
        crushHoldL = std::round(rawL * levels) / levels;
        crushHoldR = std::round(rawR * levels) / levels;
    }

    const float lpAlpha = lerpf(0.05f, 0.85f, p.tone);
    toneLpL = sanitize(toneLpL + lpAlpha * (crushHoldL - toneLpL));
    toneLpR = sanitize(toneLpR + lpAlpha * (crushHoldR - toneLpR));

    outL = toneLpL * 0.68f;
    outR = toneLpR * 0.68f;
}

// 9: Resonant Metallic Tube
void SoundEngine::processMetallicTube(const EngineParams& p, float& outL, float& outR) noexcept {
    float excL = rng.nextBipolar() * 0.06f;
    float excR = rng.nextBipolar() * 0.06f;
    if (rng.nextFloat() < (0.001f + 0.015f * p.texture))
        excL += rng.nextBipolar() * 0.75f;
    if (rng.nextFloat() < (0.001f + 0.015f * p.texture))
        excR += rng.nextBipolar() * 0.75f;

    float sumL = 0.0f, sumR = 0.0f;
    for (int i = 0; i < 6; ++i) {
        const float amp = 1.0f / (1.0f + 0.45f * static_cast<float>(i));
        sumL += amp * modalL[static_cast<size_t>(i)].process(excL);
        sumR += amp * modalR[static_cast<size_t>(i)].process(excR);
    }

    outL = fastTanh(sumL * 1.8f) * 0.72f;
    outR = fastTanh(sumR * 1.8f) * 0.72f;
}

// 10: Hydrophone Cavitation
void SoundEngine::processHydroCavitation(const EngineParams& p, float& outL, float& outR) noexcept {
    const float subDt = clampf(p.freqHz * 0.5f * invSr, 1.0e-5f, 0.25f);
    phasesL[0] = wrapPhase(phasesL[0] + subDt);
    const float rumble = 0.35f * fastSin01(phasesL[0]) + 0.28f * rng.nextBipolar();

    float bubL = 0.0f, bubR = 0.0f;
    const float spawnProb = (0.0004f + 0.012f * p.texture * p.texture);

    for (auto& b : bubbles) {
        if (b.env < 0.001f && rng.nextFloat() < spawnProb) {
            b.env = 0.4f + 0.6f * rng.nextFloat();
            b.freq = clampf(p.freqHz * (2.0f + 10.0f * rng.nextFloat()), 90.0f, 4800.0f);
            b.phase = 0.0f;
            b.pan = rng.nextFloat();
        }
        if (b.env > 0.0005f) {
            b.freq = std::min(b.freq * (1.0f + 1.8f * invSr * 100.0f), 9000.0f);
            b.phase = wrapPhase(b.phase + b.freq * invSr);
            const float s = fastSin01(b.phase) * b.env;
            bubL += s * (1.0f - b.pan);
            bubR += s * b.pan;
            b.env *= cachedBubbleDecay;
        }
    }

    const float depthAlpha = lerpf(0.018f, 0.35f, p.tone);
    toneLpL = sanitize(toneLpL + depthAlpha * ((rumble + bubL * 1.3f) - toneLpL));
    toneLpR = sanitize(toneLpR + depthAlpha * ((rumble * 0.95f + bubR * 1.3f) - toneLpR));

    outL = fastTanh(toneLpL * 1.35f) * 0.72f;
    outR = fastTanh(toneLpR * 1.35f) * 0.72f;
}

// 11: Industrial Scrape FM
void SoundEngine::processIndustrialScrape(const EngineParams& p, float& outL, float& outR) noexcept {
    const float dtCarL = clampf(p.freqHz * invSr, 1.0e-5f, 0.42f);
    const float dtCarR = clampf(p.freqHz * 1.007f * invSr, 1.0e-5f, 0.42f);
    const float modRatio = 1.618034f + 2.5f * p.tone;

    phasesL[0] = wrapPhase(phasesL[0] + dtCarL);
    phasesR[0] = wrapPhase(phasesR[0] + dtCarR);
    phasesL[1] = wrapPhase(phasesL[1] + clampf(dtCarL * modRatio, 1.0e-5f, 0.45f));
    phasesR[1] = wrapPhase(phasesR[1] + clampf(dtCarR * (modRatio + 0.03f), 1.0e-5f, 0.45f));

    const float scrapeNoise = rng.nextBipolar() * (0.25f + 0.75f * p.texture);
    const float modL = (2.0f * phasesL[1] - 1.0f) + 0.35f * scrapeNoise + 0.55f * p.texture * fmFeedback[2];
    const float modR = (2.0f * phasesR[1] - 1.0f) - 0.35f * scrapeNoise + 0.55f * p.texture * fmFeedback[3];

    const float idxNorm = (1.2f + 4.5f * p.texture) * kInvTwoPi;
    const float outRawL = fastSin01(phasesL[0] + idxNorm * modL);
    const float outRawR = fastSin01(phasesR[0] + idxNorm * modR);
    fmFeedback[2] = outRawL;
    fmFeedback[3] = outRawR;

    const float foldScale = (1.2f + 1.8f * p.tone) * kInvTwoPi;
    const float foldedL = fastSin01((outRawL + 0.3f * p.tone * outRawL * outRawL) * foldScale);
    const float foldedR = fastSin01((outRawR + 0.3f * p.tone * outRawR * outRawR) * foldScale);

    outL = fastTanh(foldedL) * 0.65f;
    outR = fastTanh(foldedR) * 0.65f;
}

// 14: Input: +36dB Tube/Diode Overdrive (2x oversampled, smoothed gain)
void SoundEngine::processTubeOverdrive(const EngineParams& p, float& outL, float& outR) noexcept {
    const float targetDrive = dbToGain(6.0f + 30.0f * clamp01(p.texture));
    if (!overdriveSeeded) {
        smoothOverdriveGain.reset(targetDrive);
        overdriveSeeded = true;
    }
    const float drive = clampf(smoothOverdriveGain.process(targetDrive), 1.0f, 64.0f);
    const float bias = 0.18f * p.texture;
    const float biasOff = fastTanh(bias);

    auto clipStage = [bias, biasOff](float x) noexcept -> float {
        const float triode = fastTanh(x + bias) - biasOff;
        const float diode = clampf(triode * 1.15f, -0.82f, 0.92f);
        return 0.65f * triode + 0.35f * diode;
    };

    const float midL = 0.5f * (prevExtL + p.extInL);
    const float midR = 0.5f * (prevExtR + p.extInR);
    prevExtL = p.extInL;
    prevExtR = p.extInR;

    const float avgL = 0.5f * (clipStage(midL * drive) + clipStage(p.extInL * drive));
    const float avgR = 0.5f * (clipStage(midR * drive) + clipStage(p.extInR * drive));

    const float lpAlpha = lerpf(0.06f, 0.90f, p.tone);
    osLpL = sanitizeState(osLpL + lpAlpha * (avgL - osLpL), 8.0f);
    osLpR = sanitizeState(osLpR + lpAlpha * (avgR - osLpR), 8.0f);

    outL = osLpL * 0.78f;
    outR = osLpR * 0.78f;
}

// 15: Input: Pitch-Tracking Resonator
void SoundEngine::processPitchResonator(const EngineParams& p, float& outL, float& outR) noexcept {
    const float monoIn = 0.5f * (p.extInL + p.extInR);
    ptEnv = sanitizeState(ptEnv * 0.995f + std::abs(monoIn) * 0.005f, 8.0f);

    ++ptSamplesSinceZc;
    if (ptPrevSample <= 0.0f && monoIn > 0.0f && ptEnv > 0.002f) {
        if (ptSamplesSinceZc > static_cast<int>(sr / 1500.0) &&
            ptSamplesSinceZc < static_cast<int>(sr / 30.0)) {
            const float measured = static_cast<float>(sr) / static_cast<float>(ptSamplesSinceZc);
            ptDetectedFreq = clampf(lerpf(ptDetectedFreq, measured, 0.15f), 25.0f, 3000.0f);
        }
        ptSamplesSinceZc = 0;
    }
    ptPrevSample = monoIn;

    const float targetFreq = lerpf(ptDetectedFreq, p.freqHz, 0.35f + 0.45f * p.texture);
    const float targetDelay = clampf(static_cast<float>(sr) / clampf(targetFreq, 25.0f, 3000.0f),
                                     4.0f, static_cast<float>(kMaxDelaySamples - 8));
    if (!resonDelaySeeded) {
        smoothResonDelay.reset(targetDelay);
        resonDelaySeeded = true;
    }
    const float delaySamps = clampf(smoothResonDelay.process(targetDelay),
                                    4.0f, static_cast<float>(kMaxDelaySamples - 8));

    const float tapL = readDelayHermite(delayBufL, delayWriteIdx, delaySamps);
    const float tapR = readDelayHermite(delayBufR, delayWriteIdx, delaySamps * 1.008f);

    const float fb = lerpf(0.55f, 0.965f, p.tone);
    const float nextL = fastTanh(p.extInL * 0.65f + tapL * fb);
    const float nextR = fastTanh(p.extInR * 0.65f + tapR * fb);

    wgLpL = sanitizeState(nextL + 0.35f * (wgLpL - nextL), 4.0f);
    wgLpR = sanitizeState(nextR + 0.35f * (wgLpR - nextR), 4.0f);

    delayBufL[static_cast<size_t>(delayWriteIdx)] = sanitizeState(wgLpL, 2.0f);
    delayBufR[static_cast<size_t>(delayWriteIdx)] = sanitizeState(wgLpR, 2.0f);
    delayWriteIdx = (delayWriteIdx + 1) & kDelayMask;

    outL = lerpf(softLimit(sanitizeState(p.extInL, 8.0f), 2.0f), wgLpL, 0.78f);
    outR = lerpf(softLimit(sanitizeState(p.extInR, 8.0f), 2.0f), wgLpR, 0.78f);
}

// 16: Input: 8-Band Spectral Vocoder
void SoundEngine::processVocoder(const EngineParams& p, float& outL, float& outR) noexcept {
    const float dt = clampf(p.freqHz * invSr, 1.0e-5f, 0.42f);
    phasesL[0] = wrapPhase(phasesL[0] + dt);
    phasesR[0] = wrapPhase(phasesR[0] + dt * 1.004f);
    const float sawL = (2.0f * phasesL[0] - 1.0f) - polyBlep(phasesL[0], dt);
    const float sawR = (2.0f * phasesR[0] - 1.0f) - polyBlep(phasesR[0], dt * 1.004f);

    const float carrierL = lerpf(sawL, rng.nextBipolar(), 0.45f * p.texture);
    const float carrierR = lerpf(sawR, rng.nextBipolar(), 0.45f * p.texture);

    float sumL = 0.0f, sumR = 0.0f;
    for (int i = 0; i < 8; ++i) {
        float aL, aR, sL, sR;
        vocAnalysis[static_cast<size_t>(i)].processStereo(p.extInL, p.extInR, aL, aR);
        vocSynthesis[static_cast<size_t>(i)].processStereo(carrierL, carrierR, sL, sR);

        const float absL = std::abs(aL);
        const float absR = std::abs(aR);
        vocEnvL[static_cast<size_t>(i)] = absL > vocEnvL[static_cast<size_t>(i)]
            ? lerpf(vocEnvL[static_cast<size_t>(i)], absL, 0.2f)
            : vocEnvL[static_cast<size_t>(i)] * cachedVocEnvDecay;
        vocEnvR[static_cast<size_t>(i)] = absR > vocEnvR[static_cast<size_t>(i)]
            ? lerpf(vocEnvR[static_cast<size_t>(i)], absR, 0.2f)
            : vocEnvR[static_cast<size_t>(i)] * cachedVocEnvDecay;

        sumL += sL * vocEnvL[static_cast<size_t>(i)];
        sumR += sR * vocEnvR[static_cast<size_t>(i)];
    }

    outL = fastTanh(sumL * 3.8f) * 0.8f;
    outR = fastTanh(sumR * 3.8f) * 0.8f;
}

// 17: Input: Feedback Tape Tank (click-free smoothed delay time)
void SoundEngine::processFeedbackTank(const EngineParams& p, float& outL, float& outR) noexcept {
    const float srScale = static_cast<float>(sr / 48000.0);
    const float maxBase = static_cast<float>(kMaxDelaySamples - 32) / 1.20f;
    const float targetBase = clampf(lerpf(320.0f, 9500.0f, p.texture * p.texture) * srScale,
                                    8.0f, maxBase);
    if (!tankDelaySeeded) {
        smoothTankDelay.reset(targetBase);
        tankDelaySeeded = true;
    }
    const float baseSamps = clampf(smoothTankDelay.process(targetBase), 8.0f, maxBase);
    const float tapL = readDelayHermite(delayBufL, delayWriteIdx, baseSamps);
    const float tapR = readDelayHermite(delayBufR, delayWriteIdx, baseSamps * 1.19f);

    const float fb = lerpf(0.25f, 0.94f, p.tone);
    const float damp = lerpf(0.65f, 0.10f, p.tone);

    const float inTankL = fastTanh(p.extInL + fb * (0.72f * tapL + 0.28f * tapR));
    const float inTankR = fastTanh(p.extInR + fb * (0.72f * tapR - 0.28f * tapL));

    wgLpL = sanitizeState(inTankL + damp * (wgLpL - inTankL), 4.0f);
    wgLpR = sanitizeState(inTankR + damp * (wgLpR - inTankR), 4.0f);

    delayBufL[static_cast<size_t>(delayWriteIdx)] = sanitizeState(wgLpL, 2.0f);
    delayBufR[static_cast<size_t>(delayWriteIdx)] = sanitizeState(wgLpR, 2.0f);
    delayWriteIdx = (delayWriteIdx + 1) & kDelayMask;

    outL = lerpf(softLimit(sanitizeState(p.extInL, 8.0f), 2.0f), tapL, 0.7f);
    outR = lerpf(softLimit(sanitizeState(p.extInR, 8.0f), 2.0f), tapR, 0.7f);
}

// 12: Lab Sine Osc — Calibration vacuum-tube sine oscillator with Lissajous quadrature drift
void SoundEngine::processLabSineOsc(const EngineParams& p, float& outL, float& outR) noexcept {
    const float targetTone = clamp01(p.tone);
    const float targetTex  = clamp01(p.texture);
    if (!labSmoothSeeded) {
        labToneSmooth = targetTone;
        labQuadSmooth = targetTex;
        labSmoothSeeded = true;
    } else {
        const float smAlpha = clampf(invSr * 90.0f, 0.0005f, 0.05f);
        labToneSmooth += smAlpha * (targetTone - labToneSmooth);
        labQuadSmooth += smAlpha * (targetTex  - labQuadSmooth);
    }

    const float tone = labToneSmooth;
    const float tex  = labQuadSmooth;

    const float baseDt = clampf(p.freqHz * invSr, 1.0e-5f, 0.44f);
    phasesL[0] = wrapPhase(phasesL[0] + baseDt);

    // Smooth binaural quadrature drift (0 Hz calibration lock at tex=0, up to ~1.45 Hz at tex=1)
    const float beatHz = (tex > 0.005f) ? (1.45f * tex * tex) : 0.0f;
    labBeatPhase = wrapPhase(labBeatPhase + beatHz * invSr);

    const float quadOffset = 0.25f * tex + labBeatPhase;
    const float phL = phasesL[0];
    const float phR = wrapPhase(phL + quadOffset);

    auto harmonicFade = [](float dt) noexcept -> float {
        if (dt >= 0.44f) return 0.0f;
        if (dt <= 0.34f) return 1.0f;
        return (0.44f - dt) * 10.0f;
    };

    const float t2 = tone * tone;
    const float t3 = t2 * tone;
    const float w2 = 0.32f * tone * harmonicFade(baseDt * 2.0f);
    const float w3 = 0.14f * t2   * harmonicFade(baseDt * 3.0f);
    const float w4 = 0.06f * t3   * harmonicFade(baseDt * 4.0f);
    const float w5 = 0.025f * t3  * harmonicFade(baseDt * 5.0f);

    auto synthVoice = [&](float ph) noexcept -> float {
        float s = fastSin01(ph);
        if (w2 > 1.0e-4f) s += w2 * fastSin01(ph * 2.0f + 0.06f);
        if (w3 > 1.0e-4f) s += w3 * fastSin01(ph * 3.0f);
        if (w4 > 1.0e-4f) s += w4 * fastSin01(ph * 4.0f + 0.04f);
        if (w5 > 1.0e-4f) s += w5 * fastSin01(ph * 5.0f);
        return s;
    };

    float sigL = synthVoice(phL);
    float sigR = synthVoice(phR);

    // Subtle standing-wave flanking pure sines for velvety stereo depth as texture increases
    const float haloSpreadHz = std::min(0.22f + 0.85f * tex, p.freqHz * 0.10f);
    const float dtHaloL = clampf((p.freqHz - haloSpreadHz) * invSr, 1.0e-5f, 0.44f);
    const float dtHaloR = clampf((p.freqHz + haloSpreadHz * 1.09f) * invSr, 1.0e-5f, 0.44f);
    phasesL[1] = wrapPhase(phasesL[1] + dtHaloL);
    phasesR[1] = wrapPhase(phasesR[1] + dtHaloR);

    const float haloAmt = 0.26f * tex * tex;
    if (haloAmt > 1.0e-4f) {
        const float hL = fastSin01(phasesL[1]);
        const float hR = fastSin01(phasesR[1]);
        sigL += haloAmt * (0.82f * hL + 0.18f * hR);
        sigR += haloAmt * (0.82f * hR + 0.18f * hL);
    }

    const float norm = 1.0f / (1.0f + 0.52f * (w2 + w3 + w4 + w5) + 0.65f * haloAmt);
    sigL *= norm;
    sigR *= norm;

    // Delicate vacuum-tube even-harmonic warmth (100% pristine linear sine at tone=0)
    if (tone > 1.0e-3f) {
        const float tubeBlend = 0.65f * tone;
        const float drive = 1.0f + 0.55f * tone;
        const float bias = 0.08f * tone;
        const float biasOff = fastTanh(bias);
        const float warmL = (fastTanh(sigL * drive + bias) - biasOff) / drive;
        const float warmR = (fastTanh(sigR * drive + bias) - biasOff) / drive;
        sigL = lerpf(sigL, warmL * 1.18f, tubeBlend);
        sigR = lerpf(sigR, warmR * 1.18f, tubeBlend);
    }

    outL = sigL * 0.68f;
    outR = sigR * 0.68f;
}

// 13: Heterodyne Drift — Soviet theremin & beat-frequency analog sine with organic vibrato
void SoundEngine::processHeterodyneDrift(const EngineParams& p, float& outL, float& outR) noexcept {
    const float targetTone = clamp01(p.tone);
    const float targetTex  = clamp01(p.texture);
    if (!hetSmoothSeeded) {
        hetToneSmooth = targetTone;
        hetTexSmooth  = targetTex;
        hetSmoothSeeded = true;
    } else {
        const float smAlpha = clampf(invSr * 90.0f, 0.0005f, 0.05f);
        hetToneSmooth += smAlpha * (targetTone - hetToneSmooth);
        hetTexSmooth  += smAlpha * (targetTex  - hetTexSmooth);
    }

    const float tone = hetToneSmooth;
    const float tex  = hetTexSmooth;

    // Two slow incommensurate thermal/hand wander oscillators
    hetWanderPhaseA = wrapPhase(hetWanderPhaseA + 0.19f * invSr);
    hetWanderPhaseB = wrapPhase(hetWanderPhaseB + 0.47f * invSr);
    const float wanderA = fastSin01(hetWanderPhaseA);
    const float wanderB = fastSin01(hetWanderPhaseB);
    const float wander  = 0.62f * wanderA + 0.38f * wanderB;

    // Expressive stereo theremin vibrato whose depth breathes organically
    const float vibRateMod = hetVibRate * (0.94f + 0.12f * wanderB);
    hetVibPhaseL = wrapPhase(hetVibPhaseL + vibRateMod * invSr);
    hetVibPhaseR = wrapPhase(hetVibPhaseR + vibRateMod * 1.016f * invSr);

    const float vibEnv = 0.58f + 0.42f * wanderA;
    const float vibDepth = (0.0010f + 0.0155f * tex * tex) * vibEnv;
    const float wanderDepth = 0.0006f + 0.0052f * tex;

    const float freqL = p.freqHz * (1.0f + fastSin01(hetVibPhaseL) * vibDepth + wander * wanderDepth);
    const float freqR = p.freqHz * (1.0f + fastSin01(hetVibPhaseR) * vibDepth - wander * wanderDepth * 0.65f
                                    + 0.0013f * (0.20f + tex));

    const float dtL = clampf(freqL * invSr, 1.0e-5f, 0.44f);
    const float dtR = clampf(freqR * invSr, 1.0e-5f, 0.44f);
    phasesL[0] = wrapPhase(phasesL[0] + dtL);
    phasesR[0] = wrapPhase(phasesR[0] + dtR);

    auto harmonicFade = [](float dt) noexcept -> float {
        if (dt >= 0.44f) return 0.0f;
        if (dt <= 0.34f) return 1.0f;
        return (0.44f - dt) * 10.0f;
    };

    // Smooth LC heterodyne phase-pulling (self-PM with 1-sample average for anti-aliased velvet warmth)
    const float pullScaleL = (0.04f + 0.28f * tone) * kInvTwoPi * harmonicFade(dtL * 2.0f);
    const float pullScaleR = (0.04f + 0.28f * tone) * kInvTwoPi * harmonicFade(dtR * 2.0f);
    const float fundL = fastSin01(phasesL[0] + pullScaleL * hetPullL);
    const float fundR = fastSin01(phasesR[0] + pullScaleR * hetPullR);
    hetPullL = sanitize(0.5f * (hetPullL + fundL));
    hetPullR = sanitize(0.5f * (hetPullR + fundR));

    // Hollow, singing vocal/theremin harmonic glow (2nd warm + inverted 3rd hollow + airy 5th)
    const float t2 = tone * tone;
    const float t3 = t2 * tone;
    const float w2L = 0.24f * tone * harmonicFade(dtL * 2.0f);
    const float w3L = 0.16f * t2   * harmonicFade(dtL * 3.0f);
    const float w5L = 0.045f * t3  * harmonicFade(dtL * 5.0f);

    const float w2R = 0.24f * tone * harmonicFade(dtR * 2.0f);
    const float w3R = 0.16f * t2   * harmonicFade(dtR * 3.0f);
    const float w5R = 0.045f * t3  * harmonicFade(dtR * 5.0f);

    float sigL = fundL;
    if (w2L > 1.0e-4f) sigL += w2L * fastSin01(phasesL[0] * 2.0f + 0.14f);
    if (w3L > 1.0e-4f) sigL -= w3L * fastSin01(phasesL[0] * 3.0f);
    if (w5L > 1.0e-4f) sigL += w5L * fastSin01(phasesL[0] * 5.0f);

    float sigR = fundR;
    if (w2R > 1.0e-4f) sigR += w2R * fastSin01(phasesR[0] * 2.0f + 0.14f);
    if (w3R > 1.0e-4f) sigR -= w3R * fastSin01(phasesR[0] * 3.0f);
    if (w5R > 1.0e-4f) sigR += w5R * fastSin01(phasesR[0] * 5.0f);

    // Secondary heterodyne companion sine creating silky acoustic beat-frequency shimmer
    const float beatOffsetHz = std::min(0.55f + 2.45f * tex * (0.75f + 0.25f * wanderA), p.freqHz * 0.12f);
    const float dtGhostL = clampf((freqL - beatOffsetHz) * invSr, 1.0e-5f, 0.44f);
    const float dtGhostR = clampf((freqR + beatOffsetHz * 0.91f) * invSr, 1.0e-5f, 0.44f);
    phasesL[1] = wrapPhase(phasesL[1] + dtGhostL);
    phasesR[1] = wrapPhase(phasesR[1] + dtGhostR);

    const float ghostAmt = 0.34f * tex * (0.72f + 0.28f * wanderB);
    if (ghostAmt > 1.0e-4f) {
        const float gL = fastSin01(phasesL[1]);
        const float gR = fastSin01(phasesR[1]);
        sigL += ghostAmt * (0.78f * gL + 0.22f * gR);
        sigR += ghostAmt * (0.78f * gR + 0.22f * gL);
    }

    const float norm = 1.0f / (1.0f + 0.48f * (w2L + w3L + w5L) + 0.60f * ghostAmt);
    sigL *= norm;
    sigR *= norm;

    // Pitch-tracking velvet one-pole LP so dark tone stays shadowy sine & bright tone stays silky
    const float srF = static_cast<float>(sr);
    const float cutoffHz = clampf(p.freqHz * lerpf(1.65f, 9.0f, t2), 180.0f, srF * 0.42f);
    const float wc = kTwoPi * cutoffHz * invSr;
    const float lpAlpha = clampf(wc / (1.0f + wc), 0.01f, 0.88f);
    toneLpL = sanitize(toneLpL + lpAlpha * (sigL - toneLpL));
    toneLpR = sanitize(toneLpR + lpAlpha * (sigR - toneLpR));

    outL = toneLpL * 0.74f;
    outR = toneLpR * 0.74f;
}

} // namespace monolith::dsp
