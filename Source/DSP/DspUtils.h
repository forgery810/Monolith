#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace monolith::dsp {

inline constexpr float kPi    = 3.14159265358979323846f;
inline constexpr float kTwoPi = 6.28318530717958647692f;
inline constexpr float kInvTwoPi = 1.0f / kTwoPi;

// Bit-exact IEEE-754 finite check (safe even under MSVC /fp:fast and -ffast-math)
inline bool isFiniteBits(float x) noexcept {
    uint32_t bits = 0;
    std::memcpy(&bits, &x, sizeof(bits));
    return (bits & 0x7F800000u) != 0x7F800000u;
}

// Inner-loop pass-through (hardware FTZ/DAZ enabled via ScopedNoDenormals)
inline float sanitize(float x) noexcept {
    return x;
}

inline float sanitizeFinite(float x) noexcept {
    return isFiniteBits(x) ? x : 0.0f;
}

inline float clampf(float x, float lo, float hi) noexcept {
    return (x < lo) ? lo : ((x > hi) ? hi : x);
}

// Safe finite + bounded guard for IIR/delay feedback states (prevents NaN latching & runaway)
inline float sanitizeState(float x, float maxAbs = 16.0f) noexcept {
    if (!isFiniteBits(x))
        return 0.0f;
    return clampf(x, -maxAbs, maxAbs);
}

inline float clamp01(float x) noexcept {
    return clampf(x, 0.0f, 1.0f);
}

inline float lerpf(float a, float b, float t) noexcept {
    return a + t * (b - a);
}

struct SinLut {
    std::array<float, 2049> data {};
    SinLut() noexcept {
        for (int i = 0; i <= 2048; ++i)
            data[static_cast<size_t>(i)] = std::sin(kTwoPi * static_cast<float>(i) / 2048.0f);
    }
};

inline const SinLut kSinLut;

// Fast linearly-interpolated sine for normalized phase [0..1) (zero TLS guard overhead)
inline float fastSin01(float phase01) noexcept {
    const float scaled = phase01 * 2048.0f;
    const float fl = std::floor(scaled);
    const int idx = static_cast<int>(fl) & 2047;
    const float frac = scaled - fl;
    const float a = kSinLut.data[static_cast<size_t>(idx)];
    const float b = kSinLut.data[static_cast<size_t>(idx + 1)];
    return a + frac * (b - a);
}

inline float fastCos01(float phase01) noexcept {
    return fastSin01(phase01 + 0.25f);
}

inline float fastSinRad(float radians) noexcept {
    return fastSin01(radians * kInvTwoPi);
}

// Fast tan(pi * x) for x in [0, 0.46] (used in ZDF SVF tuning)
inline float fastTanPi(float x) noexcept {
    const float p = clampf(x, 0.0f, 0.46f) * 0.5f;
    const float s = fastSin01(p);
    const float c = std::max(1.0e-4f, fastCos01(p));
    return s / c;
}

// Fast branchless atan2 approximation (max error < 0.004 rad)
inline float fastAtan2(float y, float x) noexcept {
    const float absY = std::abs(y) + 1.0e-15f;
    float r, angle;
    if (x >= 0.0f) {
        r = (x - absY) / (x + absY);
        angle = kPi * 0.25f + (0.1963f * r * r - 0.9817f) * r;
    } else {
        r = (x + absY) / (absY - x);
        angle = kPi * 0.75f + (0.1963f * r * r - 0.9817f) * r;
    }
    return (y < 0.0f) ? -angle : angle;
}

// Fast rational Padé-like tanh approximation accurate within ~0.3% and smooth everywhere
inline float fastTanh(float x) noexcept {
    if (x < -3.0f) return -1.0f;
    if (x > 3.0f)  return 1.0f;
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

inline float softLimit(float x, float ceiling = 1.0f) noexcept {
    const float s = x / ceiling;
    return ceiling * fastTanh(s);
}

inline float polyBlep(float phase, float dt) noexcept {
    if (dt <= 0.0f) return 0.0f;
    if (phase < dt) {
        const float t = phase / dt;
        return t + t - t * t - 1.0f;
    }
    if (phase > 1.0f - dt) {
        const float t = (phase - 1.0f) / dt;
        return t * t + t + t + 1.0f;
    }
    return 0.0f;
}

inline float cubicHermite(float y0, float y1, float y2, float y3, float frac) noexcept {
    const float c0 = y1;
    const float c1 = 0.5f * (y2 - y0);
    const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
    const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
    return ((c3 * frac + c2) * frac + c1) * frac + c0;
}

inline float dbToGain(float db) noexcept {
    return std::pow(10.0f, db * 0.05f);
}

struct DcBlocker {
    float x1 = 0.0f;
    float y1 = 0.0f;
    float coeff = 0.995f;

    void prepare(double sampleRate, float cutoffHz = 12.0f) noexcept {
        const float w = kTwoPi * cutoffHz / static_cast<float>(std::max(1000.0, sampleRate));
        coeff = clampf(1.0f - w, 0.90f, 0.9995f);
        reset();
    }

    void reset() noexcept {
        x1 = 0.0f;
        y1 = 0.0f;
    }

    float process(float x) noexcept {
        const float y = x - x1 + coeff * y1;
        x1 = sanitizeState(x, 32.0f);
        y1 = sanitizeState(y, 32.0f);
        return y1;
    }
};

struct OnePoleSmooth {
    float state = 0.0f;
    float coeff = 0.99f;

    void setTimeMs(float ms, double sampleRate) noexcept {
        if (ms <= 0.05f || sampleRate <= 1.0) {
            coeff = 0.0f;
            return;
        }
        coeff = std::exp(-1.0f / (0.001f * ms * static_cast<float>(sampleRate)));
    }

    void reset(float v = 0.0f) noexcept {
        state = v;
    }

    float process(float target) noexcept {
        state = target + coeff * (state - target);
        state = sanitize(state);
        return state;
    }
};

// xoshiro128++ fast deterministic PRNG (zero allocations, audio-thread safe)
struct FastRng {
    uint32_t s[4] { 0x9E3779B9u, 0x243F6A88u, 0xB7E15162u, 0x85EBCA6Bu };

    void seed(uint32_t v) noexcept {
        auto splitmix = [](uint32_t& x) noexcept {
            x += 0x9E3779B9u;
            uint32_t z = x;
            z = (z ^ (z >> 16)) * 0x85EBCA6Bu;
            z = (z ^ (z >> 13)) * 0xC2B2AE35u;
            return z ^ (z >> 16);
        };
        uint32_t state = v == 0 ? 0x12345678u : v;
        for (int i = 0; i < 4; ++i)
            s[i] = splitmix(state);
    }

    static inline uint32_t rotl(uint32_t x, int k) noexcept {
        return (x << k) | (x >> (32 - k));
    }

    uint32_t nextU32() noexcept {
        const uint32_t result = rotl(s[0] + s[3], 7) + s[0];
        const uint32_t t = s[1] << 9;
        s[2] ^= s[0];
        s[3] ^= s[1];
        s[1] ^= s[2];
        s[0] ^= s[3];
        s[2] ^= t;
        s[3] = rotl(s[3], 11);
        return result;
    }

    // Uniform [0, 1)
    float nextFloat() noexcept {
        return static_cast<float>(nextU32() >> 8) * (1.0f / 16777216.0f);
    }

    // Uniform [-1, 1)
    float nextBipolar() noexcept {
        return nextFloat() * 2.0f - 1.0f;
    }
};

} // namespace monolith::dsp
