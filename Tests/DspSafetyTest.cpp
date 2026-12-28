// DspSafetyTest.cpp - Adversarial Hearing/Speaker Safety, Level-Spike, Glitch & Knob-Combo Test Suite.
//
// Verifies:
//   1. Bit-exact IEEE-754 finite & math primitive guards (immune to /fp:fast and -ffast-math)
//   2. Per-stage DSP NaN / +-Inf / huge-spike recovery across 44.1, 48, 96, and 192 kHz
//      (All 18 SoundEngines, DualFilterMatrix, TapeDegradation, SpectralEngine, AbyssalReverb, Modulators)
//   3. SafetyLimiter: exact latency across 44.1/48/96/192 kHz, unity transparency,
//      zero-overshoot -1.0 dBFS peak ceiling, stereo linking (4:1), sustained DC rejection,
//      sustained RMS thermal guard, and clean zero-residual reset()
//   4. Extensive knob-combo level-spike & glitch/click detector (200+ randomized/adversarial combos,
//      all 7 factory presets, per-knob transition click tests across Tape, Master/Input gain,
//      Filter types/topologies/cutoffs, Algos 0..17, Morph modes, Bypass toggles, FX reordering,
//      Spectral freeze/mix, Reverb size/pitch/decay, and Scene I->IV morphing)
//   5. Full MonolithAudioProcessor torture across 44.1/48/96/192 kHz & odd block sizes,
//      pre-poisoned NaN/Inf buffers, corrupt APVTS parameter & XML state injection,
//      and instant triggerPanic() silence.

#include <JuceHeader.h>
#include "../Source/PluginProcessor.h"
#include "../Source/Parameters.h"
#include "../Source/DSP/DspUtils.h"
#include "../Source/DSP/MicrotonalTuning.h"
#include "../Source/DSP/EngineAlgorithms.h"
#include "../Source/DSP/DualMorphVoice.h"
#include "../Source/DSP/PolyDroneSynth.h"
#include "../Source/DSP/SpectralEngine.h"
#include "../Source/DSP/TapeDegradation.h"
#include "../Source/DSP/DualFilterMatrix.h"
#include "../Source/DSP/AbyssalReverb.h"
#include "../Source/DSP/SafetyLimiter.h"
#include "../Source/DSP/Modulators.h"
#include "../Source/DSP/ModulationMatrix.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

using namespace monolith;
using namespace monolith::dsp;

