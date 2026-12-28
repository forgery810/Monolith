#pragma once

#include <JuceHeader.h>
#include "Parameters.h"
#include "DSP/MicrotonalTuning.h"
#include "DSP/PolyDroneSynth.h"
#include "DSP/SpectralEngine.h"
#include "DSP/TapeDegradation.h"
#include "DSP/DualFilterMatrix.h"
#include "DSP/AbyssalReverb.h"
#include "DSP/SafetyLimiter.h"
#include "DSP/Modulators.h"
#include "DSP/ModulationMatrix.h"
#include "State/SceneManager.h"

#include <array>
#include <atomic>
#include <vector>

namespace monolith {

struct ScopeSamplePair {
    float l = 0.0f;
    float r = 0.0f;
};

class ScopeFifo {
public:
    static constexpr int kCapacity = 4096;

    void push(const float* left, const float* right, int numSamples) noexcept {
        if (numSamples <= 0)
            return;
        int start1, size1, start2, size2;
        fifo.prepareToWrite(numSamples, start1, size1, start2, size2);
        for (int i = 0; i < size1; ++i)
            buffer[static_cast<size_t>(start1 + i)] = { left[i], right[i] };
        for (int i = 0; i < size2; ++i)
            buffer[static_cast<size_t>(start2 + i)] = { left[size1 + i], right[size1 + i] };
        fifo.finishedWrite(size1 + size2);
    }

    int popAvailable(std::vector<ScopeSamplePair>& out, int maxToPop = 1024) {
        out.clear();
        const int ready = std::min(fifo.getNumReady(), maxToPop);
        if (ready <= 0)
            return 0;

        int start1, size1, start2, size2;
        fifo.prepareToRead(ready, start1, size1, start2, size2);
        out.reserve(static_cast<size_t>(size1 + size2));
        for (int i = 0; i < size1; ++i)
            out.push_back(buffer[static_cast<size_t>(start1 + i)]);
        for (int i = 0; i < size2; ++i)
            out.push_back(buffer[static_cast<size_t>(start2 + i)]);
        fifo.finishedRead(size1 + size2);
        return size1 + size2;
    }

private:
    juce::AbstractFifo fifo { kCapacity };
    std::array<ScopeSamplePair, kCapacity> buffer {};
};

class MonolithAudioProcessor : public juce::AudioProcessor,
                               public juce::VST3ClientExtensions,
                               private juce::AsyncUpdater {
public:
    MonolithAudioProcessor();
    ~MonolithAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    // Synth reports input bus 0 as Vst::kAux; FX reports input bus 0 as Vst::kMain
#if JucePlugin_IsSynth
    bool getPluginHasMainInput() const override { return false; }
#else
    bool getPluginHasMainInput() const override { return true; }
#endif
    juce::VST3ClientExtensions* getVST3ClientExtensions() override { return this; }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }

    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override { return 4; }
    int getCurrentProgram() override { return currentProgramIdx; }
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String& newName) override;

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getApvts() noexcept { return apvts; }
    const juce::AudioProcessorValueTreeState& getApvts() const noexcept { return apvts; }
    juce::UndoManager& getUndoManager() noexcept { return undoManager; }

    struct PresetEntry {
        juce::String name;
        bool isFactory = false;
        int factoryId = -1;
        juce::File file;
    };

    juce::File getUserPresetDirectory() const;
    std::vector<PresetEntry> getPresetList() const;
    juce::String getCurrentPresetName() const { return currentPresetName; }
    void loadFactoryPreset(int factoryId);
    bool saveUserPreset(const juce::File& file);
    bool loadUserPreset(const juce::File& file);

    void triggerPanic();

    dsp::MicrotonalTuning& getTuning() noexcept { return tuning; }
    dsp::ModulatorBank& getModBank() noexcept { return modBank; }
    dsp::ModulationMatrix& getModMatrix() noexcept { return modMatrix; }
    state::SceneManager& getSceneManager() noexcept { return sceneManager; }

    ScopeFifo& getScopeFifo() noexcept { return scopeFifo; }
    dsp::WaterfallFifo& getWaterfallFifo() noexcept { return waterfallFifo; }

    uint32_t getActiveVoiceMask() const noexcept { return polySynth.getActiveVoiceMask(); }
    float getOutPeakL() const noexcept { return peakOutL.load(std::memory_order_relaxed); }
    float getOutPeakR() const noexcept { return peakOutR.load(std::memory_order_relaxed); }
    float getInPeak()   const noexcept { return peakIn.load(std::memory_order_relaxed); }

    void recallSceneImmediate(int sceneIndex);
    void captureSceneImmediate(int sceneIndex);

    int  getUiTheme() const noexcept { return uiThemeIndex.load(std::memory_order_relaxed); }
    void setUiTheme(int idx) noexcept { uiThemeIndex.store(std::max(0, std::min(4, idx)), std::memory_order_relaxed); }

    std::array<int, 4> getFxOrder() const noexcept {
        return unpackFxOrder(fxOrderPacked.load(std::memory_order_acquire));
    }
    void setFxOrder(const std::array<int, 4>& order) noexcept {
        if (isValidFxOrder(order))
            fxOrderPacked.store(packFxOrder(order), std::memory_order_release);
    }
    void resetFxOrder() noexcept { setFxOrder(kDefaultFxOrder); }

