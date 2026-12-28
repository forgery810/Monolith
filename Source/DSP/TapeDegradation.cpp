#include "TapeDegradation.h"

#include <algorithm>
#include <cmath>

namespace monolith::dsp {

void TapeDegradation::prepare(double sampleRate) {
    sr = isFiniteDouble(sampleRate) ? std::max(8000.0, sampleRate) : 48000.0;
    invSr = 1.0f / static_cast<float>(sr);
    rng.seed(0x54415045u);
    smoothWow.setTimeMs(14.0f, sr);
    smoothWear.setTimeMs(12.0f, sr);
    smoothSat.setTimeMs(12.0f, sr);
    smoothDec.setTimeMs(12.0f, sr);
    signalEnvRelCoeff = std::exp(-1.0f / std::max(1.0f, 0.350f * static_cast<float>(sr)));
    reset();
}

void TapeDegradation::reset() {
    bufL.fill(0.0f);
    bufR.fill(0.0f);
    writeIdx = 0;
    wowPhaseL = 0.0f;
    wowPhaseR = 0.22f;
    flutterPhaseL = 0.0f;
    flutterPhaseR = 0.41f;
    dropoutSamplesLeft = 0;
    dropoutTargetGain = 1.0f;
    dropoutEnv = 1.0f;
    wearLpL = wearLpR = 0.0f;
    signalEnv = 0.0f;
    preHistL = preHistR = 0.0f;
    deHistL = deHistR = 0.0f;
    decCounter = 0.0f;
    holdL = holdR = 0.0f;
    decLpL = decLpR = 0.0f;
    smoothersSeeded = false;
}

void TapeDegradation::processBlock(float* left, float* right, int numSamples, const TapeParams& p) noexcept {
    constexpr int mask = kDelayBufSize - 1;
    const float targetWow  = clamp01(p.wow);
    const float targetWear = clamp01(p.wear);
    const float targetSat  = clamp01(p.sat);
    const float targetDec  = clamp01(p.decimate);

    if (!smoothersSeeded) {
        smoothWow.reset(targetWow);
        smoothWear.reset(targetWear);
        smoothSat.reset(targetSat);
        smoothDec.reset(targetDec);
        smoothersSeeded = true;
    }

    const float srF = static_cast<float>(sr);
    const float baseDelay = 0.012f * srF;

    auto readTape = [&](const std::array<float, kDelayBufSize>& buf, float delaySamples) noexcept -> float {
        if (!isFiniteBits(delaySamples))
            delaySamples = 4.0f;
        const float d = clampf(delaySamples, 2.0f, static_cast<float>(kDelayBufSize - 6));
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
    };

    for (int i = 0; i < numSamples; ++i) {
        const float wowAmt  = clamp01(smoothWow.process(targetWow));
        const float wearAmt = clamp01(smoothWear.process(targetWear));
        const float satAmt  = clamp01(smoothSat.process(targetSat));
        const float decAmt  = clamp01(smoothDec.process(targetDec));

        const float safeInL = sanitizeState(left[i], 8.0f);
        const float safeInR = sanitizeState(right[i], 8.0f);
        bufL[static_cast<size_t>(writeIdx)] = safeInL;
        bufR[static_cast<size_t>(writeIdx)] = safeInR;

        wowPhaseL += 0.42f * invSr;
        wowPhaseR += 0.435f * invSr;
        flutterPhaseL += 6.7f * invSr;
        flutterPhaseR += 7.1f * invSr;
        if (wowPhaseL >= 1.0f) wowPhaseL -= 1.0f;
        if (wowPhaseR >= 1.0f) wowPhaseR -= 1.0f;
        if (flutterPhaseL >= 1.0f) flutterPhaseL -= 1.0f;
        if (flutterPhaseR >= 1.0f) flutterPhaseR -= 1.0f;

        float xL = safeInL;
        float xR = safeInR;
        if (wowAmt > 0.0005f) {
            const float wowDepth = wowAmt * 0.0045f * srF;
            const float fltDepth = wowAmt * 0.00055f * srF;
            const float modL = fastSin01(wowPhaseL) * wowDepth
                             + (fastSin01(flutterPhaseL) + 0.4f * fastSin01(flutterPhaseL * 1.73f)) * fltDepth;
            const float modR = fastSin01(wowPhaseR) * wowDepth
                             + (fastSin01(flutterPhaseR) + 0.4f * fastSin01(flutterPhaseR * 1.69f)) * fltDepth;
            const float tapeL = readTape(bufL, baseDelay + modL);
            const float tapeR = readTape(bufR, baseDelay + modR);
            // Smoothstep crossfade into the 12 ms tape delay over wow in [0, 0.06] so 0 <-> active never clicks
            const float wb = clamp01(wowAmt * 16.0f);
            const float wSmooth = wb * wb * (3.0f - 2.0f * wb);
            xL = lerpf(safeInL, tapeL, wSmooth);
            xR = lerpf(safeInR, tapeR, wSmooth);
        }

        const float dropoutProb = (wearAmt * wearAmt) * 0.0018f;
        if (dropoutSamplesLeft <= 0) {
            dropoutTargetGain = 1.0f;
            if (wearAmt > 0.01f && rng.nextFloat() < dropoutProb) {
                dropoutSamplesLeft = static_cast<int>((0.008f + 0.045f * rng.nextFloat()) * srF);
                dropoutTargetGain = lerpf(0.75f, 0.08f, wearAmt * (0.4f + 0.6f * rng.nextFloat()));
            }
        } else {
            --dropoutSamplesLeft;
        }
        dropoutEnv += 0.008f * (dropoutTargetGain - dropoutEnv);

        if (wearAmt > 0.002f) {
            const float instLevel = std::max(std::abs(xL), std::abs(xR));
            if (instLevel > signalEnv)
                signalEnv = instLevel;
            else
                signalEnv *= signalEnvRelCoeff;
            if (signalEnv < 1.0e-6f)
                signalEnv = 0.0f;

            const float noiseGate = clamp01(signalEnv * 40.0f);
            const float grit = (noiseGate > 0.0f && rng.nextFloat() < (0.003f * wearAmt))
                ? rng.nextBipolar() * 0.14f * wearAmt * noiseGate
                : 0.0f;
            const float hiss = rng.nextBipolar() * 0.0035f * wearAmt * noiseGate;
            const float lpAlpha = lerpf(0.14f, 0.96f, dropoutEnv);
            wearLpL = sanitizeState(wearLpL + lpAlpha * ((xL * dropoutEnv + grit + hiss) - wearLpL), 8.0f);
            wearLpR = sanitizeState(wearLpR + lpAlpha * ((xR * dropoutEnv + grit + hiss) - wearLpR), 8.0f);
            xL = lerpf(xL, wearLpL, wearAmt);
            xR = lerpf(xR, wearLpR, wearAmt);
        } else {
            wearLpL = xL;
            wearLpR = xR;
        }

        if (satAmt > 0.002f) {
            const float drive = 1.0f + 5.5f * satAmt * satAmt;
            const float invSqrtDrive = 1.0f / std::sqrt(drive);
            const float bias = 0.22f * satAmt;
            const float biasOffset = fastTanh(bias);
            const float satMix = clamp01(satAmt * 1.4f);

            const float preL = xL + 0.35f * satAmt * (xL - preHistL);
            const float preR = xR + 0.35f * satAmt * (xR - preHistR);
            preHistL = xL;
            preHistR = xR;

            const float satL = (fastTanh(preL * drive + bias) - biasOffset) * invSqrtDrive;
            const float satR = (fastTanh(preR * drive + bias) - biasOffset) * invSqrtDrive;

            deHistL = sanitizeState(deHistL + 0.65f * (satL - deHistL), 8.0f);
            deHistR = sanitizeState(deHistR + 0.65f * (satR - deHistR), 8.0f);
            xL = lerpf(xL, deHistL, satMix);
            xR = lerpf(xR, deHistR, satMix);
        } else {
            preHistL = xL;
            preHistR = xR;
            deHistL = xL;
            deHistR = xR;
        }

        if (decAmt > 0.002f) {
            const float decStep = 1.0f + 22.0f * (decAmt * decAmt);
            const float decMix = clamp01(decAmt * 2.5f);
            decCounter += 1.0f;
            if (decCounter >= decStep) {
                decCounter -= decStep;
                holdL = xL;
                holdR = xR;
            }
            decLpL = sanitizeState(decLpL + 0.55f * (holdL - decLpL), 8.0f);
            decLpR = sanitizeState(decLpR + 0.55f * (holdR - decLpR), 8.0f);
            xL = lerpf(xL, decLpL, decMix);
            xR = lerpf(xR, decLpR, decMix);
        } else {
            holdL = decLpL = xL;
            holdR = decLpR = xR;
        }

        left[i]  = sanitizeState(xL, 4.0f);
        right[i] = sanitizeState(xR, 4.0f);
        writeIdx = (writeIdx + 1) & mask;
    }
}

} // namespace monolith::dsp