namespace {

int gFailures = 0;

#define CHECK(cond, msg, ...)                                                     \
    do {                                                                          \
        if (!(cond)) {                                                            \
            std::fprintf(stderr, "FAIL [%s:%d]: " msg "\n", __FILE__, __LINE__,   \
                         ##__VA_ARGS__);                                          \
            ++gFailures;                                                          \
        }                                                                         \
    } while (0)

inline float makeFloatBits(uint32_t bits) noexcept {
    float f = 0.0f;
    std::memcpy(&f, &bits, sizeof(f));
    return f;
}

inline double makeDoubleBits(uint64_t bits) noexcept {
    double d = 0.0;
    std::memcpy(&d, &bits, sizeof(d));
    return d;
}

inline bool isFiniteIeee(float x) noexcept {
    uint32_t bits = 0;
    std::memcpy(&bits, &x, sizeof(bits));
    return (bits & 0x7F800000u) != 0x7F800000u;
}

inline void setParamNat(MonolithAudioProcessor& proc, const char* id, float naturalVal) {
    if (auto* p = proc.getApvts().getParameter(id))
        p->setValueNotifyingHost(p->convertTo0to1(naturalVal));
}

inline void setParamNorm(MonolithAudioProcessor& proc, const char* id, float norm01) {
    if (auto* p = proc.getApvts().getParameter(id))
        p->setValueNotifyingHost(clamp01(norm01));
}

// ============================================================================
// 1. Bit-Exact IEEE-754 Finite & Math Primitive Guards
// ============================================================================
void testBitExactPrimitives() {
    const float qNan  = makeFloatBits(0x7FC00000u);
    const float sNan  = makeFloatBits(0x7FA00001u);
    const float nNan  = makeFloatBits(0xFFC00000u);
    const float pInf  = makeFloatBits(0x7F800000u);
    const float nInf  = makeFloatBits(0xFF800000u);
    const float subn  = makeFloatBits(0x00000001u);

    CHECK(!isFiniteBits(qNan), "qNaN must be non-finite");
    CHECK(!isFiniteBits(sNan), "sNaN must be non-finite");
    CHECK(!isFiniteBits(nNan), "-qNaN must be non-finite");
    CHECK(!isFiniteBits(pInf), "+Inf must be non-finite");
    CHECK(!isFiniteBits(nInf), "-Inf must be non-finite");
    CHECK(isFiniteBits(0.0f) && isFiniteBits(-0.0f) && isFiniteBits(1.0f) && isFiniteBits(subn),
          "normal and subnormal floats must be finite");

    CHECK(sanitizeFinite(qNan) == 0.0f && sanitizeFinite(sNan) == 0.0f &&
          sanitizeFinite(pInf) == 0.0f && sanitizeFinite(nInf) == 0.0f,
          "sanitizeFinite must zero non-finite inputs");

    CHECK(sanitizeState(qNan, 8.0f) == 0.0f && sanitizeState(pInf, 8.0f) == 0.0f &&
          sanitizeState(nInf, 8.0f) == 0.0f && sanitizeState(1000.0f, 8.0f) == 8.0f &&
          sanitizeState(-1000.0f, 8.0f) == -8.0f,
          "sanitizeState must clamp and sanitize");

    // clampf / clamp01 must never pass NaN through
    CHECK(isFiniteBits(clampf(qNan, 0.0f, 1.0f)) && clampf(qNan, 0.0f, 1.0f) == 0.0f,
          "clampf(qNaN, 0, 1) must be finite (got %g)", clampf(qNan, 0.0f, 1.0f));
    CHECK(isFiniteBits(clampf(sNan, -1.0f, 1.0f)), "clampf(sNaN) must be finite");
    CHECK(isFiniteBits(clamp01(qNan)) && clamp01(qNan) == 0.0f, "clamp01(qNaN) must be 0");
    CHECK(clamp01(pInf) == 1.0f && clamp01(nInf) == 0.0f, "clamp01(+-Inf) must clamp");

    // fastTanh / softLimit must never return NaN
    CHECK(isFiniteBits(fastTanh(qNan)) && fastTanh(qNan) == 0.0f,
          "fastTanh(qNaN) must return 0 (got %g)", fastTanh(qNan));
    CHECK(isFiniteBits(fastTanh(sNan)) && fastTanh(pInf) == 1.0f && fastTanh(nInf) == -1.0f,
          "fastTanh(sNaN/+-Inf) failed");
    CHECK(isFiniteBits(softLimit(qNan, 1.0f)) && softLimit(qNan, 1.0f) == 0.0f,
          "softLimit(qNaN) must return 0");
    CHECK(isFiniteBits(softLimit(pInf, 1.0f)) && isFiniteBits(softLimit(nInf, 1.0f)),
          "softLimit(+-Inf) must be finite");

    const double dNan = makeDoubleBits(0x7FF8000000000000ULL);
    const double dInf = makeDoubleBits(0x7FF0000000000000ULL);
    CHECK(!isFiniteDouble(dNan) && !isFiniteDouble(dInf) && isFiniteDouble(48000.0),
          "isFiniteDouble must inspect IEEE-754 exponent bits");

    // wrapPhase01 regression: tiny negative (-1e-9f), NaN, +-Inf, and 1e30f must stay in [0, 1)
    const float tinyNeg = -1.0e-9f;
    const float wrappedTiny = wrapPhase01(tinyNeg);
    CHECK(isFiniteBits(wrappedTiny) && wrappedTiny >= 0.0f && wrappedTiny < 1.0f,
          "wrapPhase01(-1e-9f) out of [0, 1): %.9g", wrappedTiny);
    CHECK(wrapPhase01(qNan) == 0.0f && wrapPhase01(pInf) == 0.0f && wrapPhase01(nInf) == 0.0f,
          "wrapPhase01 non-finite must return 0");
    const float wrappedHuge = wrapPhase01(1.0e30f);
    CHECK(isFiniteBits(wrappedHuge) && wrappedHuge >= 0.0f && wrappedHuge < 1.0f,
          "wrapPhase01(1e30f) out of [0, 1): %.9g", wrappedHuge);

    // fastSin01 / fastCos01 / fastTanPi / fastAtan2 / dbToGain on adversarial inputs
    const float badPhases[] = { qNan, sNan, pInf, nInf, -1.0e-9f, -1.0e-20f, 1.0f, -1.0f, 1.0e30f, -1.0e30f };
    for (float bp : badPhases) {
        const float s = fastSin01(bp);
        const float c = fastCos01(bp);
        const float t = fastTanPi(bp);
        CHECK(isFiniteBits(s) && std::fabs(s) <= 1.001f, "fastSin01(%g) bad: %g", bp, s);
        CHECK(isFiniteBits(c) && std::fabs(c) <= 1.001f, "fastCos01(%g) bad: %g", bp, c);
        CHECK(isFiniteBits(t), "fastTanPi(%g) bad: %g", bp, t);
    }
    CHECK(isFiniteBits(fastAtan2(qNan, 1.0f)) && isFiniteBits(fastAtan2(1.0f, qNan)) &&
          isFiniteBits(fastAtan2(pInf, nInf)) && isFiniteBits(fastAtan2(0.0f, 0.0f)),
          "fastAtan2 must stay finite on NaN/Inf/0");
    CHECK(isFiniteBits(dbToGain(qNan)) && isFiniteBits(dbToGain(pInf)) &&
          isFiniteBits(dbToGain(nInf)) && isFiniteBits(dbToGain(1000.0f)),
          "dbToGain must stay finite on NaN/Inf/extreme dB");

    // OnePoleSmooth must NOT latch NaN/Inf forever
    {
        OnePoleSmooth sm;
        sm.setTimeMs(10.0f, 48000.0);
        sm.reset(0.5f);
        const float y1 = sm.process(qNan);
        const float y2 = sm.process(pInf);
        const float y3 = sm.process(0.5f);
        CHECK(isFiniteBits(y1) && isFiniteBits(y2) && isFiniteBits(y3),
              "OnePoleSmooth latched non-finite: y1=%g y2=%g y3=%g", y1, y2, y3);
    }

    // DcBlocker NaN/Inf/spike recovery & DC rejection
    {
        DcBlocker dc;
        dc.prepare(48000.0, 10.0f);
        for (int i = 0; i < 4096; ++i) {
            float x = 1.0f;
            if (i == 50) x = qNan;
            if (i == 100) x = pInf;
            if (i == 150) x = -1000.0f;
            const float y = dc.process(x);
            CHECK(isFiniteBits(y) && std::fabs(y) <= 32.01f, "DcBlocker unstable at %d: %g", i, y);
        }
    }

    std::printf("[SAFETY] 1. Bit-exact IEEE-754 & math primitive guards OK\n");
}

// ============================================================================
// 2. Per-Stage Adversarial NaN/Inf/Spike Recovery Across 44.1/48/96/192 kHz
// ============================================================================
void testPerStageMultiRateAdversarial() {
    const float qNan = makeFloatBits(0x7FC00000u);
    const float pInf = makeFloatBits(0x7F800000u);
    const float nInf = makeFloatBits(0xFF800000u);
    const double rates[] = { 44100.0, 48000.0, 96000.0, 192000.0 };

    // 2a. All 18 SoundEngine algorithms across all 4 sample rates with mid-stream NaN/Inf/huge spikes
    for (double sr : rates) {
        SoundEngine eng;
        eng.prepare(sr, 7);
        for (int algo = 0; algo < kNumEngineAlgos; ++algo) {
            eng.reset();
            eng.triggerNote(static_cast<uint32_t>(algo + 11));
            for (int i = 0; i < 1024; ++i) {
                EngineParams ep;
                ep.algo = algo;
                ep.freqHz = 55.0f + 1200.0f * (0.5f + 0.5f * std::sin(static_cast<float>(i) * 0.05f));
                ep.tone = 0.5f + 0.5f * std::sin(static_cast<float>(i) * 0.09f);
                ep.texture = 0.5f + 0.5f * std::cos(static_cast<float>(i) * 0.07f);
                ep.extInL = 0.5f * std::sin(static_cast<float>(i) * 0.04f);
                ep.extInR = 0.5f * std::cos(static_cast<float>(i) * 0.04f);

                if (i == 200) { ep.extInL = qNan; ep.extInR = pInf; ep.tone = qNan; }
                if (i == 350) { ep.extInL = nInf; ep.extInR = 1000.0f; ep.freqHz = pInf; ep.texture = nInf; }
                if (i == 500) { ep.freqHz = -500.0f; ep.extInL = -1000.0f; ep.extInR = 1.0e9f; }

                if ((i & 63) == 0)
                    eng.prepareBlock(ep);

                float outL = 0.0f, outR = 0.0f;
                eng.processSample(ep, outL, outR);
                CHECK(isFiniteIeee(outL) && isFiniteIeee(outR) &&
                      std::fabs(outL) <= 32.1f && std::fabs(outR) <= 32.1f,
                      "SoundEngine algo=%d sr=%.0f unstable at %d: L=%g R=%g",
                      algo, sr, i, outL, outR);
            }
        }
    }

    // 2b. DualFilterMatrix across 44.1/48/96/192 kHz, all 3 topologies x 5 types, max res + sweeps + NaN/Inf/spikes
    for (double sr : rates) {
        DualFilterMatrix df;
        df.prepare(sr);
        constexpr int kN = 128;
        std::array<float, kN> l {}, r {};

        for (int topo = 0; topo < 3; ++topo) {
            for (int ftype = 0; ftype < 5; ++ftype) {
                df.reset();
                for (int blk = 0; blk < 24; ++blk) {
                    for (int i = 0; i < kN; ++i) {
                        const float ph = static_cast<float>(blk * kN + i) * 0.09f;
                        l[static_cast<size_t>(i)] = 1.5f * std::sin(ph);
                        r[static_cast<size_t>(i)] = 1.5f * std::cos(ph * 1.13f);
                    }
                    FilterMatrixParams fp;
                    fp.topology = topo;
                    fp.flt1Type = ftype;
                    fp.flt2Type = (ftype + 2) % 5;
                    fp.flt1Cutoff = (blk & 1) ? 19500.0f : 25.0f;
                    fp.flt2Cutoff = (blk & 1) ? 35.0f : 18000.0f;
                    fp.flt1Res = 0.98f;
                    fp.flt2Res = 0.98f;
                    fp.drive = 1.0f;

                    if (blk == 4) { l[7] = qNan; r[9] = pInf; fp.flt1Cutoff = qNan; fp.flt1Res = pInf; }
                    if (blk == 8) { l[3] = nInf; r[4] = 1000.0f; fp.flt2Cutoff = nInf; fp.drive = qNan; }
                    if (blk == 12) { l[0] = -1.0e8f; r[1] = 1.0e8f; }

                    df.processBlock(l.data(), r.data(), kN, fp);
                    for (int i = 0; i < kN; ++i) {
                        CHECK(isFiniteIeee(l[static_cast<size_t>(i)]) && isFiniteIeee(r[static_cast<size_t>(i)]) &&
                              std::fabs(l[static_cast<size_t>(i)]) <= 8.5f && std::fabs(r[static_cast<size_t>(i)]) <= 8.5f,
                              "DualFilterMatrix unstable sr=%.0f topo=%d type=%d blk=%d[%d]: L=%g R=%g",
                              sr, topo, ftype, blk, i, l[static_cast<size_t>(i)], r[static_cast<size_t>(i)]);
                    }
                }

                // Silent DC-offset check at max drive & max res
                df.reset();
                l.fill(0.0f);
                r.fill(0.0f);
                FilterMatrixParams fpSil { topo, ftype, 800.0f, 0.98f, ftype, 400.0f, 0.98f, 1.0f };
                float silentMax = 0.0f;
                for (int blk = 0; blk < 8; ++blk) {
                    l.fill(0.0f);
                    r.fill(0.0f);
                    df.processBlock(l.data(), r.data(), kN, fpSil);
                    for (int i = 0; i < kN; ++i)
                        silentMax = std::max({ silentMax, std::fabs(l[static_cast<size_t>(i)]), std::fabs(r[static_cast<size_t>(i)]) });
                }
                CHECK(silentMax < 1.0e-5f,
                      "DualFilterMatrix silent DC offset sr=%.0f topo=%d type=%d: %g", sr, topo, ftype, silentMax);
            }
        }
    }

    // 2c. TapeDegradation, SpectralEngine, AbyssalReverb across all 4 sample rates
    for (double sr : rates) {
        constexpr int kN = 256;
        std::array<float, kN> l {}, r {};

        // TapeDegradation
        {
            TapeDegradation tape;
            tape.prepare(sr);
            for (int blk = 0; blk < 20; ++blk) {
                for (int i = 0; i < kN; ++i) {
                    l[static_cast<size_t>(i)] = 1.2f * std::sin(static_cast<float>(blk * kN + i) * 0.05f);
                    r[static_cast<size_t>(i)] = 1.2f * std::cos(static_cast<float>(blk * kN + i) * 0.06f);
                }
                TapeParams tp { 1.0f, 1.0f, 1.0f, 1.0f };
                if (blk == 3) { l[5] = qNan; r[6] = pInf; tp.wow = qNan; tp.sat = pInf; }
                if (blk == 7) { l[2] = nInf; r[3] = 1.0e9f; tp.wear = nInf; tp.decimate = qNan; }
                tape.processBlock(l.data(), r.data(), kN, tp);
                float blkPeak = 0.0f;
                for (int i = 0; i < kN; ++i) {
                    CHECK(isFiniteIeee(l[static_cast<size_t>(i)]) && isFiniteIeee(r[static_cast<size_t>(i)]) &&
                          std::fabs(l[static_cast<size_t>(i)]) <= 8.1f && std::fabs(r[static_cast<size_t>(i)]) <= 8.1f,
                          "TapeDegradation unstable sr=%.0f blk=%d[%d]: L=%g R=%g",
                          sr, blk, i, l[static_cast<size_t>(i)], r[static_cast<size_t>(i)]);
                    blkPeak = std::max({ blkPeak, std::fabs(l[static_cast<size_t>(i)]), std::fabs(r[static_cast<size_t>(i)]) });
                }
                if (blk == 19)
                    CHECK(blkPeak > 0.05f, "TapeDegradation failed to recover post-NaN @ sr=%.0f: peak=%g", sr, blkPeak);
            }
        }

        // SpectralEngine
        {
            SpectralEngine spec;
            spec.prepare(sr);
            for (int blk = 0; blk < 24; ++blk) {
                for (int i = 0; i < kN; ++i) {
                    l[static_cast<size_t>(i)] = 1.2f * std::sin(static_cast<float>(blk * kN + i) * 0.04f);
                    r[static_cast<size_t>(i)] = 1.2f * std::cos(static_cast<float>(blk * kN + i) * 0.05f);
                }
                SpectralParams sp { true, blk >= 14 && blk <= 18, 1.0f, 12.0f, 1.0f, 1.0f };
                if (blk == 4) { l[10] = qNan; r[11] = pInf; sp.smear = qNan; sp.shiftSt = pInf; }
                if (blk == 9) { l[1] = nInf; r[2] = 1.0e9f; sp.tilt = qNan; sp.mix = nInf; }
                spec.processBlock(l.data(), r.data(), kN, sp, nullptr);
                for (int i = 0; i < kN; ++i) {
                    CHECK(isFiniteIeee(l[static_cast<size_t>(i)]) && isFiniteIeee(r[static_cast<size_t>(i)]) &&
                          std::fabs(l[static_cast<size_t>(i)]) <= 8.5f && std::fabs(r[static_cast<size_t>(i)]) <= 8.5f,
                          "SpectralEngine unstable sr=%.0f blk=%d[%d]: L=%g R=%g",
                          sr, blk, i, l[static_cast<size_t>(i)], r[static_cast<size_t>(i)]);
                }
            }
        }

        // AbyssalReverb (max size=2.0, decay=1.0, damp=0.0, shimmer=1.0, +12st & -12st)
        {
            AbyssalReverb rev;
            rev.prepare(sr);
            for (float pitchSt : { -12.0f, 12.0f }) {
                rev.reset();
                for (int blk = 0; blk < 48; ++blk) {
                    for (int i = 0; i < kN; ++i) {
                        l[static_cast<size_t>(i)] = (blk < 20) ? 2.0f * std::sin(static_cast<float>(blk * kN + i) * 0.07f) : 0.0f;
                        r[static_cast<size_t>(i)] = (blk < 20) ? 2.0f * std::cos(static_cast<float>(blk * kN + i) * 0.09f) : 0.0f;
                    }
                    ReverbParams rp { 2.0f, 1.0f, 0.0f, 1.0f, pitchSt, 1.0f };
                    if (blk == 5) { l[3] = qNan; r[4] = pInf; rp.size = qNan; rp.decay = pInf; }
                    if (blk == 10) { l[7] = nInf; r[8] = 1.0e9f; rp.shimmer = nInf; rp.loopPitchSt = qNan; }
                    rev.processBlock(l.data(), r.data(), kN, rp);
                    for (int i = 0; i < kN; ++i) {
                        CHECK(isFiniteIeee(l[static_cast<size_t>(i)]) && isFiniteIeee(r[static_cast<size_t>(i)]) &&
                              std::fabs(l[static_cast<size_t>(i)]) <= 8.1f && std::fabs(r[static_cast<size_t>(i)]) <= 8.1f,
                              "AbyssalReverb unstable sr=%.0f pitch=%.0f blk=%d[%d]: L=%g R=%g",
                              sr, pitchSt, blk, i, l[static_cast<size_t>(i)], r[static_cast<size_t>(i)]);
                    }
                }
            }
        }

        // ModulatorBank + ModulationMatrix under NaN/Inf injection
        {
            ModulatorBank mods;
            mods.prepare(sr);
            ModulationMatrix mat;
            mat.addOrUpdateRoute(ModSource::Lfo1, ModTarget::Flt1Cutoff, qNan);
            mat.addOrUpdateRoute(ModSource::ChaosX, ModTarget::MorphX, pInf);
            mat.addOrUpdateRoute(ModSource::Turing, ModTarget::RevDecay, nInf);
            for (int b = 0; b < 40; ++b) {
                ModulatorParams mp;
                mp.chaosType = b & 1;
                if (b == 5) {
                    mp.lfo1Rate = qNan;
                    mp.lfo2Rate = pInf;
                    mp.chaosSpeed = qNan;
                    mp.turingRate = pInf;
                    mp.turingLock = qNan;
                    mp.turingSlew = nInf;
                    mp.envAttack = qNan;
                    mp.envRelease = -5.0f;
                    mods.setMidiModInputs(qNan, pInf, nInf);
                    mods.process(mp, 256, qNan, pInf);
                } else {
                    mods.setMidiModInputs(0.5f, 0.3f, 0.2f);
                    mods.process(mp, 256, 0.7f, 0.4f);
                }
                mat.evaluateBlock(mods);
                for (int s = 0; s < static_cast<int>(ModSource::Count); ++s) {
                    const float v = mods.getValue(static_cast<ModSource>(s));
                    CHECK(isFiniteIeee(v) && std::fabs(v) <= 1.01f,
                          "ModulatorBank src=%d sr=%.0f non-finite: %g", s, sr, v);
                }
                for (int t = 0; t < static_cast<int>(ModTarget::Count); ++t) {
                    const float off = mat.getTargetOffset(static_cast<ModTarget>(t));
                    CHECK(isFiniteIeee(off) && std::fabs(off) <= 1.01f,
                          "ModulationMatrix tgt=%d sr=%.0f non-finite: %g", t, sr, off);
                }
            }
        }
    }

    std::printf("[SAFETY] 2. Per-stage multi-rate (44.1/48/96/192 kHz) NaN/Inf/spike recovery OK\n");
}

// ============================================================================
// 3. SafetyLimiter Full Parity Verification
// ============================================================================
void testSafetyLimiterFull() {
    const float qNan = makeFloatBits(0x7FC00000u);
    const float pInf = makeFloatBits(0x7F800000u);
    const float nInf = makeFloatBits(0xFF800000u);
    constexpr float kMaxAllowed = SafetyLimiter::kCeiling + 1.0e-4f; // -1.0 dBFS (~0.89135)

    // 3a. Exact latency impulse alignment across 44.1 / 48 / 96 / 192 kHz
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 }) {
        SafetyLimiter lim;
        lim.prepare(sr);
        const int lat = lim.getLatencySamples();
        const int expectedLat = std::max(8, std::min(SafetyLimiter::kBufSize - 8,
            static_cast<int>(std::round(sr * 0.0015))));
        CHECK(lat == expectedLat, "SafetyLimiter latency mismatch sr=%.0f: got %d expected %d", sr, lat, expectedLat);

        int peakIdx = -1;
        float peakVal = 0.0f;
        for (int i = 0; i < lat + 32; ++i) {
            float l = (i == 0) ? 0.5f : 0.0f;
            float r = (i == 0) ? 0.5f : 0.0f;
            lim.processSample(l, r);
            if (l > peakVal) { peakVal = l; peakIdx = i; }
        }
        CHECK(peakIdx == lat && peakVal > 0.45f,
              "SafetyLimiter impulse alignment failed sr=%.0f: peakIdx=%d expected=%d peakVal=%.4f",
              sr, peakIdx, lat, peakVal);
    }

