#pragma once

#include "DspUtils.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace monolith::dsp {

// End-of-chain hearing & speaker protection stage:
// 1. Bit-exact IEEE-754 finite sanitization (safe under /fp:fast)
// 2. Stereo master DC blocker (~10 Hz)
// 3. Stereo-linked 1.5 ms lookahead brickwall peak limiter (-1.0 dBFS ceiling)
// 4. Slow sustained-overload RMS thermal protector (-5.0 dBFS RMS threshold, 3:1 soft ducking)
// 5. Final hard safety clamp (-0.5 dBFS) guaranteeing zero NaN/Inf/overshoot
class SafetyLimiter {
public:
    static constexpr int kBufSize = 512; // power of 2, supports lookahead up to 192 kHz+
    static constexpr int kBufMask = kBufSize - 1;

    // -1.0 dBFS brickwall target ceiling; -0.5 dBFS absolute hard clamp
    static constexpr float kCeiling     = 0.8912509f;
    static constexpr float kHardCeiling = 0.9440609f;
    // -5.0 dBFS sustained RMS thermal threshold (transparent for normal music/drones)
    static constexpr float kRmsThresh   = 0.5623413f;

    void prepare(double sampleRate) noexcept {
        sr = isFiniteDouble(sampleRate) ? std::max(8000.0, sampleRate) : 48000.0;
        const float srF = static_cast<float>(sr);

        lookaheadSamples = std::max(8, std::min(kBufSize - 8,
            static_cast<int>(std::round(sr * 0.0015)))); // 1.5 ms lookahead

        // Reach ~99% of target gain reduction inside the lookahead window
        const float atkTimeSec = static_cast<float>(lookaheadSamples) / (srF * 4.5f);
        attackCoeff  = std::exp(-1.0f / std::max(1.0f, atkTimeSec * srF));
        releaseCoeff = std::exp(-1.0f / std::max(1.0f, 0.160f * srF)); // 160 ms smooth release
        holdSamples  = std::max(1, static_cast<int>(std::round(sr * 0.015))); // 15 ms peak hold

        rmsEnvCoeff  = std::exp(-1.0f / std::max(1.0f, 0.250f * srF)); // 250 ms RMS window
        rmsAtkCoeff  = std::exp(-1.0f / std::max(1.0f, 0.180f * srF));
        rmsRelCoeff  = std::exp(-1.0f / std::max(1.0f, 0.650f * srF));

        dcL.prepare(sr, 10.0f);
        dcR.prepare(sr, 10.0f);
        reset();
    }

    void reset() noexcept {
        delayL.fill(0.0f);
        delayR.fill(0.0f);
        writeIdx = 0;
        dqHead = 0;
        dqTail = 0;
        sampleCounter = 0;
        gainEnv = 1.0f;
        holdCounter = 0;
        rmsSqEnv = 0.0f;
        rmsGainEnv = 1.0f;
        dcL.reset();
        dcR.reset();
    }

    int getLatencySamples() const noexcept {
        return lookaheadSamples;
    }

