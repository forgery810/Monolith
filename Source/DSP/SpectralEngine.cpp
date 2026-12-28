#include "SpectralEngine.h"

#include <algorithm>
#include <cmath>

namespace monolith::dsp {

namespace {
inline float wrapPi(float x) noexcept {
    if (!isFiniteBits(x))
        return 0.0f;
    return x - kTwoPi * std::floor((x + kPi) * kInvTwoPi);
}
} // namespace

SpectralEngine::SpectralEngine() {
    for (int n = 0; n < kFftSize; ++n) {
        hannWindow[static_cast<size_t>(n)] =
            0.5f * (1.0f - std::cos(kTwoPi * static_cast<float>(n) / static_cast<float>(kFftSize)));
    }
    tiltTable.fill(1.0f);
    rng.seed(0x53504543u);
    prepare(48000.0);
}

void SpectralEngine::prepare(double sampleRate) {
    sr = isFiniteDouble(sampleRate) ? std::max(8000.0, sampleRate) : 48000.0;

    const float minFreq = 35.0f;
    const float maxFreq = std::min(18000.0f, static_cast<float>(sr) * 0.46f);
    const float hzPerBin = static_cast<float>(sr) / static_cast<float>(kFftSize);

    for (int i = 0; i <= WaterfallFrame::kNumDisplayBins; ++i) {
        const float norm = static_cast<float>(i) / static_cast<float>(WaterfallFrame::kNumDisplayBins);
        const float freq = minFreq * std::pow(maxFreq / minFreq, norm);
        const int bin = static_cast<int>(std::round(freq / hzPerBin));
        displayBinEdges[static_cast<size_t>(i)] = std::max(1, std::min(kNumBins - 1, bin));
    }

    cachedTilt = -99.0f;
    wetFadeStep = 1.0f / std::max(64.0f, static_cast<float>(sr * 0.010));
    smoothMix.setTimeMs(12.0f, sr);
    updateTiltTable(0.0f);
    reset();
}

void SpectralEngine::reset() {
    for (int ch = 0; ch < 2; ++ch) {
        inRing[static_cast<size_t>(ch)].fill(0.0f);
        outRing[static_cast<size_t>(ch)].fill(0.0f);
        dryDelayRing[static_cast<size_t>(ch)].fill(0.0f);
        prevInPhase[static_cast<size_t>(ch)].fill(0.0f);
        synthPhase[static_cast<size_t>(ch)].fill(0.0f);
        storedMag[static_cast<size_t>(ch)].fill(0.0f);
        tempMag[static_cast<size_t>(ch)].fill(0.0f);
        tempFreq[static_cast<size_t>(ch)].fill(0.0f);
    }
    realFftBuf.fill(0.0f);
    ringWriteIdx = 0;
    hopCounter = 0;
    waterfallSkipCounter = 0;
    wasFrozen = false;
    bypassSeeded = false;
    wetNeedsReset = false;
    wetEnableGain = 1.0f;
    mixSeeded = false;
    smoothMix.reset(0.0f);
}

void SpectralEngine::updateTiltTable(float tiltParam) noexcept {
    const float clamped = clampf(tiltParam, -1.0f, 1.0f);
    if (std::abs(clamped - cachedTilt) < 1.0e-4f)
        return;
    cachedTilt = clamped;

    if (std::abs(clamped) <= 0.005f) {
        tiltTable.fill(1.0f);
        return;
    }

    const float logMaxBins = std::log2(static_cast<float>(kNumBins));
    tiltTable[0] = 1.0f;
    for (int k = 1; k < kNumBins; ++k) {
        const float logNorm = (std::log2(static_cast<float>(k)) / logMaxBins) - 0.45f;
        tiltTable[static_cast<size_t>(k)] = clampf(std::pow(2.0f, clamped * 2.2f * logNorm), 0.12f, 4.5f);
    }
}

void SpectralEngine::processBlock(float* left, float* right, int numSamples,
                                  const SpectralParams& params,
                                  WaterfallFifo* waterfallOut) noexcept {
    constexpr int mask = kFftSize - 1;
    const float targetMix = clamp01(params.mix);
    if (!mixSeeded) {
        smoothMix.reset(targetMix);
        mixSeeded = true;
    }

    const bool wantActive = params.enabled && (targetMix >= 0.002f || smoothMix.state >= 0.001f || params.freeze);
    if (!bypassSeeded) {
        wetEnableGain = wantActive ? 1.0f : 0.0f;
        wetNeedsReset = wantActive;
        bypassSeeded = true;
    }

    const bool bypassSynthesis = (!wantActive) && (wetEnableGain <= 0.0f);
    if (bypassSynthesis && wetNeedsReset) {
        for (int ch = 0; ch < 2; ++ch) {
            outRing[static_cast<size_t>(ch)].fill(0.0f);
            storedMag[static_cast<size_t>(ch)].fill(0.0f);
            prevInPhase[static_cast<size_t>(ch)].fill(0.0f);
            synthPhase[static_cast<size_t>(ch)].fill(0.0f);
        }
        wasFrozen = false;
        wetNeedsReset = false;
    }

    if (!bypassSynthesis)
        updateTiltTable(params.tilt);

    for (int i = 0; i < numSamples; ++i) {
        const float curMix = clamp01(smoothMix.process(targetMix));
        if (wantActive) {
            if (wetEnableGain < 1.0f)
                wetEnableGain = std::min(1.0f, wetEnableGain + wetFadeStep);
            wetNeedsReset = true;
        } else if (wetEnableGain > 0.0f) {
            wetEnableGain = std::max(0.0f, wetEnableGain - wetFadeStep);
        }

        const float inL = sanitizeState(left[i], 8.0f);
        const float inR = sanitizeState(right[i], 8.0f);

        const float dryL = dryDelayRing[0][static_cast<size_t>(ringWriteIdx)];
        const float dryR = dryDelayRing[1][static_cast<size_t>(ringWriteIdx)];

        dryDelayRing[0][static_cast<size_t>(ringWriteIdx)] = inL;
        dryDelayRing[1][static_cast<size_t>(ringWriteIdx)] = inR;

        inRing[0][static_cast<size_t>(ringWriteIdx)] = inL;
        inRing[1][static_cast<size_t>(ringWriteIdx)] = inR;

        const float wetL = softLimit(sanitizeState(outRing[0][static_cast<size_t>(ringWriteIdx)], 8.0f), 1.8f);
        const float wetR = softLimit(sanitizeState(outRing[1][static_cast<size_t>(ringWriteIdx)], 8.0f), 1.8f);
        outRing[0][static_cast<size_t>(ringWriteIdx)] = 0.0f;
        outRing[1][static_cast<size_t>(ringWriteIdx)] = 0.0f;

        if (bypassSynthesis) {
            left[i]  = dryL;
            right[i] = dryR;
        } else {
            const float wg = wetEnableGain * wetEnableGain * (3.0f - 2.0f * wetEnableGain);
            const float effMix = curMix * wg;
            left[i]  = sanitizeState(lerpf(dryL, wetL, effMix), 4.0f);
            right[i] = sanitizeState(lerpf(dryR, wetR, effMix), 4.0f);
        }

        ringWriteIdx = (ringWriteIdx + 1) & mask;
        ++hopCounter;
        if (hopCounter >= kHopSize) {
            hopCounter = 0;
            if (bypassSynthesis) {
                wasFrozen = false;
                if (waterfallOut != nullptr && ((++waterfallSkipCounter & 1) == 0))
                    processBypassedWaterfallFrame(waterfallOut);
            } else {
                processFftFrame(params, waterfallOut);
            }
        }
    }
}

void SpectralEngine::pushWaterfallFromMagnitudes(const float* magL, const float* magR,
                                                 WaterfallFifo* waterfallOut) noexcept {
    if (waterfallOut == nullptr || magL == nullptr)
        return;

    WaterfallFrame wf;
    constexpr float displayScale = 16.0f / static_cast<float>(kFftSize);
    for (int b = 0; b < WaterfallFrame::kNumDisplayBins; ++b) {
        const int bStart = displayBinEdges[static_cast<size_t>(b)];
        const int bEnd   = std::max(bStart + 1, displayBinEdges[static_cast<size_t>(b + 1)]);
        float peak = 0.0f;
        if (magR == nullptr) {
            for (int k = bStart; k < bEnd; ++k) {
                const float m = magL[static_cast<size_t>(k)];
                if (m > peak)
                    peak = m;
            }
        } else {
            for (int k = bStart; k < bEnd; ++k) {
                const float m = 0.5f * (magL[static_cast<size_t>(k)] + magR[static_cast<size_t>(k)]);
                if (m > peak)
                    peak = m;
            }
        }
        const float amp  = peak * displayScale;
        const float db   = 20.0f * std::log10(std::max(1.0e-5f, amp));
        const float norm = clamp01((db + 76.0f) / 76.0f);
        wf.bins[static_cast<size_t>(b)] = clamp01(norm * (1.35f - 0.35f * norm));
    }
    waterfallOut->push(wf);
}

void SpectralEngine::processBypassedWaterfallFrame(WaterfallFifo* waterfallOut) noexcept {
    constexpr int mask = kFftSize - 1;
    for (int n = 0; n < kFftSize; ++n) {
        const int idx = (ringWriteIdx + n) & mask;
        const float mono = 0.5f * (inRing[0][static_cast<size_t>(idx)] + inRing[1][static_cast<size_t>(idx)]);
        realFftBuf[static_cast<size_t>(n)] = mono * hannWindow[static_cast<size_t>(n)];
    }

    fft.performFrequencyOnlyForwardTransform(realFftBuf.data(), true);
    pushWaterfallFromMagnitudes(realFftBuf.data(), nullptr, waterfallOut);
}

void SpectralEngine::processFftFrame(const SpectralParams& params, WaterfallFifo* waterfallOut) noexcept {
    std::array<float, kNumBins> magL {};
    std::array<float, kNumBins> magR {};

    processChannelFrame(0, params, magL);
    processChannelFrame(1, params, magR);
    wasFrozen = params.freeze;

    if (waterfallOut != nullptr && ((++waterfallSkipCounter & 1) == 0))
        pushWaterfallFromMagnitudes(magL.data(), magR.data(), waterfallOut);
}

void SpectralEngine::processChannelFrame(int ch, const SpectralParams& params,
                                         std::array<float, kNumBins>& outMag) noexcept {
    constexpr int mask = kFftSize - 1;
    const auto cIdx = static_cast<size_t>(ch);

    for (int n = 0; n < kFftSize; ++n) {
        const int idx = (ringWriteIdx + n) & mask;
        realFftBuf[static_cast<size_t>(n)] = inRing[cIdx][static_cast<size_t>(idx)] * hannWindow[static_cast<size_t>(n)];
    }

    fft.performRealOnlyForwardTransform(realFftBuf.data(), true);

    const float smear = clamp01(params.smear);
    const float safeShiftSt = clampf(params.shiftSt, -12.0f, 12.0f);
    const float temporalFeedback = smear * 0.945f;
    const float expectedOmega = kTwoPi * static_cast<float>(kHopSize) / static_cast<float>(kFftSize);
    const bool bypassPhaseSynth = (!params.freeze && smear < 0.004f && std::abs(safeShiftSt) < 0.04f);

    const float dcSign = (realFftBuf[0] >= 0.0f) ? 1.0f : -1.0f;
    const float nyqSign = (realFftBuf[static_cast<size_t>((kNumBins - 1) * 2)] >= 0.0f) ? 1.0f : -1.0f;

    // 1. Analysis + Temporal Smear / Freeze capture
    constexpr float kMaxBinMag = 3.0f * static_cast<float>(kFftSize);
    for (int k = 0; k < kNumBins; ++k) {
        const float re = sanitizeFinite(realFftBuf[static_cast<size_t>(k * 2)]);
        const float im = sanitizeFinite(realFftBuf[static_cast<size_t>(k * 2 + 1)]);
        const float mag = clampf(std::sqrt(re * re + im * im), 0.0f, kMaxBinMag);
        const float ph  = fastAtan2(im, re);

        const float dPhi = wrapPi(ph - prevInPhase[cIdx][static_cast<size_t>(k)] - expectedOmega * static_cast<float>(k));
        prevInPhase[cIdx][static_cast<size_t>(k)] = ph;

        if (!params.freeze) {
            storedMag[cIdx][static_cast<size_t>(k)] = lerpf(mag, storedMag[cIdx][static_cast<size_t>(k)], temporalFeedback);
            tempFreq[cIdx][static_cast<size_t>(k)]  = expectedOmega * static_cast<float>(k) + dPhi;
        } else if (!wasFrozen) {
            storedMag[cIdx][static_cast<size_t>(k)] = std::max(mag, storedMag[cIdx][static_cast<size_t>(k)]);
        }
    }

    // 2. Frequency-axis Gaussian/triangular bin smear
    const float spatialBlur = smear * smear * 0.65f;
    for (int k = 0; k < kNumBins; ++k) {
        const float m0 = storedMag[cIdx][static_cast<size_t>(k)];
        if (spatialBlur > 0.001f && k > 1 && k < kNumBins - 2) {
            const float neighbors =
                0.28f * (storedMag[cIdx][static_cast<size_t>(k - 1)] + storedMag[cIdx][static_cast<size_t>(k + 1)]) +
                0.22f * (storedMag[cIdx][static_cast<size_t>(k - 2)] + storedMag[cIdx][static_cast<size_t>(k + 2)]);
            tempMag[cIdx][static_cast<size_t>(k)] = lerpf(m0, neighbors, spatialBlur);
        } else {
            tempMag[cIdx][static_cast<size_t>(k)] = m0;
        }
    }
    if (params.freeze && spatialBlur > 0.01f) {
        for (int k = 1; k < kNumBins - 1; ++k) {
            storedMag[cIdx][static_cast<size_t>(k)] = lerpf(
                storedMag[cIdx][static_cast<size_t>(k)],
                tempMag[cIdx][static_cast<size_t>(k)],
                0.08f * smear);
        }
    }

    // 3. Formant / Pitch Shift + Precomputed Tilt + Real-Only Complex Packing
    const bool doShift = std::abs(safeShiftSt) >= 0.04f;
    const float shiftRatio = doShift ? std::pow(2.0f, safeShiftSt / 12.0f) : 1.0f;
    const float invShiftRatio = 1.0f / shiftRatio;
    const float diffusion = (params.freeze ? 0.42f : 0.0f) + smear * 0.78f;
    const float jitterScale = kPi * clamp01(diffusion) * 0.35f;

    for (int k = 0; k < kNumBins; ++k) {
        float finalMag = tempMag[cIdx][static_cast<size_t>(k)];

        if (doShift) {
            const float srcBin = static_cast<float>(k) * invShiftRatio;
            if (srcBin >= 0.0f && srcBin < static_cast<float>(kNumBins - 1)) {
                const int i0 = static_cast<int>(srcBin);
                const float frac = srcBin - static_cast<float>(i0);
                finalMag = lerpf(tempMag[cIdx][static_cast<size_t>(i0)],
                                 tempMag[cIdx][static_cast<size_t>(i0 + 1)],
                                 frac);
            } else {
                finalMag = 0.0f;
            }
        }

        finalMag = clampf(finalMag * tiltTable[static_cast<size_t>(k)], 0.0f, kMaxBinMag);
        outMag[static_cast<size_t>(k)] = finalMag;

        float phOut = prevInPhase[cIdx][static_cast<size_t>(k)];
        if (!bypassPhaseSynth) {
            const int srcIdx = std::max(0, std::min(kNumBins - 1,
                static_cast<int>(std::round(static_cast<float>(k) * invShiftRatio))));
            const float step = tempFreq[cIdx][static_cast<size_t>(srcIdx)] * shiftRatio;
            const float jitter = rng.nextBipolar() * jitterScale;
            synthPhase[cIdx][static_cast<size_t>(k)] = wrapPi(synthPhase[cIdx][static_cast<size_t>(k)] + step + jitter);
            phOut = synthPhase[cIdx][static_cast<size_t>(k)];
        } else {
            synthPhase[cIdx][static_cast<size_t>(k)] = phOut;
        }

        if (k == 0) {
            realFftBuf[0] = finalMag * dcSign * 0.25f;
            realFftBuf[1] = 0.0f;
        } else if (k == kNumBins - 1) {
            realFftBuf[static_cast<size_t>(k * 2)]     = finalMag * nyqSign * 0.25f;
            realFftBuf[static_cast<size_t>(k * 2 + 1)] = 0.0f;
        } else {
            const float ph01 = phOut * kInvTwoPi;
            realFftBuf[static_cast<size_t>(k * 2)]     = finalMag * fastCos01(ph01);
            realFftBuf[static_cast<size_t>(k * 2 + 1)] = finalMag * fastSin01(ph01);
        }
    }

    // 4. Real-only Inverse FFT + Hann synthesis window + COLA normalization (1 / 1.5)
    fft.performRealOnlyInverseTransform(realFftBuf.data());

    constexpr float kColaNorm = 1.0f / 1.5f;
    for (int n = 0; n < kFftSize; ++n) {
        const int idx = (ringWriteIdx + n) & mask;
        const float sample = realFftBuf[static_cast<size_t>(n)] * hannWindow[static_cast<size_t>(n)] * kColaNorm;
        outRing[cIdx][static_cast<size_t>(idx)] += sample;
    }
}

} // namespace monolith::dsp