    // 3b. Unity transparency below threshold (-12 dBFS sine)
    {
        SafetyLimiter lim;
        lim.prepare(48000.0);
        float peakOut = 0.0f;
        for (int i = 0; i < 4800; ++i) {
            float l = 0.25f * std::sin(kTwoPi * 440.0f * static_cast<float>(i) / 48000.0f);
            float r = 0.25f * std::cos(kTwoPi * 440.0f * static_cast<float>(i) / 48000.0f);
            lim.processSample(l, r);
            if (i > 2000) peakOut = std::max({ peakOut, std::fabs(l), std::fabs(r) });
        }
        CHECK(std::fabs(peakOut - 0.25f) < 0.01f, "SafetyLimiter transparency degraded: peak=%.4f", peakOut);
    }

    // 3c. Zero-overshoot -1.0 dBFS brickwall peak ceiling + stereo linking + NaN/+-Inf/1e20 spikes
    {
        SafetyLimiter lim;
        lim.prepare(48000.0);
        float maxPeak = 0.0f;
        for (int i = 0; i < 8000; ++i) {
            float l = 0.2f * std::sin(kTwoPi * 300.0f * static_cast<float>(i) / 48000.0f);
            float r = 0.1f * std::sin(kTwoPi * 300.0f * static_cast<float>(i) / 48000.0f);
            if (i == 500)  { l = 30.0f; r = 0.5f; }
            if (i == 1000) { l = qNan;  r = 0.2f; }
            if (i == 1500) { l = pInf;  r = nInf; }
            if (i == 2000) { l = 1.0e20f; r = -1.0e20f; }
            lim.processSample(l, r);
            CHECK(isFiniteIeee(l) && isFiniteIeee(r), "SafetyLimiter non-finite at %d", i);
            CHECK(std::fabs(l) <= kMaxAllowed && std::fabs(r) <= kMaxAllowed,
                  "SafetyLimiter exceeded -1.0 dBFS ceiling at %d: L=%.6f R=%.6f", i, l, r);
            maxPeak = std::max({ maxPeak, std::fabs(l), std::fabs(r) });
        }

        // Stereo-linking ratio check: 4.0 on L with 1.0 on R must keep L/R ratio ~4:1
        lim.reset();
        const int lat = lim.getLatencySamples();
        float capL = 0.0f, capR = 0.0f;
        for (int i = 0; i < 400; ++i) {
            const float s = std::sin(kTwoPi * 500.0f * static_cast<float>(i) / 48000.0f);
            float l = 4.0f * s;
            float r = 1.0f * s;
            lim.processSample(l, r);
            if (i >= lat + 24 && i < lat + 160) {
                capL = std::max(capL, std::fabs(l));
                capR = std::max(capR, std::fabs(r));
            }
        }
        const float ratio = (capR > 1.0e-4f) ? (capL / capR) : 0.0f;
        CHECK(std::fabs(ratio - 4.0f) < 0.25f, "SafetyLimiter stereo link ratio broken: %.3f (expected ~4.0)", ratio);
    }

