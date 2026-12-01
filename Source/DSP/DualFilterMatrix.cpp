#include "DualFilterMatrix.h"

#include <algorithm>
#include <cmath>

namespace monolith::dsp {

void DualFilterMatrix::StereoFilterUnit::prepare(double sampleRate) {
    sr = std::max(8000.0, sampleRate);
    invSr = 1.0f / static_cast<float>(sr);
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
}

void DualFilterMatrix::StereoFilterUnit::processSample(int type, float cutoffHz, float res,
                                                       float preDrive, float invSqrtPreDrive,
                                                       float inL, float inR, float& outL, float& outR) noexcept {
    const float fc = clampf(cutoffHz, 20.0f, static_cast<float>(sr) * 0.44f);
    const float r  = clampf(res, 0.0f, 0.98f);

    if (type == 4) {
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

        combL[static_cast<size_t>(combIdx)] = sanitize(nextL);
        combR[static_cast<size_t>(combIdx)] = sanitize(nextR);
        combIdx = (combIdx + 1) & kCombMask;

        outL = 0.5f * (inL + nextL);
        outR = 0.5f * (inR + nextR);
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

        ic1 = sanitize(fastTanh((2.0f * v1 - ic1) * 0.65f) * (1.0f / 0.65f));
        ic2 = sanitize(2.0f * v2 - ic2);

        switch (type) {
            case 0:  return v2;
            case 1:  return v1 * (1.0f + 0.6f * r);
            case 2:  return driven - k * v1 - v2;
            case 3:  return driven - k * v1;
            default: return v2;
        }
    };

    outL = runChannel(inL, ic1L, ic2L);
    outR = runChannel(inR, ic1R, ic2R);
}

void DualFilterMatrix::prepare(double sampleRate) {
    sr = std::max(8000.0, sampleRate);
    filter1.prepare(sr);
    filter2.prepare(sr);

    smoothCut1.setTimeMs(12.0f, sr);
    smoothCut2.setTimeMs(12.0f, sr);
    smoothRes1.setTimeMs(12.0f, sr);
    smoothRes2.setTimeMs(12.0f, sr);
    smoothDrive.setTimeMs(12.0f, sr);

    smoothCut1.reset(2400.0f);
    smoothCut2.reset(780.0f);
    smoothRes1.reset(0.28f);
    smoothRes2.reset(0.35f);
    smoothDrive.reset(0.22f);
}

void DualFilterMatrix::reset() {
    filter1.reset();
    filter2.reset();
}

void DualFilterMatrix::processBlock(float* left, float* right, int numSamples, const FilterMatrixParams& p) noexcept {
    float preDrive1 = 1.0f, invSqrt1 = 1.0f;
    float preDrive2 = 1.0f, invSqrt2 = 1.0f;

    for (int i = 0; i < numSamples; ++i) {
        const float c1  = smoothCut1.process(p.flt1Cutoff);
        const float c2  = smoothCut2.process(p.flt2Cutoff);
        const float r1  = smoothRes1.process(p.flt1Res);
        const float r2  = smoothRes2.process(p.flt2Res);
        const float drv = smoothDrive.process(p.drive);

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

        switch (p.topology) {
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

        left[i]  = sanitize(outL);
        right[i] = sanitize(outR);
    }
}

} // namespace monolith::dsp