    void processSample(float& left, float& right) noexcept {
        // 1. IEEE-754 finite guard + pre-clamp before touching any state
        float inL = sanitizeState(left, 32.0f);
        float inR = sanitizeState(right, 32.0f);

        // 2. Master DC block to prevent rail-lock / subsonic speaker thumps
        inL = dcL.process(inL);
        inR = dcR.process(inR);

        // 3. Push sample into lookahead delay line
        const int readIdx = (writeIdx - lookaheadSamples) & kBufMask;
        const float delL = delayL[static_cast<size_t>(readIdx)];
        const float delR = delayR[static_cast<size_t>(readIdx)];
        delayL[static_cast<size_t>(writeIdx)] = inL;
        delayR[static_cast<size_t>(writeIdx)] = inR;
        writeIdx = (writeIdx + 1) & kBufMask;

        // O(1) amortized sliding-window stereo peak max over [sampleCounter - lookahead, sampleCounter]
        const float curPeak = std::max(std::abs(inL), std::abs(inR));
        while (dqHead != dqTail) {
            const int back = (dqTail - 1) & kBufMask;
            if (deque[static_cast<size_t>(back)].value <= curPeak)
                dqTail = back;
            else
                break;
        }
        deque[static_cast<size_t>(dqTail)] = { sampleCounter, curPeak };
        dqTail = (dqTail + 1) & kBufMask;

        const uint64_t windowSpan = static_cast<uint64_t>(lookaheadSamples);
        while (dqHead != dqTail) {
            const uint64_t age = sampleCounter - deque[static_cast<size_t>(dqHead)].index;
            if (age > windowSpan)
                dqHead = (dqHead + 1) & kBufMask;
            else
                break;
        }
        ++sampleCounter;

        const float winPeak = (dqHead != dqTail) ? deque[static_cast<size_t>(dqHead)].value : curPeak;
        const float targetGain = (winPeak > kCeiling) ? (kCeiling / winPeak) : 1.0f;

        // 4. Stereo-linked attack / hold / smooth release gain envelope
        if (targetGain < gainEnv) {
            gainEnv = targetGain + attackCoeff * (gainEnv - targetGain);
            holdCounter = holdSamples;
        } else if (holdCounter > 0) {
            --holdCounter;
        } else {
            gainEnv = targetGain + releaseCoeff * (gainEnv - targetGain);
        }

        // Exact instantaneous safety clamp so delayed sample can never overshoot kCeiling
        const float delPeak = std::max(std::abs(delL), std::abs(delR));
        float appliedGain = gainEnv;
        if (delPeak * appliedGain > kCeiling && delPeak > 1.0e-6f) {
            appliedGain = kCeiling / delPeak;
            if (appliedGain < gainEnv) {
                gainEnv = appliedGain;
                holdCounter = holdSamples;
            }
        }

        float outL = delL * appliedGain;
        float outR = delR * appliedGain;

        // 5. Slow sustained-overload RMS thermal guard (prevents painful continuous noise walls)
        const float instSq = 0.5f * (outL * outL + outR * outR);
        rmsSqEnv = instSq + rmsEnvCoeff * (rmsSqEnv - instSq);
        rmsSqEnv = sanitizeState(rmsSqEnv, 4.0f);
        const float rms = std::sqrt(std::max(0.0f, rmsSqEnv));

        float targetRmsGain = 1.0f;
        if (rms > kRmsThresh) {
            // Smooth ~3:1 compression above -5 dBFS sustained RMS (no std::pow in sample loop)
            const float ratio = kRmsThresh / rms;
            targetRmsGain = lerpf(std::sqrt(ratio), ratio, 0.34f);
        }
        const float rCoeff = (targetRmsGain < rmsGainEnv) ? rmsAtkCoeff : rmsRelCoeff;
        rmsGainEnv = targetRmsGain + rCoeff * (rmsGainEnv - targetRmsGain);

        outL *= rmsGainEnv;
        outR *= rmsGainEnv;

        // 6. Final C1-continuous soft-knee ceiling above kCeiling & bit-exact finite brickwall clamp
        auto softClipAboveCeiling = [](float x) noexcept -> float {
            const float ax = std::abs(x);
            if (ax <= kCeiling)
                return x;
            constexpr float head = kHardCeiling - kCeiling;
            const float shaped = kCeiling + head * fastTanh((ax - kCeiling) / head);
            return (x >= 0.0f) ? shaped : -shaped;
        };
        outL = softClipAboveCeiling(outL);
        outR = softClipAboveCeiling(outR);

        left  = sanitizeState(outL, kHardCeiling);
        right = sanitizeState(outR, kHardCeiling);
    }

    void processBlock(float* left, float* right, int numSamples) noexcept {
        for (int i = 0; i < numSamples; ++i)
            processSample(left[i], right[i]);
    }

private:
    struct PeakEntry {
        uint64_t index = 0;
        float    value = 0.0f;
    };

    double sr = 48000.0;
    int lookaheadSamples = 72;
    int holdSamples = 720;

    float attackCoeff  = 0.9f;
    float releaseCoeff = 0.9998f;
    float rmsEnvCoeff  = 0.9999f;
    float rmsAtkCoeff  = 0.9998f;
    float rmsRelCoeff  = 0.99995f;

    std::array<float, kBufSize> delayL {};
    std::array<float, kBufSize> delayR {};
    int writeIdx = 0;

    std::array<PeakEntry, kBufSize> deque {};
    int dqHead = 0;
    int dqTail = 0;
    uint64_t sampleCounter = 0;

    float gainEnv = 1.0f;
    int   holdCounter = 0;
    float rmsSqEnv = 0.0f;
    float rmsGainEnv = 1.0f;

    DcBlocker dcL, dcR;
};

} // namespace monolith::dsp