    // 3d. Sustained DC blocking (1 second of +-10 DC)
    {
        SafetyLimiter lim;
        lim.prepare(48000.0);
        float lateDc = 0.0f;
        for (int i = 0; i < 48000; ++i) {
            float l = 10.0f, r = -10.0f;
            lim.processSample(l, r);
            CHECK(isFiniteIeee(l) && isFiniteIeee(r) &&
                  std::fabs(l) <= kMaxAllowed && std::fabs(r) <= kMaxAllowed,
                  "SafetyLimiter DC spike exceeded ceiling at %d", i);
            if (i >= 44000) lateDc = std::max({ lateDc, std::fabs(l), std::fabs(r) });
        }
        CHECK(lateDc < 0.01f, "SafetyLimiter failed to reject sustained DC: %.5f", lateDc);
    }

    // 3e. Sustained-RMS thermal guard (3 seconds of +20 dBFS square wave) + clean reset()
    {
        SafetyLimiter lim;
        lim.prepare(48000.0);
        double lateSumSq = 0.0;
        int lateCount = 0;
        float maxPeak = 0.0f;
        for (int i = 0; i < 48000 * 3; ++i) {
            float l = (std::sin(kTwoPi * 220.0f * static_cast<float>(i) / 48000.0f) >= 0.0f) ? 10.0f : -10.0f;
            float r = l;
            lim.processSample(l, r);
            maxPeak = std::max({ maxPeak, std::fabs(l), std::fabs(r) });
            if (i >= 48000 * 2) {
                lateSumSq += static_cast<double>(l) * l + static_cast<double>(r) * r;
                lateCount += 2;
            }
        }
        const double settledRms = std::sqrt(lateSumSq / static_cast<double>(lateCount));
        CHECK(maxPeak <= kMaxAllowed, "SafetyLimiter sustained peak exceeded ceiling: %.6f", maxPeak);
        CHECK(settledRms < 0.72 && settledRms > 0.30,
              "SafetyLimiter sustained RMS guard out of range: %.4f", settledRms);

        // Clean reset() verification
        lim.reset();
        float postResetPeak = 0.0f;
        for (int i = 0; i < 256; ++i) {
            float l = 0.0f, r = 0.0f;
            lim.processSample(l, r);
            postResetPeak = std::max({ postResetPeak, std::fabs(l), std::fabs(r) });
        }
        CHECK(postResetPeak == 0.0f, "SafetyLimiter reset left residual audio: %g", postResetPeak);
    }

    std::printf("[SAFETY] 3. SafetyLimiter (multi-rate latency, -1dBFS brickwall, stereo-link, DC, RMS, reset) OK\n");
}