private:
    struct ParamHandle {
        juce::RangedAudioParameter* param = nullptr;
        std::atomic<float>* rawPtr = nullptr;
        int sceneIndex = -1;
        float lastSeenRaw = 0.0f;
    };

    struct CachedParams {
        ParamHandle voiceMode, droneLatch, droneRoot, unisonDetune, stereoSpread, analogDrift;
        ParamHandle ampAttack, ampRelease, tuningPreset, inputGain, masterGain;

        ParamHandle aEnabled, aAlgo, aPitch, aFine, aTone, aTexture, aLevel;
        ParamHandle bEnabled, bAlgo, bPitch, bFine, bTone, bTexture, bLevel;

        ParamHandle morphX, morphY, morphMode;

        ParamHandle specEnabled, specFreeze, specSmear, specShift, specTilt, specMix;

        ParamHandle tapeEnabled, tapeWow, tapeWear, tapeSat, tapeDecimate;

        ParamHandle fltEnabled, fltTopology, flt1Type, flt1Cutoff, flt1Res, flt2Type, flt2Cutoff, flt2Res, fltDrive;

        ParamHandle revEnabled, revSize, revDecay, revDamp, revShimmer, revLoopPitch, revMix;

        ParamHandle modEnabled;
        ParamHandle lfo1Rate, lfo1Shape, lfo2Rate, lfo2Shape;
        ParamHandle chaosType, chaosSpeed;
        ParamHandle turingRate, turingLock, turingSlew;
        ParamHandle envAttack, envRelease, envSource;

        ParamHandle sceneMorph;
    };

    void handleAsyncUpdate() override;
    void handleMidiEvent(const juce::MidiMessage& msg);
    void cacheParameterHandles();
    std::unique_ptr<juce::XmlElement> createStateXml();
    void applyStateXml(const juce::XmlElement& root);

    float getNorm(const ParamHandle& h) const noexcept;
    float getNatural(const ParamHandle& h) const noexcept;
    float getModulated(const ParamHandle& h, ModTarget tgt) const noexcept;
    int   getIntChoice(const ParamHandle& h) const noexcept;

    juce::UndoManager undoManager;
    juce::AudioProcessorValueTreeState apvts;

    // Subsystems
    dsp::MicrotonalTuning tuning;
    dsp::PolyDroneSynth   polySynth;
    dsp::SpectralEngine   spectralEngine;
    dsp::TapeDegradation  tapeDegradation;
    dsp::DualFilterMatrix dualFilter;
    dsp::AbyssalReverb    abyssalReverb;
    dsp::SafetyLimiter    safetyLimiter;
    dsp::ModulatorBank    modBank;
    dsp::ModulationMatrix modMatrix;
    state::SceneManager   sceneManager;

    // Telemetry FIFOs & atomics
    ScopeFifo scopeFifo;
    dsp::WaterfallFifo waterfallFifo;
    std::atomic<float> peakOutL { 0.0f };
    std::atomic<float> peakOutR { 0.0f };
    std::atomic<float> peakIn   { 0.0f };

    CachedParams cp;
    std::vector<ParamHandle*> sceneOrderedHandles;
    std::vector<float> sceneMorphedNorms;
    std::atomic<bool> sceneOverrideActive { false };
    std::atomic<bool> applyingSceneFromMsg { false };

    float lastSynthPeak = 0.0f;
    float midiAftertouch = 0.0f;
    float midiModWheel   = 0.0f;
    float midiSlideCC74  = 0.0f;
    int   lastTuningChoice = -1;
    int   currentProgramIdx = 0;
    std::atomic<int> uiThemeIndex { 0 };
    std::atomic<bool> panicRequested { false };
    juce::String currentPresetName { "Lab-09 Default" };

    std::atomic<uint32_t> fxOrderPacked { packFxOrder(kDefaultFxOrder) };
    uint32_t activeAudioFxOrder  = packFxOrder(kDefaultFxOrder);
    uint32_t pendingAudioFxOrder = packFxOrder(kDefaultFxOrder);
    int   reorderPhase = 0; // 0 = idle, 1 = fading down, 2 = fading up
    float reorderGain = 1.0f;
    float reorderFadeStep = 1.0f / 288.0f;

    struct FxBypassState {
        float gain = 1.0f;
        bool  seeded = false;
        bool  needsReset = false;
    };
    FxBypassState tapeBypass, fltBypass, revBypass;
    float fxBypassStep = 1.0f / 480.0f;

    dsp::OnePoleSmooth smoothMasterGain, smoothInputGain;
    bool gainSmoothersSeeded = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MonolithAudioProcessor)
};

} // namespace monolith
