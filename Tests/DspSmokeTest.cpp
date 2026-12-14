#include <JuceHeader.h>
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
#include "../Source/DSP/Modulators.h"
#include "../Source/DSP/ModulationMatrix.h"
#include "../Source/State/SceneManager.h"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <vector>

using namespace monolith;
using namespace monolith::dsp;

namespace {

constexpr double kSampleRate = 48000.0;

inline bool isFiniteIeee(float x) noexcept {
    uint32_t bits = 0;
    std::memcpy(&bits, &x, sizeof(bits));
    return (bits & 0x7F800000u) != 0x7F800000u;
}

bool checkFiniteAndNonZero(const float* bufL, const float* bufR, int n, float& outPeak, float& outRms) {
    double sumSq = 0.0;
    float peak = 0.0f;
    for (int i = 0; i < n; ++i) {
        if (!isFiniteIeee(bufL[i]) || !isFiniteIeee(bufR[i]))
            return false;
        peak = std::max({ peak, std::abs(bufL[i]), std::abs(bufR[i]) });
        sumSq += static_cast<double>(bufL[i]) * bufL[i] + static_cast<double>(bufR[i]) * bufR[i];
    }
    outPeak = peak;
    outRms = static_cast<float>(std::sqrt(sumSq / static_cast<double>(n * 2)));
    return peak > 1.0e-5f && peak < 12.0f;
}

class DummyApvtsHost : public juce::AudioProcessor {
public:
    DummyApvtsHost()
        : AudioProcessor(BusesProperties().withOutput("Out", juce::AudioChannelSet::stereo(), true)),
          apvts(*this, nullptr, "TEST", createParameterLayout()) {}

    const juce::String getName() const override { return "TestHost"; }
    void prepareToPlay(double, int) override {}
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override {}
    void setStateInformation(const void*, int) override {}

    juce::AudioProcessorValueTreeState apvts;
};

} // namespace