// ============================================================================
// 4a. Exhaustive 200+ Knob-Combo Level-Spike & Stability Matrix
// ============================================================================
void testExtensiveKnobComboMatrix() {
    constexpr double kSr = 48000.0;
    constexpr int kBlk = 128;
    constexpr float kMaxAllowed = SafetyLimiter::kCeiling + 1.0e-4f;

    MonolithAudioProcessor proc;
    proc.prepareToPlay(kSr, kBlk);

    // First verify all 7 factory presets at 48 kHz and 96 kHz (~0.65s each)
    for (double sr : { 48000.0, 96000.0 }) {
        proc.prepareToPlay(sr, kBlk);
        const int presetBlocks = static_cast<int>(std::ceil(sr * 0.65 / static_cast<double>(kBlk)));
        const int lateStartBlk = (presetBlocks * 2) / 3;
        for (int preset = 0; preset <= 6; ++preset) {
            proc.loadFactoryPreset(preset);
            juce::AudioBuffer<float> buf(2, kBlk);
            juce::MidiBuffer midi;
            float maxPeak = 0.0f;
            double sumSq = 0.0;
            double dcSumL = 0.0, dcSumR = 0.0;
            int totalSamps = 0;

            for (int b = 0; b < presetBlocks; ++b) {
                buf.clear();
                proc.processBlock(buf, midi);
                const float* pL = buf.getReadPointer(0);
                const float* pR = buf.getReadPointer(1);
                for (int i = 0; i < kBlk; ++i) {
                    CHECK(isFiniteIeee(pL[i]) && isFiniteIeee(pR[i]),
                          "Factory preset %d non-finite at sr=%.0f blk=%d[%d]", preset, sr, b, i);
                    CHECK(std::fabs(pL[i]) <= kMaxAllowed && std::fabs(pR[i]) <= kMaxAllowed,
                          "Factory preset %d exceeded -1dBFS at sr=%.0f: L=%.5f R=%.5f", preset, sr, pL[i], pR[i]);
                    maxPeak = std::max({ maxPeak, std::fabs(pL[i]), std::fabs(pR[i]) });
                    if (b >= lateStartBlk) {
                        sumSq += static_cast<double>(pL[i]) * pL[i] + static_cast<double>(pR[i]) * pR[i];
                        dcSumL += pL[i];
                        dcSumR += pR[i];
                        ++totalSamps;
                    }
                }
            }
            const double rms = std::sqrt(sumSq / static_cast<double>(std::max(1, totalSamps * 2)));
            const double dc = std::max(std::fabs(dcSumL), std::fabs(dcSumR)) / static_cast<double>(std::max(1, totalSamps));
            CHECK(maxPeak > 0.005f && rms < 0.72 && dc < 0.05,
                  "Factory preset %d bad levels @ sr=%.0f: peak=%.4f rms=%.4f dc=%.4f", preset, sr, maxPeak, rms, dc);
        }
    }

    // Now fuzz 220 diverse & adversarial knob combinations across all engines, filters, morph modes,
    // FX permutations, tuning presets, mod matrix routes, poly chords & latched drones
    proc.prepareToPlay(kSr, kBlk);
    FastRng rng;
    rng.seed(0xC0B05AFE);

    const std::array<std::array<int, 4>, 6> fxOrders {{
        { 0, 1, 2, 3 }, // Spectral -> Tape -> Filter -> Reverb
        { 2, 1, 0, 3 }, // Filter -> Tape -> Spectral -> Reverb
        { 3, 2, 1, 0 }, // Reverb -> Filter -> Tape -> Spectral (high-gain into filter/spectral!)
        { 1, 3, 2, 0 }, // Tape -> Reverb -> Filter -> Spectral
        { 0, 3, 1, 2 }, // Spectral -> Reverb -> Tape -> Filter
        { 2, 3, 0, 1 }  // Filter -> Reverb -> Spectral -> Tape
    }};

    const int kNumCombos = 220;
    float globalWorstPeak = 0.0f;
    double globalWorstRms = 0.0;
    double globalWorstDc = 0.0;

    for (int combo = 0; combo < kNumCombos; ++combo) {
        const bool extremeCorner = (combo < 60); // First 60 combos deliberately slam corners to 0/1 extremes!
        auto pick01 = [&]() -> float {
            if (extremeCorner) {
                const float r = rng.nextFloat();
                if (r < 0.40f) return 1.0f;
                if (r < 0.75f) return 0.0f;
                return r;
            }
            return rng.nextFloat();
        };

        // Ensure every engine algo 0..17 appears as both A and B across the sweep
        const int algoA = (combo < 18) ? combo : static_cast<int>(rng.nextU32() % kNumEngineAlgos);
        const int algoB = (combo < 18) ? ((combo + 7) % kNumEngineAlgos) : static_cast<int>(rng.nextU32() % kNumEngineAlgos);
        const int voiceMode = (combo % 3 == 0) ? 0 : 1; // Mix of Poly 6V and Monolith Drone

        setParamNat(proc, ParamID::voiceMode, static_cast<float>(voiceMode));
        setParamNat(proc, ParamID::droneLatch, voiceMode == 1 ? 1.0f : 0.0f);
        setParamNat(proc, ParamID::droneRoot, static_cast<float>(24 + (rng.nextU32() % 49)));
        setParamNorm(proc, ParamID::unisonDetune, pick01());
        setParamNorm(proc, ParamID::stereoSpread, pick01());
        setParamNorm(proc, ParamID::analogDrift, pick01());
        setParamNat(proc, ParamID::ampAttack, extremeCorner ? 0.005f : (0.005f + 0.5f * rng.nextFloat()));
        setParamNat(proc, ParamID::ampRelease, 0.05f + 2.0f * rng.nextFloat());
        setParamNat(proc, ParamID::tuningPreset, static_cast<float>(combo % 6));
        setParamNat(proc, ParamID::inputGain, extremeCorner ? 24.0f : (-12.0f + 36.0f * rng.nextFloat()));
        setParamNat(proc, ParamID::masterGain, extremeCorner ? 6.0f : (-12.0f + 18.0f * rng.nextFloat()));

        setParamNat(proc, ParamID::aEnabled, 1.0f);
        setParamNat(proc, ParamID::aAlgo, static_cast<float>(algoA));
        setParamNorm(proc, ParamID::aPitch, pick01());
        setParamNorm(proc, ParamID::aFine, pick01());
        setParamNorm(proc, ParamID::aTone, pick01());
        setParamNorm(proc, ParamID::aTexture, pick01());
        setParamNorm(proc, ParamID::aLevel, extremeCorner ? 1.0f : (0.3f + 0.7f * rng.nextFloat()));

        setParamNat(proc, ParamID::bEnabled, (combo % 7 == 0) ? 0.0f : 1.0f);
        setParamNat(proc, ParamID::bAlgo, static_cast<float>(algoB));
        setParamNorm(proc, ParamID::bPitch, pick01());
        setParamNorm(proc, ParamID::bFine, pick01());
        setParamNorm(proc, ParamID::bTone, pick01());
        setParamNorm(proc, ParamID::bTexture, pick01());
        setParamNorm(proc, ParamID::bLevel, extremeCorner ? 1.0f : (0.3f + 0.7f * rng.nextFloat()));

        setParamNorm(proc, ParamID::morphX, pick01());
        setParamNorm(proc, ParamID::morphY, pick01());
        setParamNat(proc, ParamID::morphMode, static_cast<float>(combo % 4));

        setParamNat(proc, ParamID::specEnabled, (combo % 5 == 0) ? 0.0f : 1.0f);
        setParamNat(proc, ParamID::specFreeze, (combo % 9 == 0) ? 1.0f : 0.0f);
        setParamNorm(proc, ParamID::specSmear, pick01());
        setParamNorm(proc, ParamID::specShift, pick01());
        setParamNorm(proc, ParamID::specTilt, pick01());
        setParamNorm(proc, ParamID::specMix, pick01());

        setParamNat(proc, ParamID::tapeEnabled, (combo % 6 == 0) ? 0.0f : 1.0f);
        setParamNorm(proc, ParamID::tapeWow, pick01());
        setParamNorm(proc, ParamID::tapeWear, pick01());
        setParamNorm(proc, ParamID::tapeSat, pick01());
        setParamNorm(proc, ParamID::tapeDecimate, pick01());

        setParamNat(proc, ParamID::fltEnabled, 1.0f);
        setParamNat(proc, ParamID::fltTopology, static_cast<float>(combo % 3));
        setParamNat(proc, ParamID::flt1Type, static_cast<float>(combo % 5));
        setParamNorm(proc, ParamID::flt1Cutoff, pick01());
        setParamNorm(proc, ParamID::flt1Res, extremeCorner ? 1.0f : pick01());
        setParamNat(proc, ParamID::flt2Type, static_cast<float>((combo + 2) % 5));
        setParamNorm(proc, ParamID::flt2Cutoff, pick01());
        setParamNorm(proc, ParamID::flt2Res, extremeCorner ? 1.0f : pick01());
        setParamNorm(proc, ParamID::fltDrive, extremeCorner ? 1.0f : pick01());

        setParamNat(proc, ParamID::revEnabled, 1.0f);
        setParamNorm(proc, ParamID::revSize, pick01());
        setParamNorm(proc, ParamID::revDecay, extremeCorner ? 1.0f : pick01());
        setParamNorm(proc, ParamID::revDamp, pick01());
        setParamNorm(proc, ParamID::revShimmer, extremeCorner ? 1.0f : pick01());
        setParamNat(proc, ParamID::revLoopPitch, static_cast<float>(combo % 6));
        setParamNorm(proc, ParamID::revMix, pick01());

        setParamNat(proc, ParamID::modEnabled, 1.0f);
        setParamNorm(proc, ParamID::lfo1Rate, pick01());
        setParamNat(proc, ParamID::lfo1Shape, static_cast<float>(combo % 5));
        setParamNorm(proc, ParamID::lfo2Rate, pick01());
        setParamNat(proc, ParamID::lfo2Shape, static_cast<float>((combo + 2) % 5));
        setParamNat(proc, ParamID::chaosType, static_cast<float>(combo & 1));
        setParamNorm(proc, ParamID::chaosSpeed, pick01());
        setParamNorm(proc, ParamID::turingRate, pick01());
        setParamNorm(proc, ParamID::turingLock, pick01());
        setParamNorm(proc, ParamID::turingSlew, pick01());

        proc.setFxOrder(fxOrders[static_cast<size_t>(combo % fxOrders.size())]);

        // Load aggressive ±100% modulation matrix routes
        auto& mm = proc.getModMatrix();
        mm.clearAll();
        for (int r = 0; r < 6; ++r) {
            const auto src = static_cast<ModSource>(rng.nextU32() % static_cast<uint32_t>(ModSource::Count));
            const auto tgt = static_cast<ModTarget>(rng.nextU32() % static_cast<uint32_t>(ModTarget::Count));
            const float depth = extremeCorner ? ((r & 1) ? 1.0f : -1.0f) : rng.nextBipolar();
            mm.addOrUpdateRoute(src, tgt, depth);
        }

        // Render 0.35 seconds per combo (with dynamic mid-combo knob slams + poly chord + external signal)
        juce::AudioBuffer<float> buf(2, kBlk);
        float comboPeak = 0.0f;
        double lateSumSq = 0.0;
        double lateDcL = 0.0, lateDcR = 0.0;
        int lateCount = 0;

        constexpr int kBlocks = 130;
        for (int b = 0; b < kBlocks; ++b) {
            juce::MidiBuffer midi;
            if (b == 0 && voiceMode == 0) {
                for (int v = 0; v < 6; ++v)
                    midi.addEvent(juce::MidiMessage::noteOn(1, 36 + v * 7, static_cast<uint8_t>(127)), v * 2);
            }
            if (b == 90 && voiceMode == 0) {
                for (int v = 0; v < 6; ++v)
                    midi.addEvent(juce::MidiMessage::noteOff(1, 36 + v * 7), v * 2);
            }

            // Mid-combo live knob slam on cutoffs/morph/shimmer to stress dynamic transitions
            if (b == 45) {
                setParamNorm(proc, ParamID::flt1Cutoff, 1.0f - pick01());
                setParamNorm(proc, ParamID::flt2Cutoff, 1.0f - pick01());
                setParamNorm(proc, ParamID::morphX, pick01());
                setParamNorm(proc, ParamID::revSize, pick01());
            }

            // Feed hot stereo external audio for input-processor algos 12..15
            float* wL = buf.getWritePointer(0);
            float* wR = buf.getWritePointer(1);
            for (int i = 0; i < kBlk; ++i) {
                const float t = static_cast<float>(b * kBlk + i) / static_cast<float>(kSr);
                wL[i] = 0.6f * std::sin(kTwoPi * 110.0f * t) + 0.3f * std::sin(kTwoPi * 660.0f * t);
                wR[i] = 0.6f * std::cos(kTwoPi * 110.5f * t) + 0.3f * std::sin(kTwoPi * 440.0f * t);
            }

            proc.processBlock(buf, midi);

            const float* rL = buf.getReadPointer(0);
            const float* rR = buf.getReadPointer(1);
            for (int i = 0; i < kBlk; ++i) {
                CHECK(isFiniteIeee(rL[i]) && isFiniteIeee(rR[i]),
                      "Knob combo #%d (A=%d B=%d) non-finite at blk=%d[%d]", combo, algoA, algoB, b, i);
                CHECK(std::fabs(rL[i]) <= kMaxAllowed && std::fabs(rR[i]) <= kMaxAllowed,
                      "Knob combo #%d (A=%d B=%d) exceeded -1dBFS ceiling at blk=%d[%d]: L=%.5f R=%.5f",
                      combo, algoA, algoB, b, i, rL[i], rR[i]);
                comboPeak = std::max({ comboPeak, std::fabs(rL[i]), std::fabs(rR[i]) });
                if (b >= 80) {
                    lateSumSq += static_cast<double>(rL[i]) * rL[i] + static_cast<double>(rR[i]) * rR[i];
                    lateDcL += rL[i];
                    lateDcR += rR[i];
                    ++lateCount;
                }
            }
        }

        const double comboRms = std::sqrt(lateSumSq / static_cast<double>(std::max(1, lateCount * 2)));
        const double comboDc = std::max(std::fabs(lateDcL), std::fabs(lateDcR)) / static_cast<double>(std::max(1, lateCount));
        globalWorstPeak = std::max(globalWorstPeak, comboPeak);
        globalWorstRms = std::max(globalWorstRms, comboRms);
        globalWorstDc = std::max(globalWorstDc, comboDc);

        CHECK(comboRms < 0.78, "Knob combo #%d (A=%d B=%d) excessive sustained RMS: %.4f", combo, algoA, algoB, comboRms);
        CHECK(comboDc < 0.08, "Knob combo #%d (A=%d B=%d) excessive DC offset: %.4f", combo, algoA, algoB, comboDc);
    }

    std::printf("[SAFETY] 4a. 7 factory presets + %d knob combos OK (worstPeak=%.4f, worstRMS=%.4f, worstDC=%.4f)\n",
                kNumCombos, globalWorstPeak, globalWorstRms, globalWorstDc);
}

