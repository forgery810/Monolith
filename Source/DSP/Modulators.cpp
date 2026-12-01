#include "Modulators.h"

#include <algorithm>
#include <cmath>

namespace monolith::dsp {

float ModulatorBank::LfoState::tick(float rateHz, int shape, float dtSec, FastRng& rng) noexcept {
    const float rate = clampf(rateHz, 0.0005f, 40.0f);
    phase += rate * dtSec;
    while (phase >= 1.0f) {
        phase -= 1.0f;
        r0 = r1;
        r1 = r2;
        r2 = r3;
        r3 = rng.nextBipolar();
        shVal = r2;
    }

    switch (shape) {
        case 0: // Sine
            return std::sin(kTwoPi * phase);
        case 1: // Triangle
            return 1.0f - 4.0f * std::abs(phase - 0.5f);
        case 2: // Ramp (down/up saw)
            return 2.0f * phase - 1.0f;
        case 3: // Smooth Random (cubic Hermite)
            return clampf(cubicHermite(r0, r1, r2, r3, phase), -1.0f, 1.0f);
        case 4: // S&H
            return shVal;
        default:
            return std::sin(kTwoPi * phase);
    }
}

void ModulatorBank::prepare(double sampleRate) {
    sr = std::max(8000.0, sampleRate);
    rng.seed(0x4D4F4453u);
    reset();
}

void ModulatorBank::reset() {
    auto initLfo = [&](LfoState& l) {
        l.phase = 0.0f;
        l.r0 = rng.nextBipolar();
        l.r1 = rng.nextBipolar();
        l.r2 = rng.nextBipolar();
        l.r3 = rng.nextBipolar();
        l.shVal = l.r2;
    };
    initLfo(lfo1);
    initLfo(lfo2);

    cx = 1.1; cy = -0.8; cz = 22.0;
    rx = 0.5; ry = 0.5;  rz = 0.5;
    prevChaosType = 0;

    turingPhase = 0.0f;
    turingReg = 0xA953u;
    turingRaw = 0.0f;
    turingSmoothed = 0.0f;

    envState = 0.0f;
    midiTarget = 0.0f;
    midiSmoothed = 0.0f;

    currentValues.fill(0.0f);
    for (auto& a : uiValues)
        a.store(0.0f, std::memory_order_relaxed);
    uiChaosX.store(0.0f, std::memory_order_relaxed);
    uiChaosY.store(0.0f, std::memory_order_relaxed);
    uiTuringBits.store(turingReg, std::memory_order_relaxed);
}

void ModulatorBank::setMidiModInputs(float aftertouch01, float modWheel01, float slide01) noexcept {
    const float combined = std::max({ clamp01(aftertouch01), clamp01(modWheel01), clamp01(slide01) });
    midiTarget = combined;
}

void ModulatorBank::process(const ModulatorParams& p, int numSamples,
                            float synthPeak, float extPeak) noexcept {
    if (numSamples <= 0)
        return;

    const float dtSec = static_cast<float>(numSamples) / static_cast<float>(sr);

    // 1 & 2. Ultra-Slow Ambient LFOs
    const float vLfo1 = lfo1.tick(p.lfo1Rate, p.lfo1Shape, dtSec, rng);
    const float vLfo2 = lfo2.tick(p.lfo2Rate, p.lfo2Shape, dtSec, rng);

    // 3. Chaos Attractor (Lorenz / Rossler RK4)
    float vChaosX = 0.0f, vChaosY = 0.0f, vChaosZ = 0.0f;
    const float speed = clampf(p.chaosSpeed, 0.01f, 6.0f);
    if (p.chaosType == 0) {
        // Lorenz: dx = 10(y-x), dy = x(28-z)-y, dz = xy - (8/3)z
        const double totalDt = static_cast<double>(dtSec) * static_cast<double>(speed) * 0.55;
        const int steps = std::max(1, static_cast<int>(std::ceil(totalDt / 0.006)));
        const double h = totalDt / static_cast<double>(steps);

        constexpr double sigma = 10.0, rho = 28.0, beta = 8.0 / 3.0;
        auto deriv = [&](double x, double y, double z, double& dx, double& dy, double& dz) noexcept {
            dx = sigma * (y - x);
            dy = x * (rho - z) - y;
            dz = x * y - beta * z;
        };

        for (int i = 0; i < steps; ++i) {
            double k1x, k1y, k1z, k2x, k2y, k2z, k3x, k3y, k3z, k4x, k4y, k4z;
            deriv(cx, cy, cz, k1x, k1y, k1z);
            deriv(cx + 0.5 * h * k1x, cy + 0.5 * h * k1y, cz + 0.5 * h * k1z, k2x, k2y, k2z);
            deriv(cx + 0.5 * h * k2x, cy + 0.5 * h * k2y, cz + 0.5 * h * k2z, k3x, k3y, k3z);
            deriv(cx + h * k3x, cy + h * k3y, cz + h * k3z, k4x, k4y, k4z);
            cx += (h / 6.0) * (k1x + 2.0 * k2x + 2.0 * k3x + k4x);
            cy += (h / 6.0) * (k1y + 2.0 * k2y + 2.0 * k3y + k4y);
            cz += (h / 6.0) * (k1z + 2.0 * k2z + 2.0 * k3z + k4z);
        }

        if (!std::isfinite(cx) || !std::isfinite(cy) || !std::isfinite(cz) || std::abs(cx) > 80.0) {
            cx = 1.1; cy = -0.8; cz = 22.0;
        }
        vChaosX = clampf(static_cast<float>(cx / 19.0), -1.0f, 1.0f);
        vChaosY = clampf(static_cast<float>(cy / 24.0), -1.0f, 1.0f);
        vChaosZ = clampf(static_cast<float>((cz - 25.0) / 20.0), -1.0f, 1.0f);
    } else {
        // Rossler: dx = -y - z, dy = x + 0.2y, dz = 0.2 + z(x - 5.7)
        const double totalDt = static_cast<double>(dtSec) * static_cast<double>(speed) * 1.45;
        const int steps = std::max(1, static_cast<int>(std::ceil(totalDt / 0.012)));
        const double h = totalDt / static_cast<double>(steps);

        constexpr double a = 0.2, b = 0.2, c = 5.7;
        auto deriv = [&](double x, double y, double z, double& dx, double& dy, double& dz) noexcept {
            dx = -y - z;
            dy = x + a * y;
            dz = b + z * (x - c);
        };

        for (int i = 0; i < steps; ++i) {
            double k1x, k1y, k1z, k2x, k2y, k2z, k3x, k3y, k3z, k4x, k4y, k4z;
            deriv(rx, ry, rz, k1x, k1y, k1z);
            deriv(rx + 0.5 * h * k1x, ry + 0.5 * h * k1y, rz + 0.5 * h * k1z, k2x, k2y, k2z);
            deriv(rx + 0.5 * h * k2x, ry + 0.5 * h * k2y, rz + 0.5 * h * k2z, k3x, k3y, k3z);
            deriv(rx + h * k3x, ry + h * k3y, rz + h * k3z, k4x, k4y, k4z);
            rx += (h / 6.0) * (k1x + 2.0 * k2x + 2.0 * k3x + k4x);
            ry += (h / 6.0) * (k1y + 2.0 * k2y + 2.0 * k3y + k4y);
            rz += (h / 6.0) * (k1z + 2.0 * k2z + 2.0 * k3z + k4z);
        }

        if (!std::isfinite(rx) || !std::isfinite(ry) || !std::isfinite(rz) || std::abs(rx) > 60.0) {
            rx = 0.5; ry = 0.5; rz = 0.5;
        }
        vChaosX = clampf(static_cast<float>(rx / 11.5), -1.0f, 1.0f);
        vChaosY = clampf(static_cast<float>(ry / 11.5), -1.0f, 1.0f);
        vChaosZ = clampf(static_cast<float>((rz - 6.0) / 14.0), -1.0f, 1.0f);
    }

    // 4. Turing-Style 16-Bit Shift Register
    turingPhase += clampf(p.turingRate, 0.02f, 40.0f) * dtSec;
    while (turingPhase >= 1.0f) {
        turingPhase -= 1.0f;
        uint16_t bit = turingReg & 1u;
        const float probChange = (1.0f - clamp01(p.turingLock)) * 0.5f;
        if (rng.nextFloat() < probChange)
            bit ^= 1u;
        turingReg = static_cast<uint16_t>((turingReg >> 1) | (bit << 15));
        if (turingReg == 0)
            turingReg = 0x8001u;
        // Convert top 8 bits into bipolar [-1, +1] voltage
        const uint32_t byteVal = (turingReg >> 8) & 0xFFu;
        turingRaw = (static_cast<float>(byteVal) / 127.5f) - 1.0f;
    }

    const float slewMs = lerpf(1.0f, 260.0f, clamp01(p.turingSlew) * clamp01(p.turingSlew));
    const float slewAlpha = 1.0f - std::exp(-dtSec / (0.001f * slewMs));
    turingSmoothed += slewAlpha * (turingRaw - turingSmoothed);

    // 5. Stereo Envelope Follower
    const float peakIn = clamp01(p.envSource == 1 ? extPeak : synthPeak);
    const float envTime = peakIn > envState ? std::max(0.001f, p.envAttack) : std::max(0.01f, p.envRelease);
    const float envAlpha = 1.0f - std::exp(-dtSec / envTime);
    envState += envAlpha * (peakIn - envState);

    // 6. MIDI MPE / Aftertouch
    const float midiAlpha = 1.0f - std::exp(-dtSec / 0.015f);
    midiSmoothed += midiAlpha * (midiTarget - midiSmoothed);

    currentValues[static_cast<size_t>(ModSource::Lfo1)]          = vLfo1;
    currentValues[static_cast<size_t>(ModSource::Lfo2)]          = vLfo2;
    currentValues[static_cast<size_t>(ModSource::ChaosX)]        = vChaosX;
    currentValues[static_cast<size_t>(ModSource::ChaosY)]        = vChaosY;
    currentValues[static_cast<size_t>(ModSource::ChaosZ)]        = vChaosZ;
    currentValues[static_cast<size_t>(ModSource::Turing)]        = clampf(turingSmoothed, -1.0f, 1.0f);
    currentValues[static_cast<size_t>(ModSource::EnvFollower)]   = clamp01(envState);
    currentValues[static_cast<size_t>(ModSource::MpeAftertouch)] = clamp01(midiSmoothed);

    // Update atomic telemetry
    for (size_t i = 0; i < currentValues.size(); ++i)
        uiValues[i].store(currentValues[i], std::memory_order_relaxed);
    uiChaosX.store(vChaosX, std::memory_order_relaxed);
    uiChaosY.store(vChaosY, std::memory_order_relaxed);
    uiTuringBits.store(turingReg, std::memory_order_relaxed);
}

} // namespace monolith::dsp
