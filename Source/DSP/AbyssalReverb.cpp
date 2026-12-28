#include "AbyssalReverb.h"

#include <algorithm>
#include <cmath>

namespace monolith::dsp {

namespace {
constexpr std::array<float, AbyssalReverb::kNumLines> kBaseDelays48k {
    1423.0f, 1871.0f, 2297.0f, 2749.0f, 3209.0f, 3761.0f, 4391.0f, 5003.0f
};

constexpr std::array<float, AbyssalReverb::kNumLines> kModRatesHz {
    0.13f, 0.17f, 0.21f, 0.23f, 0.29f, 0.31f, 0.37f, 0.41f
};

inline float readLineLinear(const std::vector<float>& buf, int writePos, float delaySamps) noexcept {
    constexpr int mask = AbyssalReverb::kMaxLineSamples - 1;
    const float d = clampf(delaySamps, 2.0f, static_cast<float>(AbyssalReverb::kMaxLineSamples - 4));
    const float pos = static_cast<float>(writePos) - d;
    const float fl = std::floor(pos);
    const int i0 = static_cast<int>(fl) & mask;
    const int i1 = (i0 + 1) & mask;
    const float frac = pos - fl;
    return lerpf(buf[static_cast<size_t>(i0)], buf[static_cast<size_t>(i1)], frac);
}

inline float readLoopLinear(const std::vector<float>& buf, int writePos, float delaySamps) noexcept {
    constexpr int mask = AbyssalReverb::kLoopBufSamples - 1;
    const float d = clampf(delaySamps, 1.0f, static_cast<float>(AbyssalReverb::kLoopBufSamples - 4));
    const float pos = static_cast<float>(writePos) - d;
    const float fl = std::floor(pos);
    const int i0 = static_cast<int>(fl) & mask;
    const int i1 = (i0 + 1) & mask;
    const float frac = pos - fl;
    return lerpf(buf[static_cast<size_t>(i0)], buf[static_cast<size_t>(i1)], frac);
}
} // namespace

void AbyssalReverb::hadamard8(std::array<float, kNumLines>& x) noexcept {
    for (int step = 1; step < kNumLines; step <<= 1) {
        for (int i = 0; i < kNumLines; i += (step << 1)) {
            for (int j = 0; j < step; ++j) {
                const float a = x[static_cast<size_t>(i + j)];
                const float b = x[static_cast<size_t>(i + j + step)];
                x[static_cast<size_t>(i + j)]        = a + b;
                x[static_cast<size_t>(i + j + step)] = a - b;
            }
        }
    }
    constexpr float kNorm = 0.35355339059f;
    for (auto& v : x)
        v *= kNorm;
}

void AbyssalReverb::prepare(double sampleRate) {
    sr = isFiniteDouble(sampleRate) ? std::max(8000.0, sampleRate) : 48000.0;
    invSr = 1.0f / static_cast<float>(sr);

    for (int i = 0; i < kNumLines; ++i)
        delayLines[static_cast<size_t>(i)].assign(kMaxLineSamples, 0.0f);

    loopBufL.assign(kLoopBufSamples, 0.0f);
    loopBufR.assign(kLoopBufSamples, 0.0f);

    smoothSize.setTimeMs(45.0f, sr);
    smoothDecay.setTimeMs(20.0f, sr);
    smoothDamp.setTimeMs(20.0f, sr);
    smoothShimmer.setTimeMs(20.0f, sr);
    smoothMix.setTimeMs(15.0f, sr);

    reset();
}

void AbyssalReverb::reset() {
    for (int i = 0; i < kNumLines; ++i) {
        std::fill(delayLines[static_cast<size_t>(i)].begin(),
                  delayLines[static_cast<size_t>(i)].end(), 0.0f);
        writeIdx[static_cast<size_t>(i)]  = 0;
        lpfState[static_cast<size_t>(i)]  = 0.0f;
        hpfPrevIn[static_cast<size_t>(i)] = 0.0f;
        hpfState[static_cast<size_t>(i)]  = 0.0f;
        lfoPhases[static_cast<size_t>(i)] = static_cast<float>(i) / static_cast<float>(kNumLines);
    }

    std::fill(loopBufL.begin(), loopBufL.end(), 0.0f);
    std::fill(loopBufR.begin(), loopBufR.end(), 0.0f);
    loopWriteIdx = 0;
    grainPhase = 0.0f;
    shimmerFbL = 0.0f;
    shimmerFbR = 0.0f;
    shimmerLpL = 0.0f;
    shimmerLpR = 0.0f;
    smoothersSeeded = false;
}

void AbyssalReverb::processBlock(float* left, float* right, int numSamples, const ReverbParams& p) noexcept {
    constexpr int lineMask = kMaxLineSamples - 1;
    constexpr int loopMask = kLoopBufSamples - 1;

    const float targetSize    = clampf(p.size, 0.2f, 2.0f);
    const float targetDecay   = clamp01(p.decay);
    const float targetDamp    = clamp01(p.damp);
    const float targetShimmer = clamp01(p.shimmer);
    const float targetMix     = clamp01(p.mix);
    if (!smoothersSeeded) {
        smoothSize.reset(targetSize);
        smoothDecay.reset(targetDecay);
        smoothDamp.reset(targetDamp);
        smoothShimmer.reset(targetShimmer);
        smoothMix.reset(targetMix);
        smoothersSeeded = true;
    }

    const float srScale = static_cast<float>(sr / 48000.0);
    const float safePitchSt = clampf(p.loopPitchSt, -24.0f, 24.0f);
    const float pitchRatio = std::pow(2.0f, safePitchSt / 12.0f);
    const float grainLen = clampf(0.11f * static_cast<float>(sr), 512.0f, 8192.0f);
    const float grainStep = (1.0f - pitchRatio) / grainLen;
    const float hpfCoeff = clampf(1.0f - (kTwoPi * 24.0f * invSr), 0.90f, 0.999f);
    // Gentle ~8.5 kHz safety LP on shimmer feedback prevents ultrasonic +12st runaway
    const float shimmerWc = kTwoPi * 8500.0f * invSr;
    const float shimmerLpAlpha = clampf(shimmerWc / (1.0f + shimmerWc), 0.05f, 0.85f);

    float fbGain = 0.90f;

    for (int s = 0; s < numSamples; ++s) {
        const float sizeVal    = clampf(smoothSize.process(targetSize), 0.2f, 2.0f);
        const float decayVal   = clamp01(smoothDecay.process(targetDecay));
        const float dampVal    = clamp01(smoothDamp.process(targetDamp));
        const float shimmerVal = clamp01(smoothShimmer.process(targetShimmer));
        const float mixVal     = clamp01(smoothMix.process(targetMix));

        if ((s & 7) == 0)
            fbGain = lerpf(0.32f, 0.995f, std::sqrt(decayVal));

        const float inL = sanitizeState(left[s], 8.0f);
        const float inR = sanitizeState(right[s], 8.0f);
        const float dampAlpha = lerpf(0.88f, 0.08f, dampVal);

        // 1. Read all 8 modulated FDN delay taps (LUT sine LFO + bitmask wrap)
        std::array<float, kNumLines> taps {};
        for (int i = 0; i < kNumLines; ++i) {
            lfoPhases[static_cast<size_t>(i)] += kModRatesHz[static_cast<size_t>(i)] * invSr;
            if (lfoPhases[static_cast<size_t>(i)] >= 1.0f)
                lfoPhases[static_cast<size_t>(i)] -= 1.0f;

            const float mod = fastSin01(lfoPhases[static_cast<size_t>(i)]) * 11.0f * srScale;
            const float targetDelay = kBaseDelays48k[static_cast<size_t>(i)] * srScale * sizeVal + mod;
            taps[static_cast<size_t>(i)] = readLineLinear(
                delayLines[static_cast<size_t>(i)],
                writeIdx[static_cast<size_t>(i)],
                targetDelay);
        }

        // 2. Stereo output projection
        const float wetFdnL = 0.36f * (taps[0] - taps[2] + taps[4] - taps[6] + 0.35f * (taps[1] + taps[5]));
        const float wetFdnR = 0.36f * (taps[1] - taps[3] + taps[5] - taps[7] + 0.35f * (taps[0] + taps[4]));

        // 3. Stereo Dual-Head Hann-Windowed Pitch-Shifting Micro-Looper
        const float loopInL = inL * 0.45f + wetFdnL * 0.65f + shimmerFbL * 0.38f * shimmerVal;
        const float loopInR = inR * 0.45f + wetFdnR * 0.65f + shimmerFbR * 0.38f * shimmerVal;
        loopBufL[static_cast<size_t>(loopWriteIdx)] = sanitizeState(fastTanh(loopInL), 2.0f);
        loopBufR[static_cast<size_t>(loopWriteIdx)] = sanitizeState(fastTanh(loopInR), 2.0f);

        grainPhase = wrapPhase01(grainPhase + grainStep);

        float loopOutL = 0.0f, loopOutR = 0.0f;
        if (shimmerVal > 0.002f) {
            const float pA = grainPhase;
            float pB = grainPhase + 0.5f;
            if (pB >= 1.0f) pB -= 1.0f;

            const float wA = 0.5f * (1.0f - fastCos01(pA));
            const float wB = 0.5f * (1.0f - fastCos01(pB));

            const float dA = 16.0f + pA * grainLen;
            const float dB = 16.0f + pB * grainLen;

            loopOutL = readLoopLinear(loopBufL, loopWriteIdx, dA) * wA
                     + readLoopLinear(loopBufL, loopWriteIdx, dB) * wB;
            loopOutR = readLoopLinear(loopBufR, loopWriteIdx, dA) * wA
                     + readLoopLinear(loopBufR, loopWriteIdx, dB) * wB;
        }
        shimmerLpL = sanitizeState(shimmerLpL + shimmerLpAlpha * (loopOutL - shimmerLpL), 2.0f);
        shimmerLpR = sanitizeState(shimmerLpR + shimmerLpAlpha * (loopOutR - shimmerLpR), 2.0f);
        shimmerFbL = shimmerLpL;
        shimmerFbR = shimmerLpR;
        loopWriteIdx = (loopWriteIdx + 1) & loopMask;

        // 4. Orthogonal 8x8 Hadamard scattering + damping + DC cleanup + soft limiter
        hadamard8(taps);

        const float injectL = inL * 0.52f + shimmerLpL * shimmerVal * 0.65f;
        const float injectR = inR * 0.52f + shimmerLpR * shimmerVal * 0.65f;

        for (int i = 0; i < kNumLines; ++i) {
            const float inject = (i & 1) ? injectR : injectL;
            const float raw = taps[static_cast<size_t>(i)] * fbGain + inject;

            lpfState[static_cast<size_t>(i)] = sanitizeState(
                lpfState[static_cast<size_t>(i)] + dampAlpha * (raw - lpfState[static_cast<size_t>(i)]), 4.0f);
            const float lp = lpfState[static_cast<size_t>(i)];

            const float hp = lp - hpfPrevIn[static_cast<size_t>(i)] + hpfCoeff * hpfState[static_cast<size_t>(i)];
            hpfPrevIn[static_cast<size_t>(i)] = lp;
            hpfState[static_cast<size_t>(i)]  = sanitizeState(hp, 4.0f);

            const float limited = softLimit(hpfState[static_cast<size_t>(i)], 1.35f);
            delayLines[static_cast<size_t>(i)][static_cast<size_t>(writeIdx[static_cast<size_t>(i)])] = sanitizeState(limited, 1.4f);
            writeIdx[static_cast<size_t>(i)] = (writeIdx[static_cast<size_t>(i)] + 1) & lineMask;
        }

        const float tailL = softLimit(wetFdnL + shimmerLpL * shimmerVal * 0.50f, 1.45f);
        const float tailR = softLimit(wetFdnR + shimmerLpR * shimmerVal * 0.50f, 1.45f);

        left[s]  = sanitizeState(lerpf(inL, tailL, mixVal), 4.0f);
        right[s] = sanitizeState(lerpf(inR, tailR, mixVal), 4.0f);
    }
}

} // namespace monolith::dsp