// ============================================================================
// 4b. Per-Knob Click / Pop / Glitch Transition Audit
// ============================================================================
// Measures sample-to-sample waveform discontinuity (|x[n] - x[n-1]|) on a clean,
// continuous 220 Hz sine-based drone while moving individual knobs/switches.
// A clean 220 Hz sine at amplitude ~0.45 has max sample delta ~0.013.
// A hard click/discontinuity (like jumping delay lines or unsmoothed gain steps)
// causes a single-sample jump of 0.15 - 1.50!
void testKnobClickAndGlitchTransitions() {
    constexpr double kSr = 48000.0;
    constexpr int kBlk = 64;

    auto setupCleanSineDrone = [&](MonolithAudioProcessor& proc) {
        proc.prepareToPlay(kSr, kBlk);
        proc.loadFactoryPreset(1); // Init Clean
        setParamNat(proc, ParamID::voiceMode, 1.0f);
        setParamNat(proc, ParamID::droneLatch, 1.0f);
        setParamNat(proc, ParamID::droneRoot, 57.0f); // A3 = 220 Hz
        setParamNat(proc, ParamID::unisonDetune, 0.0f);
        setParamNat(proc, ParamID::analogDrift, 0.0f);
        setParamNat(proc, ParamID::ampAttack, 0.005f);
        setParamNat(proc, ParamID::aEnabled, 1.0f);
        setParamNat(proc, ParamID::aAlgo, 12.0f); // 13 Lab Sine Osc (pure calibration sine)
        setParamNat(proc, ParamID::aTone, 0.0f);
        setParamNat(proc, ParamID::aTexture, 0.0f);
        setParamNat(proc, ParamID::aLevel, 0.85f);
        setParamNat(proc, ParamID::bEnabled, 0.0f);
        setParamNat(proc, ParamID::specEnabled, 0.0f);
        setParamNat(proc, ParamID::tapeEnabled, 0.0f);
        setParamNat(proc, ParamID::fltEnabled, 0.0f);
        setParamNat(proc, ParamID::revEnabled, 0.0f);
        setParamNat(proc, ParamID::modEnabled, 0.0f);
        setParamNat(proc, ParamID::masterGain, -3.0f);
    };

    auto measureTransition = [&](const char* testName,
                                 auto&& setupExtra,
                                 auto&& applyStep,
                                 float maxAllowedDelta,
                                 bool feedExternalSine = false) {
        MonolithAudioProcessor proc;
        setupCleanSineDrone(proc);
        setupExtra(proc);

        juce::AudioBuffer<float> buf(2, kBlk);
        juce::MidiBuffer midi;

        auto fillExt = [&](int blockIdx) {
            if (!feedExternalSine) {
                buf.clear();
                return;
            }
            float* wL = buf.getWritePointer(0);
            float* wR = buf.getWritePointer(1);
            for (int i = 0; i < kBlk; ++i) {
                const float t = static_cast<float>(blockIdx * kBlk + i) / static_cast<float>(kSr);
                wL[i] = 0.4f * std::sin(kTwoPi * 220.0f * t);
                wR[i] = 0.4f * std::cos(kTwoPi * 220.0f * t);
            }
        };

        // Warm up 120 blocks (~160 ms) to reach clean steady state
        int blkIdx = 0;
        for (; blkIdx < 120; ++blkIdx) {
            fillExt(blkIdx);
            proc.processBlock(buf, midi);
        }

        // Measure steady-state baseline max sample-to-sample delta
        float prevL = buf.getReadPointer(0)[kBlk - 1];
        float prevR = buf.getReadPointer(1)[kBlk - 1];
        float steadyMaxDelta = 0.0f;
        for (int b = 0; b < 32; ++b, ++blkIdx) {
            fillExt(blkIdx);
            proc.processBlock(buf, midi);
            const float* rL = buf.getReadPointer(0);
            const float* rR = buf.getReadPointer(1);
            for (int i = 0; i < kBlk; ++i) {
                steadyMaxDelta = std::max({ steadyMaxDelta, std::fabs(rL[i] - prevL), std::fabs(rR[i] - prevR) });
                prevL = rL[i];
                prevR = rR[i];
            }
        }

        // Apply transitions over 40 blocks and track worst single-sample jump & peak
        float transMaxDelta = 0.0f;
        float transMaxPeak = 0.0f;
        int worstStep = -1, worstSample = -1;
        bool allFinite = true;
        for (int step = 0; step < 40; ++step, ++blkIdx) {
            applyStep(proc, step);
            fillExt(blkIdx);
            proc.processBlock(buf, midi);
            const float* rL = buf.getReadPointer(0);
            const float* rR = buf.getReadPointer(1);
            for (int i = 0; i < kBlk; ++i) {
                if (!isFiniteIeee(rL[i]) || !isFiniteIeee(rR[i]))
                    allFinite = false;
                const float d = std::max(std::fabs(rL[i] - prevL), std::fabs(rR[i] - prevR));
                if (d > transMaxDelta) {
                    transMaxDelta = d;
                    worstStep = step;
                    worstSample = i;
                }
                transMaxPeak = std::max({ transMaxPeak, std::fabs(rL[i]), std::fabs(rR[i]) });
                prevL = rL[i];
                prevR = rR[i];
            }
        }

        std::printf("    [GLITCH] %-38s steady=%.4f trans=%.4f (step=%d[%d]) peak=%.4f\n",
                    testName, steadyMaxDelta, transMaxDelta, worstStep, worstSample, transMaxPeak);

        CHECK(allFinite, "Glitch test '%s' produced non-finite output", testName);
        CHECK(transMaxPeak <= SafetyLimiter::kCeiling + 1.0e-4f,
              "Glitch test '%s' exceeded -1dBFS ceiling: peak=%.5f", testName, transMaxPeak);
        CHECK(transMaxDelta <= maxAllowedDelta,
              "CLICK/GLITCH in '%s': transMaxDelta=%.4f (limit=%.4f, steady=%.4f, peak=%.4f)",
              testName, transMaxDelta, maxAllowedDelta, steadyMaxDelta, transMaxPeak);
    };

    // 1. Tape Wow threshold crossing (0.0 -> 0.02 -> 0.5 -> 0.0) - detects hard 12ms delay jump!
    measureTransition("Tape Wow 0->0.5->0",
        [](MonolithAudioProcessor& p) {
            setParamNat(p, ParamID::tapeEnabled, 1.0f);
            setParamNat(p, ParamID::tapeWow, 0.0f);
            setParamNat(p, ParamID::tapeWear, 0.0f);
            setParamNat(p, ParamID::tapeSat, 0.0f);
            setParamNat(p, ParamID::tapeDecimate, 0.0f);
        },
        [](MonolithAudioProcessor& p, int step) {
            if (step == 0) setParamNat(p, ParamID::tapeWow, 0.01f);
            if (step == 8) setParamNat(p, ParamID::tapeWow, 0.50f);
            if (step == 18) setParamNat(p, ParamID::tapeWow, 1.0f);
            if (step == 28) setParamNat(p, ParamID::tapeWow, 0.0f);
        },
        0.12f);

    // 2. Master Gain abrupt jumps (-24 dB <-> +6 dB)
    measureTransition("Master Gain -24dB <-> +6dB",
        [](MonolithAudioProcessor&) {},
        [](MonolithAudioProcessor& p, int step) {
            if (step == 0) setParamNat(p, ParamID::masterGain, 6.0f);
            if (step == 10) setParamNat(p, ParamID::masterGain, -24.0f);
            if (step == 20) setParamNat(p, ParamID::masterGain, 6.0f);
        },
        0.12f);

    // 3. Input Gain abrupt jumps (-12 dB <-> +18 dB) on External Tube Overdrive (Algo 15)
    measureTransition("Input Gain + Overdrive Texture Sweep",
        [](MonolithAudioProcessor& p) {
            setParamNat(p, ParamID::voiceMode, 0.0f);
            setParamNat(p, ParamID::droneLatch, 0.0f);
            setParamNat(p, ParamID::aAlgo, 14.0f); // 15 In: +36dB Tube
            setParamNat(p, ParamID::aTone, 0.25f);
            setParamNat(p, ParamID::aTexture, 0.0f);
            setParamNat(p, ParamID::inputGain, -12.0f);
        },
        [](MonolithAudioProcessor& p, int step) {
            if (step == 0) { setParamNat(p, ParamID::inputGain, 12.0f); setParamNat(p, ParamID::aTexture, 1.0f); }
            if (step == 15) { setParamNat(p, ParamID::inputGain, -12.0f); setParamNat(p, ParamID::aTexture, 0.0f); }
        },
        0.18f, true);

    // 4. Algo 18 Feedback Tape Tank texture sweep (delay length modulation!)
    measureTransition("Feedback Tank (Algo 18) Texture Sweep",
        [](MonolithAudioProcessor& p) {
            setParamNat(p, ParamID::voiceMode, 0.0f);
            setParamNat(p, ParamID::droneLatch, 0.0f);
            setParamNat(p, ParamID::aAlgo, 17.0f); // 18 In: Tape Tank
            setParamNat(p, ParamID::aTone, 0.7f);
            setParamNat(p, ParamID::aTexture, 0.1f);
        },
        [](MonolithAudioProcessor& p, int step) {
            if (step == 0) setParamNat(p, ParamID::aTexture, 0.9f);
            if (step == 15) setParamNat(p, ParamID::aTexture, 0.05f);
        },
        0.15f, true);

    // 5. Algo 16 Pitch-Tracking Resonator texture/pitch sweep
    measureTransition("Pitch Resonator (Algo 16) Sweep",
        [](MonolithAudioProcessor& p) {
            setParamNat(p, ParamID::voiceMode, 0.0f);
            setParamNat(p, ParamID::droneLatch, 0.0f);
            setParamNat(p, ParamID::aAlgo, 15.0f); // 16 In: Pitch Reson
            setParamNat(p, ParamID::aTone, 0.75f);
            setParamNat(p, ParamID::aTexture, 0.1f);
        },
        [](MonolithAudioProcessor& p, int step) {
            if (step == 0) setParamNat(p, ParamID::aTexture, 0.95f);
            if (step == 15) setParamNat(p, ParamID::aTexture, 0.05f);
        },
        0.15f, true);

    // 6. Live Algorithm Switching (Lab Sine -> Sub-Harm -> Harmonic Chord -> Heterodyne -> Lab Sine)
    measureTransition("Live Engine Algorithm Switch",
        [](MonolithAudioProcessor&) {},
        [](MonolithAudioProcessor& p, int step) {
            if (step == 0) setParamNat(p, ParamID::aAlgo, 2.0f);
            if (step == 12) setParamNat(p, ParamID::aAlgo, 5.0f);
            if (step == 24) setParamNat(p, ParamID::aAlgo, 13.0f);
        },
        0.15f);

    // 7. Live Morph Mode Switching (Auto -> Blend -> Ring -> X-Conv)
    measureTransition("Live Morph Mode Switch",
        [](MonolithAudioProcessor& p) {
            setParamNat(p, ParamID::bEnabled, 1.0f);
            setParamNat(p, ParamID::bAlgo, 12.0f);
            setParamNat(p, ParamID::bTone, 0.0f);
            setParamNat(p, ParamID::bTexture, 0.0f);
            setParamNat(p, ParamID::bPitch, 7.0f);
            setParamNat(p, ParamID::morphX, 0.5f);
            setParamNat(p, ParamID::morphY, 0.8f);
        },
        [](MonolithAudioProcessor& p, int step) {
            if (step == 0) setParamNat(p, ParamID::morphMode, 1.0f);
            if (step == 12) setParamNat(p, ParamID::morphMode, 2.0f);
            if (step == 24) setParamNat(p, ParamID::morphMode, 3.0f);
        },
        0.15f);

    // 8. Filter Type & Topology Switching (LP -> BP -> HP -> Notch -> Comb + Series -> Parallel -> Split)
    measureTransition("Filter Type & Topology Switch",
        [](MonolithAudioProcessor& p) {
            setParamNat(p, ParamID::fltEnabled, 1.0f);
            setParamNat(p, ParamID::flt1Type, 0.0f);
            setParamNat(p, ParamID::flt1Cutoff, 1200.0f);
            setParamNat(p, ParamID::flt1Res, 0.65f);
            setParamNat(p, ParamID::flt2Type, 0.0f);
            setParamNat(p, ParamID::flt2Cutoff, 1800.0f);
            setParamNat(p, ParamID::flt2Res, 0.50f);
        },
        [](MonolithAudioProcessor& p, int step) {
            if (step == 0) setParamNat(p, ParamID::flt1Type, 4.0f); // LP -> Comb
            if (step == 12) setParamNat(p, ParamID::fltTopology, 1.0f); // Series -> Parallel
            if (step == 24) setParamNat(p, ParamID::fltTopology, 2.0f); // Parallel -> Stereo Split
            if (step == 32) setParamNat(p, ParamID::flt1Type, 2.0f); // Comb -> HP
        },
        0.15f);

    // 9. FX Section Bypass Toggles (Tape / Filter / Reverb / Spectral on & off mid-drone)
    measureTransition("FX Section Bypass Toggles",
        [](MonolithAudioProcessor& p) {
            setParamNat(p, ParamID::tapeEnabled, 1.0f);
            setParamNat(p, ParamID::tapeSat, 0.45f);
            setParamNat(p, ParamID::fltEnabled, 1.0f);
            setParamNat(p, ParamID::revEnabled, 1.0f);
            setParamNat(p, ParamID::revMix, 0.55f);
            setParamNat(p, ParamID::specEnabled, 1.0f);
            setParamNat(p, ParamID::specMix, 0.55f);
        },
        [](MonolithAudioProcessor& p, int step) {
            if (step == 0) setParamNat(p, ParamID::tapeEnabled, 0.0f);
            if (step == 8) setParamNat(p, ParamID::fltEnabled, 0.0f);
            if (step == 16) setParamNat(p, ParamID::revEnabled, 0.0f);
            if (step == 24) setParamNat(p, ParamID::specEnabled, 0.0f);
            if (step == 32) {
                setParamNat(p, ParamID::tapeEnabled, 1.0f);
                setParamNat(p, ParamID::fltEnabled, 1.0f);
                setParamNat(p, ParamID::revEnabled, 1.0f);
                setParamNat(p, ParamID::specEnabled, 1.0f);
            }
        },
        0.18f);

    // 10. Live Dynamic FX Chain Reordering
    measureTransition("Live FX Chain Reorder",
        [](MonolithAudioProcessor& p) {
            setParamNat(p, ParamID::fltEnabled, 1.0f);
            setParamNat(p, ParamID::flt1Cutoff, 600.0f);
            setParamNat(p, ParamID::revEnabled, 1.0f);
            setParamNat(p, ParamID::revMix, 0.65f);
        },
        [](MonolithAudioProcessor& p, int step) {
            if (step == 0) p.setFxOrder({ 3, 2, 1, 0 });
            if (step == 18) p.setFxOrder({ 1, 0, 3, 2 });
        },
        0.15f);

    // 11. Spectral Mix 0 -> 1 -> 0 & Freeze toggle
    measureTransition("Spectral Mix & Freeze Transition",
        [](MonolithAudioProcessor& p) {
            setParamNat(p, ParamID::specEnabled, 1.0f);
            setParamNat(p, ParamID::specSmear, 0.6f);
            setParamNat(p, ParamID::specMix, 0.0f);
        },
        [](MonolithAudioProcessor& p, int step) {
            if (step == 0) setParamNat(p, ParamID::specMix, 1.0f);
            if (step == 12) setParamNat(p, ParamID::specFreeze, 1.0f);
            if (step == 24) setParamNat(p, ParamID::specFreeze, 0.0f);
            if (step == 32) setParamNat(p, ParamID::specMix, 0.0f);
        },
        0.15f);

    // 12. Reverb Size & Loop Pitch Jumps
    measureTransition("Reverb Size & Loop Pitch Jump",
        [](MonolithAudioProcessor& p) {
            setParamNat(p, ParamID::revEnabled, 1.0f);
            setParamNat(p, ParamID::revSize, 0.4f);
            setParamNat(p, ParamID::revDecay, 0.9f);
            setParamNat(p, ParamID::revShimmer, 0.8f);
            setParamNat(p, ParamID::revMix, 0.7f);
            setParamNat(p, ParamID::revLoopPitch, 0.0f);
        },
        [](MonolithAudioProcessor& p, int step) {
            if (step == 0) { setParamNat(p, ParamID::revSize, 2.0f); setParamNat(p, ParamID::revLoopPitch, 5.0f); }
            if (step == 20) { setParamNat(p, ParamID::revSize, 0.2f); setParamNat(p, ParamID::revLoopPitch, 0.0f); }
        },
        0.15f);

    // 13. Scene I -> II -> III -> IV Continuous Morph (crosses discrete algo/filter switches at 0.5/1.5/2.5)
    measureTransition("Scene I->IV Continuous Morph",
        [](MonolithAudioProcessor& p) {
            p.loadFactoryPreset(0);
            setParamNat(p, ParamID::ampAttack, 0.005f);
        },
        [](MonolithAudioProcessor& p, int step) {
            const float pos = 3.0f * (static_cast<float>(step) / 39.0f);
            setParamNat(p, ParamID::sceneMorph, pos);
        },
        0.35f);

    std::printf("[SAFETY] 4b. Per-knob click/glitch transition audit OK\n");
}