int main() {
    juce::ScopedJuceInitialiser_GUI juceInit;
    juce::ScopedNoDenormals noDenormals;
    int failures = 0;

    auto report = [&](const std::string& name, bool ok, const std::string& detail = "") {
        std::cout << (ok ? "[PASS] " : "[FAIL] ") << name;
        if (!detail.empty())
            std::cout << " -- " << detail;
        std::cout << "\n";
        if (!ok) ++failures;
    };

    // 1. Test all 16 SoundEngine algorithms
    {
        SoundEngine eng;
        eng.prepare(kSampleRate, 1);
        constexpr int kN = 16384;
        std::vector<float> outL(kN), outR(kN);

        for (int algo = 0; algo < 16; ++algo) {
            eng.reset();
            eng.triggerNote(static_cast<uint32_t>(algo + 1));
            for (int i = 0; i < kN; ++i) {
                EngineParams ep;
                ep.algo = algo;
                ep.freqHz = 110.0f;
                ep.tone = 0.55f;
                ep.texture = 0.65f;
                // Feed synthetic dual-tone + pulse external signal for input processors 12..15
                const float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
                ep.extInL = 0.45f * std::sin(kTwoPi * 110.0f * t) + 0.2f * std::sin(kTwoPi * 440.0f * t);
                ep.extInR = 0.45f * std::sin(kTwoPi * 110.5f * t) + 0.2f * std::cos(kTwoPi * 330.0f * t);
                eng.processSample(ep, outL[static_cast<size_t>(i)], outR[static_cast<size_t>(i)]);
            }
            float peak = 0.0f, rms = 0.0f;
            const bool ok = checkFiniteAndNonZero(outL.data(), outR.data(), kN, peak, rms);
            report("Engine Algorithm " + std::to_string(algo), ok,
                   "peak=" + std::to_string(peak) + " rms=" + std::to_string(rms));
        }
    }

    // 2. Test MicrotonalTuning presets + inline .scl and .kbm parsing
    {
        MicrotonalTuning tuning;
        for (int p = 0; p < 6; ++p) {
            tuning.setPreset(p);
            const float f69 = tuning.getFrequency(69, 0.0f);
            report("Tuning Preset " + std::to_string(p),
                   std::isfinite(f69) && f69 > 100.0f && f69 < 1000.0f,
                   tuning.getStatusSummary());
        }

        const std::string testScl =
            "! Just 5-limit test\n"
            "Test 5-Limit\n"
            "3\n"
            "5/4\n"
            "3/2\n"
            "2/1\n";
        const std::string testKbm =
            "0\n0\n127\n60\n60\n256.0\n3\n";
        const bool sclOk = tuning.loadSclFromString(testScl, "test.scl");
        const bool kbmOk = tuning.loadKbmFromString(testKbm, "test.kbm");
        const float f60 = tuning.getFrequency(60, 0.0f);
        const float f62 = tuning.getFrequency(62, 0.0f); // degree 2 = 3/2 * 256 = 384 Hz
        const bool ratioOk = std::abs(f60 - 256.0f) < 0.01f && std::abs(f62 - 384.0f) < 0.05f;
        report("Scala .scl/.kbm Parser", sclOk && kbmOk && ratioOk,
               "f60=" + std::to_string(f60) + " f62=" + std::to_string(f62));
    }

    // 3. Test PolyDroneSynth (Poly 6V + Monolith Drone + all 4 MorphModes)
    {
        MicrotonalTuning tuning;
        PolyDroneSynth synth;
        synth.prepare(kSampleRate);

        constexpr int kN = 12000;
        std::vector<float> bufL(kN), bufR(kN);

        for (int mMode = 0; mMode < 4; ++mMode) {
            synth.reset();
            SynthControlState st;
            st.voiceMode = 0; // Poly 6V
            st.droneLatch = false;
            st.stereoSpread = 0.8f;
            st.voiceParams.aAlgo = 1;
            st.voiceParams.bAlgo = 3;
            st.voiceParams.morphX = 0.5f;
            st.voiceParams.morphY = 0.8f;
            st.voiceParams.morphMode = mMode;
            st.voiceParams.ampAttackSec = 0.01f;

            // Play 6-voice chord
            for (int v = 0; v < 6; ++v)
                synth.handleNoteOn(1, 36 + v * 4, 0.85f);

            synth.renderBlock(st, tuning, nullptr, nullptr, bufL.data(), bufR.data(), kN);
            float peak = 0.0f, rms = 0.0f;
            const bool polyOk = checkFiniteAndNonZero(bufL.data(), bufR.data(), kN, peak, rms);
            const uint32_t mask = synth.getActiveVoiceMask();
            report("Poly 6V + MorphMode " + std::to_string(mMode),
                   polyOk && mask == 0x3Fu,
                   "mask=" + std::to_string(mask) + " peak=" + std::to_string(peak));
        }

        // Monolith Drone unison mode
        synth.reset();
        SynthControlState st;
        st.voiceMode = 1;
        st.droneLatch = true;
        st.droneRootNote = 36;
        st.unisonDetuneCents = 25.0f;
        st.voiceParams.ampAttackSec = 0.01f;
        synth.renderBlock(st, tuning, nullptr, nullptr, bufL.data(), bufR.data(), kN);
        float peak = 0.0f, rms = 0.0f;
        const bool monoOk = checkFiniteAndNonZero(bufL.data(), bufR.data(), kN, peak, rms);
        report("Monolith Drone Unison Latch", monoOk && synth.getActiveVoiceMask() == 0x3Fu,
               "peak=" + std::to_string(peak));

        // 3b. Click-free Drone Root changes (Sub-Harm Organ + Harmonic Chord)
        {
            synth.reset();
            SynthControlState rootSt;
            rootSt.voiceMode = 1;
            rootSt.droneLatch = true;
            rootSt.droneRootNote = 36;
            rootSt.unisonDetuneCents = 22.0f;
            rootSt.voiceParams.aEnabled = true;
            rootSt.voiceParams.aAlgo = 2; // Sub-Harm Organ
            rootSt.voiceParams.aTone = 0.65f;
            rootSt.voiceParams.aTexture = 0.65f;
            rootSt.voiceParams.aLevel = 0.85f;
            rootSt.voiceParams.bEnabled = true;
            rootSt.voiceParams.bAlgo = 5; // Harmonic Chord
            rootSt.voiceParams.bPitchSt = 0.0f;
            rootSt.voiceParams.bTone = 0.65f;
            rootSt.voiceParams.bTexture = 0.55f;
            rootSt.voiceParams.bLevel = 0.85f;
            rootSt.voiceParams.morphX = 0.5f;
            rootSt.voiceParams.morphY = 0.0f;
            rootSt.voiceParams.morphMode = 1; // Blend Only
            rootSt.voiceParams.ampAttackSec = 0.005f;

            constexpr int kSlice = 64;
            std::vector<float> sL(kSlice), sR(kSlice);

            // Warm up to steady-state envLevel == 1.0
            for (int b = 0; b < 64; ++b)
                synth.renderBlock(rootSt, tuning, nullptr, nullptr, sL.data(), sR.data(), kSlice);

            float prevL = sL.back(), prevR = sR.back();
            float steadyMaxDelta = 0.0f;
            for (int b = 0; b < 32; ++b) {
                synth.renderBlock(rootSt, tuning, nullptr, nullptr, sL.data(), sR.data(), kSlice);
                for (int i = 0; i < kSlice; ++i) {
                    steadyMaxDelta = std::max({ steadyMaxDelta,
                        std::abs(sL[static_cast<size_t>(i)] - prevL),
                        std::abs(sR[static_cast<size_t>(i)] - prevR) });
                    prevL = sL[static_cast<size_t>(i)];
                    prevR = sR[static_cast<size_t>(i)];
                }
            }

            // Step Drone Root across multiple notes and inspect boundary sample-to-sample jump
            const std::array<int, 5> notes { 43, 48, 31, 55, 36 };
            float maxBoundaryDelta = 0.0f;
            for (int n : notes) {
                rootSt.droneRootNote = n;
                synth.renderBlock(rootSt, tuning, nullptr, nullptr, sL.data(), sR.data(), kSlice);
                const float dBoundary = std::max(std::abs(sL[0] - prevL), std::abs(sR[0] - prevR));
                maxBoundaryDelta = std::max(maxBoundaryDelta, dBoundary);
                prevL = sL.back();
                prevR = sR.back();
                for (int b = 0; b < 15; ++b) {
                    synth.renderBlock(rootSt, tuning, nullptr, nullptr, sL.data(), sR.data(), kSlice);
                    prevL = sL.back();
                    prevR = sR.back();
                }
            }

            const bool clickFree = (steadyMaxDelta > 1.0e-4f) && (maxBoundaryDelta < steadyMaxDelta * 3.0f);
            report("Click-Free Drone Root Change (Sub-Harm Organ + Harmonic Chord)", clickFree,
                   "steadyMaxDelta=" + std::to_string(steadyMaxDelta)
                   + " maxBoundaryDelta=" + std::to_string(maxBoundaryDelta));
        }

        // Free-run external input FX (algo 13..16) with Drone Latch OFF and zero MIDI notes
        synth.reset();
        SynthControlState extSt;
        extSt.voiceMode = 0;
        extSt.droneLatch = false;
        extSt.voiceParams.aEnabled = true;
        extSt.voiceParams.aAlgo = 12; // 13 In: +36dB Tube
        extSt.voiceParams.bEnabled = false;
        std::vector<float> extInL(kN), extInR(kN);
        for (int i = 0; i < kN; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
            extInL[static_cast<size_t>(i)] = 0.35f * std::sin(kTwoPi * 220.0f * t);
            extInR[static_cast<size_t>(i)] = 0.35f * std::cos(kTwoPi * 220.0f * t);
        }
        synth.renderBlock(extSt, tuning, extInL.data(), extInR.data(), bufL.data(), bufR.data(), kN);
        float extPeak = 0.0f, extRms = 0.0f;
        const bool extOk = checkFiniteAndNonZero(bufL.data(), bufR.data(), kN, extPeak, extRms);
        report("External Input Free-Run (Algo 13, No MIDI/Latch)", extOk,
               "peak=" + std::to_string(extPeak) + " rms=" + std::to_string(extRms));
    }

    // 4. Test SpectralEngine (Smear, Shift, Freeze sustain after silence, WaterfallFifo)
    {
        SpectralEngine spec;
        spec.prepare(kSampleRate);
        WaterfallFifo wfFifo;

        constexpr int kChunk = 8192;
        std::vector<float> bufL(kChunk), bufR(kChunk);
        for (int i = 0; i < kChunk; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
            bufL[static_cast<size_t>(i)] = 0.5f * std::sin(kTwoPi * 220.0f * t);
            bufR[static_cast<size_t>(i)] = 0.5f * std::sin(kTwoPi * 330.0f * t);
        }

        SpectralParams sp;
        sp.freeze = false;
        sp.smear = 0.7f;
        sp.shiftSt = 7.0f;
        sp.tilt = -0.2f;
        sp.mix = 1.0f;
        spec.processBlock(bufL.data(), bufR.data(), kChunk, sp, &wfFifo);

        auto measureWaterfall = [](const std::vector<WaterfallFrame>& fs, float& outMaxBin, int& outActiveBins) {
            outMaxBin = 0.0f;
            outActiveBins = 0;
            if (fs.empty())
                return;
            const auto& last = fs.back();
            for (float v : last.bins) {
                outMaxBin = std::max(outMaxBin, v);
                if (v > 0.1f)
                    ++outActiveBins;
            }
        };

        std::vector<WaterfallFrame> frames;
        const int popped = wfFifo.popAll(frames);
        float peak = 0.0f, rms = 0.0f;
        float wfMaxActive = 0.0f;
        int wfBinsActive = 0;
        measureWaterfall(frames, wfMaxActive, wfBinsActive);
        const bool smearOk = checkFiniteAndNonZero(bufL.data(), bufR.data(), kChunk, peak, rms)
                          && popped > 0 && wfMaxActive > 0.45f && wfBinsActive > 0;
        report("Spectral Smear/Shift + Waterfall", smearOk,
               "frames=" + std::to_string(popped) + " peak=" + std::to_string(peak)
               + " wfMax=" + std::to_string(wfMaxActive) + " activeBins=" + std::to_string(wfBinsActive));

        // Bypassed mode must also populate waterfall frames from incoming signal
        spec.reset();
        wfFifo.popAll(frames);
        for (int i = 0; i < kChunk; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
            bufL[static_cast<size_t>(i)] = 0.5f * std::sin(kTwoPi * 220.0f * t);
            bufR[static_cast<size_t>(i)] = 0.5f * std::sin(kTwoPi * 330.0f * t);
        }
        SpectralParams spBypass = sp;
        spBypass.enabled = false;
        spec.processBlock(bufL.data(), bufR.data(), kChunk, spBypass, &wfFifo);
        const int poppedBypass = wfFifo.popAll(frames);
        float wfMaxBypass = 0.0f;
        int wfBinsBypass = 0;
        measureWaterfall(frames, wfMaxBypass, wfBinsBypass);
        report("Spectral Bypassed Waterfall",
               poppedBypass > 0 && wfMaxBypass > 0.45f && wfBinsBypass > 0,
               "frames=" + std::to_string(poppedBypass) + " wfMax=" + std::to_string(wfMaxBypass)
               + " activeBins=" + std::to_string(wfBinsBypass));

        // Silence after reset must yield clean zero floor (< 0.01)
        spec.reset();
        wfFifo.popAll(frames);
        std::fill(bufL.begin(), bufL.end(), 0.0f);
        std::fill(bufR.begin(), bufR.end(), 0.0f);
        spec.processBlock(bufL.data(), bufR.data(), kChunk, spBypass, &wfFifo);
        const int poppedSilence = wfFifo.popAll(frames);
        float wfMaxSilence = 1.0f;
        int wfBinsSilence = 0;
        measureWaterfall(frames, wfMaxSilence, wfBinsSilence);
        report("Spectral Silence Floor Waterfall",
               poppedSilence > 0 && wfMaxSilence < 0.01f,
               "frames=" + std::to_string(poppedSilence) + " wfMax=" + std::to_string(wfMaxSilence));

        // Engage freeze on active signal, then feed silence for 16384 samples -> must sustain!
        spec.reset();
        for (int i = 0; i < kChunk; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
            bufL[static_cast<size_t>(i)] = 0.5f * std::sin(kTwoPi * 220.0f * t);
            bufR[static_cast<size_t>(i)] = 0.5f * std::sin(kTwoPi * 330.0f * t);
        }
        spec.processBlock(bufL.data(), bufR.data(), kChunk, sp, nullptr);
        sp.freeze = true;
        std::fill(bufL.begin(), bufL.end(), 0.0f);
        std::fill(bufR.begin(), bufR.end(), 0.0f);
        spec.processBlock(bufL.data(), bufR.data(), kChunk, sp, nullptr);
        std::fill(bufL.begin(), bufL.end(), 0.0f);
        std::fill(bufR.begin(), bufR.end(), 0.0f);
        spec.processBlock(bufL.data(), bufR.data(), kChunk, sp, nullptr);
        const bool freezeOk = checkFiniteAndNonZero(bufL.data(), bufR.data(), kChunk, peak, rms);
        report("Spectral Freeze Infinite Hold", freezeOk, "tailRms=" + std::to_string(rms));
    }

    // 5. Test TapeDegradation
    {
        TapeDegradation tape;
        tape.prepare(kSampleRate);
        constexpr int kN = 16384;
        std::vector<float> bufL(kN), bufR(kN);
        for (int i = 0; i < kN; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
            bufL[static_cast<size_t>(i)] = 0.5f * std::sin(kTwoPi * 180.0f * t);
            bufR[static_cast<size_t>(i)] = 0.5f * std::cos(kTwoPi * 180.0f * t);
        }
        TapeParams tp { 0.8f, 0.7f, 0.85f, 0.45f };
        tape.processBlock(bufL.data(), bufR.data(), kN, tp);
        float peak = 0.0f, rms = 0.0f;
        const bool tapeOk = checkFiniteAndNonZero(bufL.data(), bufR.data(), kN, peak, rms);
        report("Tape Degradation Stage", tapeOk, "peak=" + std::to_string(peak));
    }

    // 6. Test DualFilterMatrix (all 5 filter types x all 3 topologies at high res)
    {
        DualFilterMatrix df;
        df.prepare(kSampleRate);
        constexpr int kN = 4096;
        std::vector<float> bufL(kN), bufR(kN);

        bool allFiltersOk = true;
        for (int topo = 0; topo < 3; ++topo) {
            for (int ftype = 0; ftype < 5; ++ftype) {
                df.reset();
                for (int i = 0; i < kN; ++i) {
                    const float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
                    bufL[static_cast<size_t>(i)] = 0.4f * std::sin(kTwoPi * 220.0f * t) + 0.2f * std::sin(kTwoPi * 1200.0f * t);
                    bufR[static_cast<size_t>(i)] = bufL[static_cast<size_t>(i)];
                }
                FilterMatrixParams fp;
                fp.topology = topo;
                fp.flt1Type = ftype;
                fp.flt1Cutoff = 850.0f;
                fp.flt1Res = 0.94f;
                fp.flt2Type = (ftype + 1) % 5;
                fp.flt2Cutoff = 520.0f;
                fp.flt2Res = 0.90f;
                fp.drive = 0.65f;
                df.processBlock(bufL.data(), bufR.data(), kN, fp);

                float peak = 0.0f, rms = 0.0f;
                if (!checkFiniteAndNonZero(bufL.data(), bufR.data(), kN, peak, rms))
                    allFiltersOk = false;
            }
        }
        report("DualFilterMatrix (3 Topologies x 5 Types)", allFiltersOk);
    }

    // 7. Test AbyssalReverb (4 seconds at decay=1.0, shimmer=1.0 -> bounded & finite)
    {
        AbyssalReverb rev;
        rev.prepare(kSampleRate);
        constexpr int kTotal = static_cast<int>(kSampleRate * 4.0);
        std::vector<float> bufL(kTotal, 0.0f), bufR(kTotal, 0.0f);
        for (int i = 0; i < 4800; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
            bufL[static_cast<size_t>(i)] = 0.45f * std::sin(kTwoPi * 140.0f * t);
            bufR[static_cast<size_t>(i)] = 0.45f * std::cos(kTwoPi * 140.0f * t);
        }
        ReverbParams rp { 1.6f, 1.0f, 0.45f, 1.0f, -12.0f, 0.85f };
        rev.processBlock(bufL.data(), bufR.data(), kTotal, rp);
        float peak = 0.0f, rms = 0.0f;
        const bool ok = checkFiniteAndNonZero(bufL.data(), bufR.data(), kTotal, peak, rms) && peak < 6.0f;
        report("Abyssal FDN Reverb + Micro-Looper (Decay=1.0)", ok,
               "peak=" + std::to_string(peak) + " rms=" + std::to_string(rms));
    }

    // 8. Test ModulatorBank (Lorenz, Rossler, LFOs, Turing, Env) & ModulationMatrix
    {
        ModulatorBank mods;
        mods.prepare(kSampleRate);
        ModulationMatrix matrix;

        float minCx = 10.0f, maxCx = -10.0f;
        for (int b = 0; b < 300; ++b) {
            ModulatorParams mp;
            mp.chaosType = (b < 150) ? 0 : 1; // Lorenz then Rossler
            mp.chaosSpeed = 1.5f;
            mp.turingLock = 0.4f;
            mods.setMidiModInputs(0.6f, 0.3f, 0.5f);
            mods.process(mp, 256, 0.7f, 0.4f);
            matrix.evaluateBlock(mods);
            minCx = std::min(minCx, mods.getValue(ModSource::ChaosX));
            maxCx = std::max(maxCx, mods.getValue(ModSource::ChaosX));
        }

        const bool chaosOk = (maxCx - minCx) > 0.15f && std::isfinite(matrix.getTargetOffset(ModTarget::MorphX));
        report("Modulators (Lorenz/Rossler/LFO/Turing/Env/MPE)", chaosOk,
               "chaosX span=[" + std::to_string(minCx) + ", " + std::to_string(maxCx) + "]");

        // 8b. Verify full +/-100% modulation range & non-destructive drag-drop assignment
        {
            ModulationMatrix mRange;
            mRange.clearAll();
            const int slot = mRange.addOrUpdateRoute(ModSource::Lfo1, ModTarget::Flt1Cutoff, 1.0f);
            // Calling addRouteIfMissing on existing route must preserve 1.0f rather than resetting to 0.35f
            const int sameSlot = mRange.addRouteIfMissing(ModSource::Lfo1, ModTarget::Flt1Cutoff, 0.35f);
            auto routesAfter = mRange.getRoutesForTarget(ModTarget::Flt1Cutoff);
            const bool preserved = (slot >= 0 && sameSlot == slot && routesAfter.size() == 1
                                 && std::abs(routesAfter[0].depth - 1.0f) < 1.0e-5f);

            // Check applyModulation reaches full 0..1 span at +/-100%
            ModulatorBank unitBank;
            unitBank.prepare(kSampleRate);
            ModulatorParams mpMax;
            mpMax.lfo1Rate = 1.0f;
            mpMax.lfo1Shape = 0;
            // Tick sine LFO 1/4 cycle to +1.0: rate=1 Hz, 12000 samples @ 48 kHz
            unitBank.process(mpMax, 12000, 0.0f, 0.0f);
            mRange.evaluateBlock(unitBank);
            const juce::NormalisableRange<float> linRange(0.0f, 1.0f, 0.0f, 1.0f);
            const float posFull = mRange.applyModulation(0.0f, ModTarget::Flt1Cutoff, linRange);

            mRange.setSlotDepth(slot, -1.0f);
            mRange.evaluateBlock(unitBank);
            const float negFull = mRange.applyModulation(1.0f, ModTarget::Flt1Cutoff, linRange);

            report("ModulationMatrix Full +/-100% Range & Preserve Depth",
                   preserved && posFull > 0.99f && negFull < 0.01f,
                   "posFull=" + std::to_string(posFull) + " negFull=" + std::to_string(negFull));
        }
    }

    // 9. Full Scene I -> IV Morph Showcase Render -> build/monolith_showcase.wav
    {
        DummyApvtsHost host;
        state::SceneManager sceneMgr;
        sceneMgr.initFromApvts(host.apvts);

        MicrotonalTuning tuning;
        tuning.setPreset(3); // Dark Phrygian
        PolyDroneSynth synth;
        SpectralEngine spectral;
        TapeDegradation tape;
        DualFilterMatrix filters;
        AbyssalReverb reverb;
        ModulatorBank mods;
        ModulationMatrix matrix;

        synth.prepare(kSampleRate);
        spectral.prepare(kSampleRate);
        tape.prepare(kSampleRate);
        filters.prepare(kSampleRate);
        reverb.prepare(kSampleRate);
        mods.prepare(kSampleRate);

        constexpr int kSeconds = 6;
        constexpr int kTotalSamples = static_cast<int>(kSampleRate) * kSeconds;
        constexpr int kBlock = 128;

        juce::AudioBuffer<float> renderOut(2, kTotalSamples);
        renderOut.clear();

        const auto& orderIds = sceneMgr.getParamOrderIds();
        std::vector<float> sceneNorms(orderIds.size(), 0.0f);
        std::map<juce::String, int> idToSceneIdx;
        for (size_t i = 0; i < orderIds.size(); ++i)
            idToSceneIdx[orderIds[i]] = static_cast<int>(i);

        auto getVal = [&](const char* id, ModTarget tgt = ModTarget::None) -> float {
            auto* rp = host.apvts.getParameter(id);
            if (!rp) return 0.0f;
            const auto it = idToSceneIdx.find(id);
            const float norm = (it != idToSceneIdx.end()) ? sceneNorms[static_cast<size_t>(it->second)] : rp->getValue();
            if (tgt != ModTarget::None)
                return matrix.applyModulation(norm, tgt, rp->getNormalisableRange());
            return rp->convertFrom0to1(norm);
        };

        float prevPeak = 0.0f;
        for (int offset = 0; offset < kTotalSamples; offset += kBlock) {
            const int chunk = std::min(kBlock, kTotalSamples - offset);
            const float morphPos = 3.0f * (static_cast<float>(offset) / static_cast<float>(kTotalSamples));
            sceneMgr.evaluateMorphIfChanged(morphPos, sceneNorms);

            ModulatorParams mp;
            mp.lfo1Rate   = getVal(ParamID::lfo1Rate);
            mp.lfo1Shape  = static_cast<int>(std::round(getVal(ParamID::lfo1Shape)));
            mp.lfo2Rate   = getVal(ParamID::lfo2Rate);
            mp.lfo2Shape  = static_cast<int>(std::round(getVal(ParamID::lfo2Shape)));
            mp.chaosType  = static_cast<int>(std::round(getVal(ParamID::chaosType)));
            mp.chaosSpeed = getVal(ParamID::chaosSpeed);
            mp.turingRate = getVal(ParamID::turingRate);
            mp.turingLock = getVal(ParamID::turingLock);
            mp.turingSlew = getVal(ParamID::turingSlew);
            mp.envAttack  = getVal(ParamID::envAttack);
            mp.envRelease = getVal(ParamID::envRelease);
            mods.process(mp, chunk, prevPeak, 0.0f);
            matrix.evaluateBlock(mods);

            SynthControlState sc;
            sc.voiceMode = 1;
            sc.droneLatch = true;
            sc.droneRootNote = 36;
            sc.unisonDetuneCents = getVal(ParamID::unisonDetune, ModTarget::UnisonDetune);
            sc.stereoSpread = getVal(ParamID::stereoSpread, ModTarget::StereoSpread);
            sc.voiceParams.aAlgo = static_cast<int>(std::round(getVal(ParamID::aAlgo)));
            sc.voiceParams.aPitchSt = getVal(ParamID::aPitch, ModTarget::APitch);
            sc.voiceParams.aFineCents = getVal(ParamID::aFine, ModTarget::AFine);
            sc.voiceParams.aTone = getVal(ParamID::aTone, ModTarget::ATone);
            sc.voiceParams.aTexture = getVal(ParamID::aTexture, ModTarget::ATexture);
            sc.voiceParams.aLevel = getVal(ParamID::aLevel, ModTarget::ALevel);

            sc.voiceParams.bAlgo = static_cast<int>(std::round(getVal(ParamID::bAlgo)));
            sc.voiceParams.bPitchSt = getVal(ParamID::bPitch, ModTarget::BPitch);
            sc.voiceParams.bFineCents = getVal(ParamID::bFine, ModTarget::BFine);
            sc.voiceParams.bTone = getVal(ParamID::bTone, ModTarget::BTone);
            sc.voiceParams.bTexture = getVal(ParamID::bTexture, ModTarget::BTexture);
            sc.voiceParams.bLevel = getVal(ParamID::bLevel, ModTarget::BLevel);

            sc.voiceParams.morphX = getVal(ParamID::morphX, ModTarget::MorphX);
            sc.voiceParams.morphY = getVal(ParamID::morphY, ModTarget::MorphY);
            sc.voiceParams.morphMode = static_cast<int>(std::round(getVal(ParamID::morphMode)));
            sc.voiceParams.analogDrift = getVal(ParamID::analogDrift, ModTarget::AnalogDrift);
            sc.voiceParams.ampAttackSec = getVal(ParamID::ampAttack);
            sc.voiceParams.ampReleaseSec = getVal(ParamID::ampRelease);

            float* pL = renderOut.getWritePointer(0, offset);
            float* pR = renderOut.getWritePointer(1, offset);

            synth.renderBlock(sc, tuning, nullptr, nullptr, pL, pR, chunk);

            prevPeak = 0.0f;
            for (int i = 0; i < chunk; ++i)
                prevPeak = std::max({ prevPeak, std::abs(pL[i]), std::abs(pR[i]) });

            SpectralParams sp {
                true,
                getVal(ParamID::specFreeze) > 0.5f,
                getVal(ParamID::specSmear, ModTarget::SpecSmear),
                getVal(ParamID::specShift, ModTarget::SpecShift),
                getVal(ParamID::specTilt, ModTarget::SpecTilt),
                getVal(ParamID::specMix, ModTarget::SpecMix)
            };
            spectral.processBlock(pL, pR, chunk, sp);

            TapeParams tp {
                getVal(ParamID::tapeWow, ModTarget::TapeWow),
                getVal(ParamID::tapeWear, ModTarget::TapeWear),
                getVal(ParamID::tapeSat, ModTarget::TapeSat),
                getVal(ParamID::tapeDecimate, ModTarget::TapeDecimate)
            };
            tape.processBlock(pL, pR, chunk, tp);

            FilterMatrixParams fp {
                static_cast<int>(std::round(getVal(ParamID::fltTopology))),
                static_cast<int>(std::round(getVal(ParamID::flt1Type))),
                getVal(ParamID::flt1Cutoff, ModTarget::Flt1Cutoff),
                getVal(ParamID::flt1Res, ModTarget::Flt1Res),
                static_cast<int>(std::round(getVal(ParamID::flt2Type))),
                getVal(ParamID::flt2Cutoff, ModTarget::Flt2Cutoff),
                getVal(ParamID::flt2Res, ModTarget::Flt2Res),
                getVal(ParamID::fltDrive, ModTarget::FltDrive)
            };
            filters.processBlock(pL, pR, chunk, fp);

            ReverbParams rp {
                getVal(ParamID::revSize, ModTarget::RevSize),
                getVal(ParamID::revDecay, ModTarget::RevDecay),
                getVal(ParamID::revDamp, ModTarget::RevDamp),
                getVal(ParamID::revShimmer, ModTarget::RevShimmer),
                loopPitchSemitones(static_cast<int>(std::round(getVal(ParamID::revLoopPitch)))),
                getVal(ParamID::revMix, ModTarget::RevMix)
            };
            reverb.processBlock(pL, pR, chunk, rp);

            for (int i = 0; i < chunk; ++i) {
                pL[i] = softLimit(pL[i] * 0.75f, 0.96f);
                pR[i] = softLimit(pR[i] * 0.75f, 0.96f);
            }
        }

        float peak = 0.0f, rms = 0.0f;
        const bool audioOk = checkFiniteAndNonZero(
            renderOut.getReadPointer(0), renderOut.getReadPointer(1), kTotalSamples, peak, rms);

        const juce::File wavFile(juce::String(MONOLITH_BUILD_DIR) + "/monolith_showcase.wav");
        wavFile.deleteFile();
        juce::WavAudioFormat wavFmt;
        bool wavOk = false;
        if (auto stream = std::unique_ptr<juce::FileOutputStream>(wavFile.createOutputStream())) {
            if (auto writer = std::unique_ptr<juce::AudioFormatWriter>(
                    wavFmt.createWriterFor(stream.release(), kSampleRate, 2, 24, {}, 0))) {
                wavOk = writer->writeFromAudioSampleBuffer(renderOut, 0, kTotalSamples);
            }
        }

        report("Scene I->IV Morph Showcase Render + WAV Export", audioOk && wavOk,
               "peak=" + std::to_string(peak) + " rms=" + std::to_string(rms) + " file=" + wavFile.getFullPathName().toStdString());
    }

    // 10. Section Bypass & Real-Time CPU Benchmark (4.0s @ 48 kHz in 64-sample blocks)
    {
        MicrotonalTuning tuning;
        PolyDroneSynth synth;
        SpectralEngine spectral;
        TapeDegradation tape;
        DualFilterMatrix filters;
        AbyssalReverb reverb;
        ModulatorBank mods;
        ModulationMatrix matrix;

        synth.prepare(kSampleRate);
        spectral.prepare(kSampleRate);
        tape.prepare(kSampleRate);
        filters.prepare(kSampleRate);
        reverb.prepare(kSampleRate);
        mods.prepare(kSampleRate);

        constexpr int kTestN = 4096;
        std::vector<float> l(kTestN), r(kTestN);
        SynthControlState sc;
        sc.voiceMode = 1;
        sc.droneLatch = true;
        sc.droneRootNote = 36;
        sc.voiceParams.aEnabled = true;
        sc.voiceParams.bEnabled = false;
        sc.voiceParams.aAlgo = 1; // 8-voice Saw Swarm
        sc.voiceParams.bAlgo = 10;
        sc.voiceParams.morphX = 0.9f; // Even with morphX near B, solo A must be audible!
        synth.renderBlock(sc, tuning, nullptr, nullptr, l.data(), r.data(), kTestN);
        float pA = 0.0f, rmsA = 0.0f;
        const bool soloAOk = checkFiniteAndNonZero(l.data(), r.data(), kTestN, pA, rmsA);

        sc.voiceParams.aEnabled = false;
        sc.voiceParams.bEnabled = false;
        synth.renderBlock(sc, tuning, nullptr, nullptr, l.data(), r.data(), kTestN);
        // Allow 10 ms click-free power fade-out (~480 samples @ 48 kHz), then verify exact silence
        float maxMute = 0.0f;
        for (int i = 1024; i < kTestN; ++i)
            maxMute = std::max({ maxMute, std::abs(l[static_cast<size_t>(i)]), std::abs(r[static_cast<size_t>(i)]) });
        report("Section Bypass (Solo A + Both Off Silence)", soloAOk && maxMute == 0.0f,
               "soloAPeak=" + std::to_string(pA) + " bothOffMax=" + std::to_string(maxMute));

        // 10b. Dynamic FX Order Packing + Non-Commutativity Check
        {
            const std::array<int, 4> customOrd { 3, 2, 1, 0 };
            const std::array<int, 4> badDup { 0, 0, 1, 2 };
            const std::array<int, 4> badOob { 0, 1, 2, 9 };
            const bool packOk = isValidFxOrder(customOrd)
                             && (unpackFxOrder(packFxOrder(customOrd)) == customOrd)
                             && !isValidFxOrder(badDup)
                             && !isValidFxOrder(badOob)
                             && (unpackFxOrder(packFxOrder(badOob)) == kDefaultFxOrder);

            constexpr int kOrdN = 4096;
            std::vector<float> l1(kOrdN), r1(kOrdN), l2(kOrdN), r2(kOrdN);
            for (int i = 0; i < kOrdN; ++i) {
                const float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
                const float burst = (i < 1024)
                    ? (0.5f * std::sin(kTwoPi * 220.0f * t) + 0.35f * std::sin(kTwoPi * 3520.0f * t))
                    : 0.0f;
                l1[static_cast<size_t>(i)] = l2[static_cast<size_t>(i)] = burst;
                r1[static_cast<size_t>(i)] = r2[static_cast<size_t>(i)] = burst * 0.8f;
            }

            DualFilterMatrix fA, fB;
            AbyssalReverb rA, rB;
            fA.prepare(kSampleRate); fB.prepare(kSampleRate);
            rA.prepare(kSampleRate); rB.prepare(kSampleRate);
            FilterMatrixParams fpOrd { 0, 0, 420.0f, 0.55f, 0, 420.0f, 0.45f, 0.35f };
            ReverbParams rpOrd { 1.1f, 0.78f, 0.30f, 0.65f, 12.0f, 0.70f };

            // Order 1: Filter -> Reverb (+12 st shimmer creates highs AFTER LP)
            fA.processBlock(l1.data(), r1.data(), kOrdN, fpOrd);
            rA.processBlock(l1.data(), r1.data(), kOrdN, rpOrd);

            // Order 2: Reverb -> Filter (LP 420 Hz attenuates shimmer highs AFTER reverb)
            rB.processBlock(l2.data(), r2.data(), kOrdN, rpOrd);
            fB.processBlock(l2.data(), r2.data(), kOrdN, fpOrd);

            float p1 = 0.0f, rms1 = 0.0f, p2 = 0.0f, rms2 = 0.0f;
            const bool finOk = checkFiniteAndNonZero(l1.data(), r1.data(), kOrdN, p1, rms1)
                            && checkFiniteAndNonZero(l2.data(), r2.data(), kOrdN, p2, rms2);
            double diffSq = 0.0;
            for (int i = 0; i < kOrdN; ++i) {
                const double dL = static_cast<double>(l1[static_cast<size_t>(i)]) - l2[static_cast<size_t>(i)];
                const double dR = static_cast<double>(r1[static_cast<size_t>(i)]) - r2[static_cast<size_t>(i)];
                diffSq += dL * dL + dR * dR;
            }
            const float diffRms = static_cast<float>(std::sqrt(diffSq / static_cast<double>(kOrdN * 2)));
            report("FX Reordering Packing + Filter/Reverb Non-Commutativity",
                   packOk && finOk && diffRms > 0.005f,
                   "diffRms=" + std::to_string(diffRms));
        }

        // Full-load 4-second real-time CPU benchmark (64-sample slices, all stages active)
        synth.reset();
        sc.voiceParams.aEnabled = true;
        sc.voiceParams.bEnabled = true;
        sc.voiceParams.aAlgo = 0;
        sc.voiceParams.bAlgo = 10;
        sc.voiceParams.morphX = 0.5f;
        sc.voiceParams.morphY = 0.75f;
        sc.voiceParams.morphMode = 0;

        constexpr int kBenchSamples = static_cast<int>(kSampleRate * 4.0);
        constexpr int kChunk = 64;
        std::array<float, kChunk> bL {}, bR {};
        ModulatorParams mp;
        SpectralParams sp { true, false, 0.5f, 0.0f, -0.15f, 0.45f };
        TapeParams tp { 0.25f, 0.15f, 0.30f, 0.05f };
        FilterMatrixParams fp { 0, 0, 1800.0f, 0.35f, 1, 780.0f, 0.40f, 0.25f };
        ReverbParams rp { 1.15f, 0.80f, 0.55f, 0.35f, -12.0f, 0.45f };
        WaterfallFifo wf;

        const auto t0 = std::chrono::steady_clock::now();
        float sink = 0.0f;
        for (int off = 0; off < kBenchSamples; off += kChunk) {
            mods.process(mp, kChunk, sink, 0.0f);
            matrix.evaluateBlock(mods);
            synth.renderBlock(sc, tuning, nullptr, nullptr, bL.data(), bR.data(), kChunk);
            spectral.processBlock(bL.data(), bR.data(), kChunk, sp, &wf);
            tape.processBlock(bL.data(), bR.data(), kChunk, tp);
            filters.processBlock(bL.data(), bR.data(), kChunk, fp);
            reverb.processBlock(bL.data(), bR.data(), kChunk, rp);
            sink = std::abs(bL[0]);
        }
        const auto t1 = std::chrono::steady_clock::now();
        const double elapsedMs = std::chrono::duration<double, std::milli>(t1 - t0).count();
        const double rtCpuPct = 100.0 * elapsedMs / 4000.0;

        report("Full-Engine 4s Benchmark (All 7 Stages)", isFiniteIeee(sink) && rtCpuPct < 100.0,
               "elapsedMs=" + std::to_string(elapsedMs) + " singleCoreCpu=" + std::to_string(rtCpuPct) + "%");

        // Lightened-mode 4s benchmark (Engine A + DualFilter + AbyssalReverb, bypassing Engine B / Spectral / Tape)
        synth.reset();
        sc.voiceParams.bEnabled = false;
        sp.enabled = false;
        const auto t2 = std::chrono::steady_clock::now();
        float lightSink = 0.0f;
        for (int off = 0; off < kBenchSamples; off += kChunk) {
            mods.process(mp, kChunk, lightSink, 0.0f);
            matrix.evaluateBlock(mods);
            synth.renderBlock(sc, tuning, nullptr, nullptr, bL.data(), bR.data(), kChunk);
            spectral.processBlock(bL.data(), bR.data(), kChunk, sp, &wf);
            filters.processBlock(bL.data(), bR.data(), kChunk, fp);
            reverb.processBlock(bL.data(), bR.data(), kChunk, rp);
            lightSink = std::abs(bL[0]);
        }
        const auto t3 = std::chrono::steady_clock::now();
        const double lightMs = std::chrono::duration<double, std::milli>(t3 - t2).count();
        const double lightCpuPct = 100.0 * lightMs / 4000.0;
        report("Lightened 4s Benchmark (Eng A + Flt + Rev)", isFiniteIeee(lightSink) && lightCpuPct < 100.0,
               "elapsedMs=" + std::to_string(lightMs) + " singleCoreCpu=" + std::to_string(lightCpuPct) + "%");
    }

    std::cout << "\nTotal failures: " << failures << "\n";
    return failures == 0 ? 0 : 1;
}
