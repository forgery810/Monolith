#include "DualFilterMatrix.h"

#include <algorithm>
#include <cmath>

namespace monolith::dsp {

void DualFilterMatrix::StereoFilterUnit::prepare(double sampleRate) {
    sr = isFiniteDouble(sampleRate) ? std::max(8000.0, sampleRate) : 48000.0;
    invSr = 1.0f / static_cast<float>(sr);
    typeFadeStep = 1.0f / std::max(64.0f, static_cast<float>(sr * 0.008));
    combL.assign(kMaxCombSamples, 0.0f);
    combR.assign(kMaxCombSamples, 0.0f);
    reset();
}

void DualFilterMatrix::StereoFilterUnit::reset() {
    ic1L = ic2L = ic1R = ic2R = 0.0f;
    cachedCut = -1.0f;
    cachedRes = -1.0f;
    std::fill(combL.begin(), combL.end(), 0.0f);
    std::fill(combR.begin(), combR.end(), 0.0f);
    combIdx = 0;
    activeType = -1;
    pendingType = -1;
    typeFadePhase = 0;
    typeFadeGain = 1.0f;
}

void DualFilterMatrix::StereoFilterUnit::processSample(int type, float cutoffHz, float res,
                                                       float preDrive, float invSqrtPreDrive,
                                                       float inL, float inR, float& outL, float& outR) noexcept {
    if (activeType < 0) {
        activeType = type;
        pendingType = type;
        typeFadePhase = 0;
        typeFadeGain = 1.0f;
    } else if (type != activeType && type != pendingType) {
        pendingType = type;
        if (typeFadePhase != 1)
            typeFadePhase = 1;
    }

    if (typeFadePhase == 1) {
        typeFadeGain -= typeFadeStep;
        if (typeFadeGain <= 0.0f) {
            typeFadeGain = 0.0f;
            if (activeType == 4 || pendingType == 4) {
                std::fill(combL.begin(), combL.end(), 0.0f);
                std::fill(combR.begin(), combR.end(), 0.0f);
                combIdx = 0;
            }
            ic1L = ic2L = ic1R = ic2R = 0.0f;
            activeType = pendingType;
            typeFadePhase = 2;
        }
    } else if (typeFadePhase == 2) {
        typeFadeGain += typeFadeStep;
        if (typeFadeGain >= 1.0f) {
            typeFadeGain = 1.0f;
            typeFadePhase = (pendingType != activeType) ? 1 : 0;
        }
    }

    inL = sanitizeState(inL, 8.0f);
    inR = sanitizeState(inR, 8.0f);

    const int curType = activeType;
    const float fc = clampf(sanitizeFinite(cutoffHz), 20.0f, static_cast<float>(sr) * 0.44f);
    const float r  = clampf(sanitizeFinite(res), 0.0f, 0.98f);

    if (curType == 4) {
        const float delaySamps = clampf(static_cast<float>(sr) / fc, 3.0f, static_cast<float>(kMaxCombSamples - 6));
        auto readComb = [&](const std::vector<float>& buf) noexcept -> float {
            const float readPos = static_cast<float>(combIdx) - delaySamps;
            const float fl = std::floor(readPos);
            const int i1 = static_cast<int>(fl) & kCombMask;
            const float frac = readPos - fl;
            const int i0 = (i1 - 1) & kCombMask;
            const int i2 = (i1 + 1) & kCombMask;
            const int i3 = (i1 + 2) & kCombMask;
            return cubicHermite(buf[static_cast<size_t>(i0)],
                                buf[static_cast<size_t>(i1)],
                                buf[static_cast<size_t>(i2)],
                                buf[static_cast<size_t>(i3)],
                                frac);
        };

        const float tapL = readComb(combL);
        const float tapR = readComb(combR);
        const float fb = lerpf(0.0f, 0.96f, r);

        const float nextL = fastTanh(inL * 0.7f * preDrive + tapL * fb);
        const float nextR = fastTanh(inR * 0.7f * preDrive + tapR * fb);

        combL[static_cast<size_t>(combIdx)] = sanitizeState(nextL, 1.5f);
        combR[static_cast<size_t>(combIdx)] = sanitizeState(nextR, 1.5f);
        combIdx = (combIdx + 1) & kCombMask;

        outL = softLimit(0.5f * (inL + nextL), 1.8f);
        outR = softLimit(0.5f * (inR + nextR), 1.8f);
        if (typeFadePhase != 0) {
            const float fg = typeFadeGain * typeFadeGain * (3.0f - 2.0f * typeFadeGain);
            outL *= fg;
            outR *= fg;
        }
        return;
    }

    if (std::abs(fc - cachedCut) > 0.2f || std::abs(r - cachedRes) > 0.0004f) {
        cachedCut = fc;
        cachedRes = r;
        g  = fastTanPi(fc * invSr);
        k  = 2.0f * (1.0f - r * 0.96f);
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }

    auto runChannel = [&](float x, float& ic1, float& ic2) noexcept -> float {
        const float driven = fastTanh(x * preDrive) * invSqrtPreDrive;
        const float v3 = driven - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;

        ic1 = sanitizeState(fastTanh((2.0f * v1 - ic1) * 0.65f) * (1.0f / 0.65f), 2.5f);
        ic2 = sanitizeState(fastTanh((2.0f * v2 - ic2) * 0.42f) * (1.0f / 0.42f), 3.0f);

        float y = v2;
        switch (curType) {
            case 0:  y = v2; break;
            case 1:  y = v1 * (1.0f + 0.6f * r); break;
            case 2:  y = driven - k * v1 - v2; break;
            case 3:  y = driven - k * v1; break;
            default: y = v2; break;
        }
        return softLimit(sanitizeState(y, 8.0f), 2.0f);
    };

    outL = runChannel(inL, ic1L, ic2L);
    outR = runChannel(inR, ic1R, ic2R);

    if (typeFadePhase != 0) {
        const float fg = typeFadeGain * typeFadeGain * (3.0f - 2.0f * typeFadeGain);
        outL *= fg;
        outR *= fg;
    }
}

void DualFilterMatrix::prepare(double sampleRate) {
    sr = isFiniteDouble(sampleRate) ? std::max(8000.0, sampleRate) : 48000.0;
    topoFadeStep = 1.0f / std::max(64.0f, static_cast<float>(sr * 0.008));
    filter1.prepare(sr);
    filter2.prepare(sr);

    smoothCut1.setTimeMs(12.0f, sr);
    smoothCut2.setTimeMs(12.0f, sr);
    smoothRes1.setTimeMs(12.0f, sr);
    smoothRes2.setTimeMs(12.0f, sr);
    smoothDrive.setTimeMs(12.0f, sr);

    reset();
}

void DualFilterMatrix::reset() {
    filter1.reset();
    filter2.reset();
    activeTopology = -1;
    pendingTopology = -1;
    topoFadePhase = 0;
    topoFadeGain = 1.0f;
    smoothersSeeded = false;
}

void DualFilterMatrix::processBlock(float* left, float* right, int numSamples, const FilterMatrixParams& p) noexcept {
    const float maxCut = static_cast<float>(sr) * 0.44f;
    const float targetCut1 = clampf(p.flt1Cutoff, 20.0f, maxCut);
    const float targetCut2 = clampf(p.flt2Cutoff, 20.0f, maxCut);
    const float targetRes1 = clampf(p.flt1Res, 0.0f, 0.98f);
    const float targetRes2 = clampf(p.flt2Res, 0.0f, 0.98f);
    const float targetDrv  = clamp01(p.drive);

    if (!smoothersSeeded) {
        smoothCut1.reset(targetCut1);
        smoothCut2.reset(targetCut2);
        smoothRes1.reset(targetRes1);
        smoothRes2.reset(targetRes2);
        smoothDrive.reset(targetDrv);
        smoothersSeeded = true;
    }

    if (activeTopology < 0) {
        activeTopology = p.topology;
        pendingTopology = p.topology;
        topoFadePhase = 0;
        topoFadeGain = 1.0f;
    } else if (p.topology != activeTopology && p.topology != pendingTopology) {
        pendingTopology = p.topology;
        if (topoFadePhase != 1)
            topoFadePhase = 1;
    }

    float preDrive1 = 1.0f, invSqrt1 = 1.0f;
    float preDrive2 = 1.0f, invSqrt2 = 1.0f;

    for (int i = 0; i < numSamples; ++i) {
        if (topoFadePhase == 1) {
            topoFadeGain -= topoFadeStep;
            if (topoFadeGain <= 0.0f) {
                topoFadeGain = 0.0f;
                activeTopology = pendingTopology;
                topoFadePhase = 2;
            }
        } else if (topoFadePhase == 2) {
            topoFadeGain += topoFadeStep;
            if (topoFadeGain >= 1.0f) {
                topoFadeGain = 1.0f;
                topoFadePhase = (pendingTopology != activeTopology) ? 1 : 0;
            }
        }

        const float c1  = clampf(smoothCut1.process(targetCut1), 20.0f, maxCut);
        const float c2  = clampf(smoothCut2.process(targetCut2), 20.0f, maxCut);
        const float r1  = clampf(smoothRes1.process(targetRes1), 0.0f, 0.98f);
        const float r2  = clampf(smoothRes2.process(targetRes2), 0.0f, 0.98f);
        const float drv = clamp01(smoothDrive.process(targetDrv));

        if ((i & 3) == 0) {
            preDrive1 = 1.0f + 2.8f * clamp01(drv);
            invSqrt1  = 1.0f / std::sqrt(preDrive1);
            preDrive2 = 1.0f + 1.4f * clamp01(drv);
            invSqrt2  = 1.0f / std::sqrt(preDrive2);
        }

        const float inL = left[i];
        const float inR = right[i];

        float outL = inL;
        float outR = inR;

        switch (activeTopology) {
            case 0: {
                float midL = 0.0f, midR = 0.0f;
                filter1.processSample(p.flt1Type, c1, r1, preDrive1, invSqrt1, inL, inR, midL, midR);
                filter2.processSample(p.flt2Type, c2, r2, preDrive2, invSqrt2, midL, midR, outL, outR);
                break;
            }
            case 1: {
                float aL = 0.0f, aR = 0.0f, bL = 0.0f, bR = 0.0f;
                filter1.processSample(p.flt1Type, c1, r1, preDrive1, invSqrt1, inL, inR, aL, aR);
                filter2.processSample(p.flt2Type, c2, r2, preDrive1, invSqrt1, inL, inR, bL, bR);
                outL = 0.7071f * (aL + bL);
                outR = 0.7071f * (aR + bR);
                break;
            }
            case 2: {
                float dummyR = 0.0f, dummyL = 0.0f;
                filter1.processSample(p.flt1Type, c1, r1, preDrive1, invSqrt1, inL, inL, outL, dummyR);
                filter2.processSample(p.flt2Type, c2, r2, preDrive1, invSqrt1, inR, inR, dummyL, outR);
                break;
            }
            default: break;
        }

        if (topoFadePhase != 0) {
            const float tg = topoFadeGain * topoFadeGain * (3.0f - 2.0f * topoFadeGain);
            outL *= tg;
            outR *= tg;
        }

        left[i]  = sanitizeState(outL, 8.0f);
        right[i] = sanitizeState(outR, 8.0f);
    }
}

} // namespace monolith::dsp