// ============================================================================
// 5. Full MonolithAudioProcessor Multi-Rate Torture, Corrupt State & Panic
// ============================================================================
void testFullProcessorMultiRateCorruptAndPanic() {
    const float qNan = makeFloatBits(0x7FC00000u);
    const float pInf = makeFloatBits(0x7F800000u);
    const float nInf = makeFloatBits(0xFF800000u);
    constexpr float kMaxAllowed = SafetyLimiter::kCeiling + 1.0e-4f;

    struct Config {
        double sr;
        int blockSize;
        int algoA;
        int algoB;
        int morphMode;
        int fltTopo;
        int loopPitch;
    };

    const Config configs[] = {
        { 44100.0,  37, 11,  1, 2, 0, 5 }, // Odd block size, Scrape FM + Swarm, Ring Mod, +12st Shimmer @ 44.1 kHz
        { 48000.0, 256,  0,  9, 3, 1, 0 }, // Bowed + Metallic Tube, X-Conv, Parallel, -12st @ 48 kHz
        { 96000.0, 128, 14, 17, 0, 2, 5 }, // +36dB Tube + Tape Tank external FX @ 96 kHz
        { 192000.0, 512, 1,  3, 2, 0, 5 }  // Swarm + FM Bells, Series Comb+Comb, +12st @ 192 kHz
    };

    for (const auto& cfg : configs) {
        MonolithAudioProcessor proc;
        proc.prepareToPlay(cfg.sr, cfg.blockSize);

        auto configureTorture = [&]() {
            setParamNat(proc, ParamID::voiceMode, 1.0f);
            setParamNat(proc, ParamID::droneLatch, 1.0f);
            setParamNat(proc, ParamID::droneRoot, 48.0f);
            setParamNat(proc, ParamID::unisonDetune, 100.0f);
            setParamNat(proc, ParamID::stereoSpread, 1.0f);
            setParamNat(proc, ParamID::analogDrift, 1.0f);
            setParamNat(proc, ParamID::ampAttack, 0.005f);
            setParamNat(proc, ParamID::inputGain, 24.0f);
            setParamNat(proc, ParamID::masterGain, 6.0f);

            setParamNat(proc, ParamID::aEnabled, 1.0f);
            setParamNat(proc, ParamID::aAlgo, static_cast<float>(cfg.algoA));
            setParamNat(proc, ParamID::aTone, 1.0f);
            setParamNat(proc, ParamID::aTexture, 1.0f);
            setParamNat(proc, ParamID::aLevel, 1.0f);

            setParamNat(proc, ParamID::bEnabled, 1.0f);
            setParamNat(proc, ParamID::bAlgo, static_cast<float>(cfg.algoB));
            setParamNat(proc, ParamID::bTone, 1.0f);
            setParamNat(proc, ParamID::bTexture, 1.0f);
            setParamNat(proc, ParamID::bLevel, 1.0f);

            setParamNat(proc, ParamID::morphX, 0.5f);
            setParamNat(proc, ParamID::morphY, 1.0f);
            setParamNat(proc, ParamID::morphMode, static_cast<float>(cfg.morphMode));

            setParamNat(proc, ParamID::specEnabled, 1.0f);
            setParamNat(proc, ParamID::specSmear, 1.0f);
            setParamNat(proc, ParamID::specShift, 12.0f);
            setParamNat(proc, ParamID::specTilt, 1.0f);
            setParamNat(proc, ParamID::specMix, 1.0f);

            setParamNat(proc, ParamID::tapeEnabled, 1.0f);
            setParamNat(proc, ParamID::tapeWow, 1.0f);
            setParamNat(proc, ParamID::tapeWear, 1.0f);
            setParamNat(proc, ParamID::tapeSat, 1.0f);
            setParamNat(proc, ParamID::tapeDecimate, 1.0f);

            setParamNat(proc, ParamID::fltEnabled, 1.0f);
            setParamNat(proc, ParamID::fltTopology, static_cast<float>(cfg.fltTopo));
            setParamNat(proc, ParamID::flt1Type, 4.0f); // Comb
            setParamNat(proc, ParamID::flt1Cutoff, 1200.0f);
            setParamNat(proc, ParamID::flt1Res, 0.98f);
            setParamNat(proc, ParamID::flt2Type, 4.0f); // Comb
            setParamNat(proc, ParamID::flt2Cutoff, 360.0f);
            setParamNat(proc, ParamID::flt2Res, 0.98f);
            setParamNat(proc, ParamID::fltDrive, 1.0f);

            setParamNat(proc, ParamID::revEnabled, 1.0f);
            setParamNat(proc, ParamID::revSize, 2.0f);
            setParamNat(proc, ParamID::revDecay, 1.0f);
            setParamNat(proc, ParamID::revDamp, 0.0f);
            setParamNat(proc, ParamID::revShimmer, 1.0f);
            setParamNat(proc, ParamID::revLoopPitch, static_cast<float>(cfg.loopPitch));
            setParamNat(proc, ParamID::revMix, 1.0f);
        };

        configureTorture();

        const int totalBlocks = static_cast<int>(cfg.sr * 1.5 / static_cast<double>(cfg.blockSize));
        juce::AudioBuffer<float> buf(2, cfg.blockSize);
        float maxPeak = 0.0f;
        double lateSumSq = 0.0;
        double lateSumL = 0.0, lateSumR = 0.0;
        int lateSamples = 0;

        for (int b = 0; b < totalBlocks; ++b) {
            // Pre-poison buffer with NaN/Inf on odd blocks (or hot external audio on external algos)
            float* wL = buf.getWritePointer(0);
            float* wR = buf.getWritePointer(1);
            if (b == 5) {
                std::fill(wL, wL + cfg.blockSize, qNan);
                std::fill(wR, wR + cfg.blockSize, pInf);
            } else if (b == 10) {
                std::fill(wL, wL + cfg.blockSize, nInf);
                std::fill(wR, wR + cfg.blockSize, 1.0e12f);
            } else {
                for (int i = 0; i < cfg.blockSize; ++i) {
                    const float t = static_cast<float>(b * cfg.blockSize + i) / static_cast<float>(cfg.sr);
                    wL[i] = 0.8f * std::sin(kTwoPi * 180.0f * t);
                    wR[i] = 0.8f * std::cos(kTwoPi * 181.0f * t);
                }
            }

            // Rapid adversarial cutoff / morph / size sweeps
            const float ph = static_cast<float>(b) * 0.37f;
            setParamNat(proc, ParamID::flt1Cutoff, 30.0f + 19000.0f * (0.5f + 0.5f * std::sin(ph)));
            setParamNat(proc, ParamID::flt2Cutoff, 30.0f + 15000.0f * (0.5f + 0.5f * std::cos(ph * 1.4f)));
            setParamNat(proc, ParamID::revSize, 0.2f + 1.8f * (0.5f + 0.5f * std::sin(ph * 1.9f)));

            // Inject raw NaN/+-Inf directly into APVTS atomics mid-stream!
            if (b == 15) {
                if (auto* raw = proc.getApvts().getRawParameterValue(ParamID::flt1Cutoff)) raw->store(qNan);
                if (auto* raw = proc.getApvts().getRawParameterValue(ParamID::flt1Res))    raw->store(pInf);
                if (auto* raw = proc.getApvts().getRawParameterValue(ParamID::revDecay))   raw->store(nInf);
                if (auto* raw = proc.getApvts().getRawParameterValue(ParamID::masterGain)) raw->store(qNan);
                if (auto* raw = proc.getApvts().getRawParameterValue(ParamID::inputGain))  raw->store(pInf);
                if (auto* raw = proc.getApvts().getRawParameterValue(ParamID::specTilt))   raw->store(qNan);
                if (auto* raw = proc.getApvts().getRawParameterValue(ParamID::tapeWow))    raw->store(nInf);
            }

            // Corrupt saved XML state with NaN/Inf/invalid values and reload mid-stream!
            if (b == 22) {
                juce::MemoryBlock stateBlob;
                proc.getStateInformation(stateBlob);
                if (auto xml = juce::AudioProcessor::getXmlFromBinary(stateBlob.getData(), static_cast<int>(stateBlob.getSize()))) {
                    xml->setAttribute("fxOrder", "9,9,-1,99");
                    if (auto* st = xml->getChildByName("MONOLITH_STATE")) {
                        for (auto* child : st->getChildIterator()) {
                            const auto id = child->getStringAttribute("id");
                            if (id == ParamID::masterGain) child->setAttribute("value", "NaN");
                            if (id == ParamID::flt1Cutoff) child->setAttribute("value", "inf");
                            if (id == ParamID::revDecay)   child->setAttribute("value", "-inf");
                        }
                    }
                    juce::MemoryBlock corruptBlob;
                    juce::AudioProcessor::copyXmlToBinary(*xml, corruptBlob);
                    proc.setStateInformation(corruptBlob.getData(), static_cast<int>(corruptBlob.getSize()));
                }
                configureTorture();
            }

            juce::MidiBuffer midi;
            if (b == 2) {
                midi.addEvent(juce::MidiMessage::pitchWheel(1, 16383), 0);
                midi.addEvent(juce::MidiMessage::controllerEvent(1, 1, 127), 1);
                midi.addEvent(juce::MidiMessage::controllerEvent(1, 74, 127), 2);
            }

            proc.processBlock(buf, midi);

            const float* rL = buf.getReadPointer(0);
            const float* rR = buf.getReadPointer(1);
            for (int i = 0; i < cfg.blockSize; ++i) {
                CHECK(isFiniteIeee(rL[i]) && isFiniteIeee(rR[i]),
                      "Processor non-finite @ sr=%.0f blk=%d[%d]", cfg.sr, b, i);
                CHECK(std::fabs(rL[i]) <= kMaxAllowed && std::fabs(rR[i]) <= kMaxAllowed,
                      "Processor exceeded -1dBFS @ sr=%.0f blk=%d[%d]: L=%.6f R=%.6f",
                      cfg.sr, b, i, rL[i], rR[i]);
                maxPeak = std::max({ maxPeak, std::fabs(rL[i]), std::fabs(rR[i]) });
                if (b >= (totalBlocks * 2) / 3) {
                    lateSumSq += static_cast<double>(rL[i]) * rL[i] + static_cast<double>(rR[i]) * rR[i];
                    lateSumL += rL[i];
                    lateSumR += rR[i];
                    ++lateSamples;
                }
            }
        }

        const double lateRms = std::sqrt(lateSumSq / static_cast<double>(2 * std::max(1, lateSamples)));
        const double dcL = std::fabs(lateSumL / static_cast<double>(std::max(1, lateSamples)));
        const double dcR = std::fabs(lateSumR / static_cast<double>(std::max(1, lateSamples)));
        CHECK(maxPeak > 0.05f && maxPeak <= kMaxAllowed,
              "Torture pass invalid peak @ sr=%.0f: %.5f", cfg.sr, maxPeak);
        CHECK(lateRms > 0.01f && lateRms < 0.72,
              "Torture pass sustained RMS out of range @ sr=%.0f: %.4f (must recover post-NaN and stay bounded)",
              cfg.sr, lateRms);
        CHECK(dcL < 0.05 && dcR < 0.05, "Torture pass residual DC too high @ sr=%.0f: L=%.4f R=%.4f", cfg.sr, dcL, dcR);

        // Verify triggerPanic() immediately silences 100% decay reverb + freeze + latched drone
        // AND stays silent on subsequent zero-input blocks!
        proc.triggerPanic();
        juce::MidiBuffer emptyMidi;
        float panicPeak = 0.0f;
        for (int pb = 0; pb < 4; ++pb) {
            buf.clear();
            proc.processBlock(buf, emptyMidi);
            const float* rL = buf.getReadPointer(0);
            const float* rR = buf.getReadPointer(1);
            for (int i = 0; i < cfg.blockSize; ++i)
                panicPeak = std::max({ panicPeak, std::fabs(rL[i]), std::fabs(rR[i]) });
        }
        CHECK(panicPeak < 1.0e-6f,
              "triggerPanic() did not silence processor @ sr=%.0f: panicPeak=%.8f", cfg.sr, panicPeak);

        std::printf("[SAFETY] 5. Torture pass sr=%.0f blk=%d A=%d B=%d -> peak=%.4f lateRMS=%.4f dc=(%.4f,%.4f) panic=%.6f OK\n",
                    cfg.sr, cfg.blockSize, cfg.algoA, cfg.algoB, maxPeak, lateRms, dcL, dcR, panicPeak);
    }
}

} // namespace

int main() {
    juce::ScopedJuceInitialiser_GUI juceInit;
    juce::ScopedNoDenormals noDenormals;

    testBitExactPrimitives();
    testPerStageMultiRateAdversarial();
    testSafetyLimiterFull();
    testExtensiveKnobComboMatrix();
    testKnobClickAndGlitchTransitions();
    testFullProcessorMultiRateCorruptAndPanic();

    if (gFailures != 0) {
        std::fprintf(stderr, "\n[SAFETY] FAILED with %d error(s)!\n", gFailures);
        return 1;
    }

    std::printf("\n[SAFETY] ALL ADVERSARIAL DSP SAFETY, SPIKE & GLITCH TESTS PASSED!\n");
    return 0;
}
