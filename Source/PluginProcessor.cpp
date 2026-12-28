#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "DSP/DspUtils.h"

#include <algorithm>
#include <cmath>

namespace monolith {

MonolithAudioProcessor::MonolithAudioProcessor()
    : AudioProcessor(BusesProperties()
#if JucePlugin_IsSynth
                         .withInput("External In", juce::AudioChannelSet::stereo(), true)
#else
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
#endif
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, &undoManager, "MONOLITH_STATE", createParameterLayout())
{
    sceneManager.initFromApvts(apvts);
    cacheParameterHandles();
    sceneManager.recallScene(0, apvts);
    tuning.setPreset(0);
    undoManager.clearUndoHistory();
}

MonolithAudioProcessor::~MonolithAudioProcessor() {
    cancelPendingUpdate();
}

void MonolithAudioProcessor::cacheParameterHandles() {
    auto bind = [&](ParamHandle& h, const char* id) {
        h.param = apvts.getParameter(id);
        h.rawPtr = apvts.getRawParameterValue(id);
        h.sceneIndex = -1;
        h.lastSeenRaw = h.rawPtr ? h.rawPtr->load(std::memory_order_relaxed) : 0.0f;
    };

    bind(cp.voiceMode,    ParamID::voiceMode);
    bind(cp.droneLatch,   ParamID::droneLatch);
    bind(cp.droneRoot,    ParamID::droneRoot);
    bind(cp.unisonDetune, ParamID::unisonDetune);
    bind(cp.stereoSpread, ParamID::stereoSpread);
    bind(cp.analogDrift,  ParamID::analogDrift);
    bind(cp.ampAttack,    ParamID::ampAttack);
    bind(cp.ampRelease,   ParamID::ampRelease);
    bind(cp.tuningPreset, ParamID::tuningPreset);
    bind(cp.inputGain,    ParamID::inputGain);
    bind(cp.masterGain,   ParamID::masterGain);

    bind(cp.aEnabled, ParamID::aEnabled);
    bind(cp.aAlgo,    ParamID::aAlgo);
    bind(cp.aPitch,   ParamID::aPitch);
    bind(cp.aFine,    ParamID::aFine);
    bind(cp.aTone,    ParamID::aTone);
    bind(cp.aTexture, ParamID::aTexture);
    bind(cp.aLevel,   ParamID::aLevel);

    bind(cp.bEnabled, ParamID::bEnabled);
    bind(cp.bAlgo,    ParamID::bAlgo);
    bind(cp.bPitch,   ParamID::bPitch);
    bind(cp.bFine,    ParamID::bFine);
    bind(cp.bTone,    ParamID::bTone);
    bind(cp.bTexture, ParamID::bTexture);
    bind(cp.bLevel,   ParamID::bLevel);

    bind(cp.morphX,    ParamID::morphX);
    bind(cp.morphY,    ParamID::morphY);
    bind(cp.morphMode, ParamID::morphMode);

    bind(cp.specEnabled, ParamID::specEnabled);
    bind(cp.specFreeze,  ParamID::specFreeze);
    bind(cp.specSmear,   ParamID::specSmear);
    bind(cp.specShift,   ParamID::specShift);
    bind(cp.specTilt,    ParamID::specTilt);
    bind(cp.specMix,     ParamID::specMix);

    bind(cp.tapeEnabled,  ParamID::tapeEnabled);
    bind(cp.tapeWow,      ParamID::tapeWow);
    bind(cp.tapeWear,     ParamID::tapeWear);
    bind(cp.tapeSat,      ParamID::tapeSat);
    bind(cp.tapeDecimate, ParamID::tapeDecimate);

    bind(cp.fltEnabled,  ParamID::fltEnabled);
    bind(cp.fltTopology, ParamID::fltTopology);
    bind(cp.flt1Type,    ParamID::flt1Type);
    bind(cp.flt1Cutoff,  ParamID::flt1Cutoff);
    bind(cp.flt1Res,     ParamID::flt1Res);
    bind(cp.flt2Type,    ParamID::flt2Type);
    bind(cp.flt2Cutoff,  ParamID::flt2Cutoff);
    bind(cp.flt2Res,     ParamID::flt2Res);
    bind(cp.fltDrive,    ParamID::fltDrive);

    bind(cp.revEnabled,   ParamID::revEnabled);
    bind(cp.revSize,      ParamID::revSize);
    bind(cp.revDecay,     ParamID::revDecay);
    bind(cp.revDamp,      ParamID::revDamp);
    bind(cp.revShimmer,   ParamID::revShimmer);
    bind(cp.revLoopPitch, ParamID::revLoopPitch);
    bind(cp.revMix,       ParamID::revMix);

    bind(cp.modEnabled, ParamID::modEnabled);
    bind(cp.lfo1Rate,   ParamID::lfo1Rate);
    bind(cp.lfo1Shape,  ParamID::lfo1Shape);
    bind(cp.lfo2Rate,   ParamID::lfo2Rate);
    bind(cp.lfo2Shape,  ParamID::lfo2Shape);
    bind(cp.chaosType,  ParamID::chaosType);
    bind(cp.chaosSpeed, ParamID::chaosSpeed);
    bind(cp.turingRate, ParamID::turingRate);
    bind(cp.turingLock, ParamID::turingLock);
    bind(cp.turingSlew, ParamID::turingSlew);
    bind(cp.envAttack,  ParamID::envAttack);
    bind(cp.envRelease, ParamID::envRelease);
    bind(cp.envSource,  ParamID::envSource);

    bind(cp.sceneMorph, ParamID::sceneMorph);

    std::array<std::pair<const char*, ParamHandle*>, 55> allHandles {{
        { ParamID::unisonDetune, &cp.unisonDetune },
        { ParamID::stereoSpread, &cp.stereoSpread },
        { ParamID::analogDrift,  &cp.analogDrift },
        { ParamID::ampAttack,    &cp.ampAttack },
        { ParamID::ampRelease,   &cp.ampRelease },
        { ParamID::aAlgo,        &cp.aAlgo },
        { ParamID::aPitch,       &cp.aPitch },
        { ParamID::aFine,        &cp.aFine },
        { ParamID::aTone,        &cp.aTone },
        { ParamID::aTexture,     &cp.aTexture },
        { ParamID::aLevel,       &cp.aLevel },
        { ParamID::bAlgo,        &cp.bAlgo },
        { ParamID::bPitch,       &cp.bPitch },
        { ParamID::bFine,        &cp.bFine },
        { ParamID::bTone,        &cp.bTone },
        { ParamID::bTexture,     &cp.bTexture },
        { ParamID::bLevel,       &cp.bLevel },
        { ParamID::morphX,       &cp.morphX },
        { ParamID::morphY,       &cp.morphY },
        { ParamID::morphMode,    &cp.morphMode },
        { ParamID::specFreeze,   &cp.specFreeze },
        { ParamID::specSmear,    &cp.specSmear },
        { ParamID::specShift,    &cp.specShift },
        { ParamID::specTilt,     &cp.specTilt },
        { ParamID::specMix,      &cp.specMix },
        { ParamID::tapeWow,      &cp.tapeWow },
        { ParamID::tapeWear,     &cp.tapeWear },
        { ParamID::tapeSat,      &cp.tapeSat },
        { ParamID::tapeDecimate, &cp.tapeDecimate },
        { ParamID::fltTopology,  &cp.fltTopology },
        { ParamID::flt1Type,     &cp.flt1Type },
        { ParamID::flt1Cutoff,   &cp.flt1Cutoff },
        { ParamID::flt1Res,      &cp.flt1Res },
        { ParamID::flt2Type,     &cp.flt2Type },
        { ParamID::flt2Cutoff,   &cp.flt2Cutoff },
        { ParamID::flt2Res,      &cp.flt2Res },
        { ParamID::fltDrive,     &cp.fltDrive },
        { ParamID::revSize,      &cp.revSize },
        { ParamID::revDecay,     &cp.revDecay },
        { ParamID::revDamp,      &cp.revDamp },
        { ParamID::revShimmer,   &cp.revShimmer },
        { ParamID::revLoopPitch, &cp.revLoopPitch },
        { ParamID::revMix,       &cp.revMix },
        { ParamID::lfo1Rate,     &cp.lfo1Rate },
        { ParamID::lfo1Shape,    &cp.lfo1Shape },
        { ParamID::lfo2Rate,     &cp.lfo2Rate },
        { ParamID::lfo2Shape,    &cp.lfo2Shape },
        { ParamID::chaosType,    &cp.chaosType },
        { ParamID::chaosSpeed,   &cp.chaosSpeed },
        { ParamID::turingRate,   &cp.turingRate },
        { ParamID::turingLock,   &cp.turingLock },
        { ParamID::turingSlew,   &cp.turingSlew },
        { ParamID::envAttack,    &cp.envAttack },
        { ParamID::envRelease,   &cp.envRelease },
        { ParamID::envSource,    &cp.envSource }
    }};

    const auto& orderIds = sceneManager.getParamOrderIds();
    sceneOrderedHandles.clear();
    sceneOrderedHandles.resize(orderIds.size(), nullptr);
    sceneMorphedNorms.assign(orderIds.size(), 0.0f);

    for (size_t i = 0; i < orderIds.size(); ++i) {
        for (auto& pair : allHandles) {
            if (orderIds[i] == pair.first) {
                pair.second->sceneIndex = static_cast<int>(i);
                sceneOrderedHandles[i] = pair.second;
                if (pair.second->param)
                    sceneMorphedNorms[i] = pair.second->param->getValue();
                break;
            }
        }
    }
}

float MonolithAudioProcessor::getNorm(const ParamHandle& h) const noexcept {
    if (sceneOverrideActive.load(std::memory_order_acquire) &&
        h.sceneIndex >= 0 &&
        h.sceneIndex < static_cast<int>(sceneMorphedNorms.size())) {
        return dsp::clamp01(sceneMorphedNorms[static_cast<size_t>(h.sceneIndex)]);
    }
    if (h.param && h.rawPtr) {
        const float raw = h.rawPtr->load(std::memory_order_relaxed);
        if (!dsp::isFiniteBits(raw))
            return dsp::clamp01(h.param->getDefaultValue());
        return dsp::clamp01(h.param->convertTo0to1(raw));
    }
    return 0.0f;
}

float MonolithAudioProcessor::getNatural(const ParamHandle& h) const noexcept {
    if (sceneOverrideActive.load(std::memory_order_acquire) &&
        h.sceneIndex >= 0 &&
        h.sceneIndex < static_cast<int>(sceneMorphedNorms.size()) &&
        h.param) {
        return h.param->convertFrom0to1(dsp::clamp01(sceneMorphedNorms[static_cast<size_t>(h.sceneIndex)]));
    }
    if (h.rawPtr) {
        const float raw = h.rawPtr->load(std::memory_order_relaxed);
        if (h.param) {
            if (!dsp::isFiniteBits(raw))
                return h.param->convertFrom0to1(dsp::clamp01(h.param->getDefaultValue()));
            const auto& rng = h.param->getNormalisableRange();
            return dsp::clampf(raw, rng.start, rng.end);
        }
        return dsp::sanitizeFinite(raw);
    }
    return 0.0f;
}

float MonolithAudioProcessor::getModulated(const ParamHandle& h, ModTarget tgt) const noexcept {
    if (!h.param)
        return 0.0f;
    const float baseNorm = getNorm(h);
    return modMatrix.applyModulation(baseNorm, tgt, h.param->getNormalisableRange());
}

int MonolithAudioProcessor::getIntChoice(const ParamHandle& h) const noexcept {
    return static_cast<int>(std::round(getNatural(h)));
}

void MonolithAudioProcessor::prepareToPlay(double sampleRate, int /*samplesPerBlock*/) {
    const double safeSr = dsp::isFiniteDouble(sampleRate) ? std::max(8000.0, sampleRate) : 48000.0;
    polySynth.prepare(safeSr);
    spectralEngine.prepare(safeSr);
    tapeDegradation.prepare(safeSr);
    dualFilter.prepare(safeSr);
    abyssalReverb.prepare(safeSr);
    safetyLimiter.prepare(safeSr);
    modBank.prepare(safeSr);

    setLatencySamples(spectralEngine.getLatencySamples() + safetyLimiter.getLatencySamples());
    lastSynthPeak = 0.0f;

    activeAudioFxOrder  = fxOrderPacked.load(std::memory_order_acquire);
    pendingAudioFxOrder = activeAudioFxOrder;
    reorderPhase        = 0;
    reorderGain         = 1.0f;
    reorderFadeStep     = 1.0f / std::max(64.0f, static_cast<float>(safeSr * 0.006));

    tapeBypass          = FxBypassState{};
    fltBypass           = FxBypassState{};
    revBypass           = FxBypassState{};
    fxBypassStep        = 1.0f / std::max(64.0f, static_cast<float>(safeSr * 0.010));

    smoothMasterGain.setTimeMs(14.0f, safeSr);
    smoothInputGain.setTimeMs(14.0f, safeSr);
    gainSmoothersSeeded = false;
}

void MonolithAudioProcessor::releaseResources() {
}

bool MonolithAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    const auto& inSet = layouts.getMainInputChannelSet();
    return inSet == juce::AudioChannelSet::disabled()
        || inSet == juce::AudioChannelSet::mono()
        || inSet == juce::AudioChannelSet::stereo();
}

void MonolithAudioProcessor::handleMidiEvent(const juce::MidiMessage& msg) {
    if (msg.isNoteOn()) {
        polySynth.handleNoteOn(msg.getChannel(), msg.getNoteNumber(), msg.getFloatVelocity());
    } else if (msg.isNoteOff()) {
        polySynth.handleNoteOff(msg.getChannel(), msg.getNoteNumber());
    } else if (msg.isPitchWheel()) {
        polySynth.handlePitchBend(msg.getChannel(), msg.getPitchWheelValue());
    } else if (msg.isChannelPressure()) {
        const float p = static_cast<float>(msg.getChannelPressureValue()) / 127.0f;
        midiAftertouch = p;
        polySynth.handleChannelPressure(msg.getChannel(), p);
    } else if (msg.isAftertouch()) {
        const float p = static_cast<float>(msg.getAfterTouchValue()) / 127.0f;
        midiAftertouch = p;
        polySynth.handleChannelPressure(msg.getChannel(), p);
    } else if (msg.isController()) {
        const int cc = msg.getControllerNumber();
        const float val = static_cast<float>(msg.getControllerValue()) / 127.0f;
        if (cc == 64) {
            polySynth.handleSustainPedal(msg.getControllerValue() >= 64);
        } else if (cc == 1) {
            midiModWheel = val;
        } else if (cc == 74) {
            midiSlideCC74 = val;
            polySynth.handleSlideCC74(msg.getChannel(), val);
        } else if (cc == 120 || cc == 123) {
            polySynth.allNotesOff();
        }
    } else if (msg.isAllNotesOff() || msg.isAllSoundOff()) {
        polySynth.allNotesOff();
    }
}

void MonolithAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) {
    juce::ScopedNoDenormals noDenormals;

    const bool hasInBus = (getBus(true, 0) != nullptr && getBus(true, 0)->isEnabled());
    auto mainIn  = hasInBus ? getBusBuffer(buffer, true, 0) : juce::AudioBuffer<float>();
    auto mainOut = getBusBuffer(buffer, false, 0);

    const int numSamples = buffer.getNumSamples();
    if (numSamples <= 0 || mainOut.getNumChannels() < 2)
        return;

    if (panicRequested.exchange(false, std::memory_order_acq_rel)) {
        polySynth.reset();
        spectralEngine.reset();
        tapeDegradation.reset();
        dualFilter.reset();
        abyssalReverb.reset();
        safetyLimiter.reset();
        tapeBypass = FxBypassState{};
        fltBypass  = FxBypassState{};
        revBypass  = FxBypassState{};
        gainSmoothersSeeded = false;
        mainOut.clear();
        peakOutL.store(0.0f, std::memory_order_relaxed);
        peakOutR.store(0.0f, std::memory_order_relaxed);
        peakIn.store(0.0f, std::memory_order_relaxed);
        return;
    }

    // Sync microtonal preset changes if selected via DAW/UI
    const int tuningChoice = getIntChoice(cp.tuningPreset);
    if (tuningChoice != lastTuningChoice) {
        lastTuningChoice = tuningChoice;
        if (tuningChoice != 6) // 6 = Custom (.scl/.kbm), preserved when loaded
            tuning.setPreset(tuningChoice);
    }

    // Check if scene_morph moved (either DAW automation or Scene bar)
    const float sceneMorphVal = cp.sceneMorph.rawPtr
        ? cp.sceneMorph.rawPtr->load(std::memory_order_relaxed)
        : 0.0f;

    if (sceneManager.evaluateMorphIfChanged(sceneMorphVal, sceneMorphedNorms)) {
        sceneOverrideActive.store(true, std::memory_order_release);
        triggerAsyncUpdate();
    } else if (sceneOverrideActive.load(std::memory_order_acquire) &&
               !applyingSceneFromMsg.load(std::memory_order_acquire)) {
        // Detect if user manually turned a knob while sceneOverrideActive was still settling
        for (auto* h : sceneOrderedHandles) {
            if (h && h->rawPtr) {
                const float cur = h->rawPtr->load(std::memory_order_relaxed);
                if (std::abs(cur - h->lastSeenRaw) > 1.0e-4f) {
                    sceneOverrideActive.store(false, std::memory_order_release);
                    break;
                }
            }
        }
    }
    for (auto* h : sceneOrderedHandles) {
        if (h && h->rawPtr)
            h->lastSeenRaw = h->rawPtr->load(std::memory_order_relaxed);
    }

    const int inChannels = mainIn.getNumChannels();
    const float* inPtrL = inChannels >= 1 ? mainIn.getReadPointer(0) : nullptr;
    const float* inPtrR = inChannels >= 2 ? mainIn.getReadPointer(1) : inPtrL;

    float* outL = mainOut.getWritePointer(0);
    float* outR = mainOut.getWritePointer(1);

    const float targetInGain = dsp::dbToGain(getNatural(cp.inputGain));
    const float targetMasterGain = dsp::dbToGain(getNatural(cp.masterGain));
    if (!gainSmoothersSeeded) {
        smoothInputGain.reset(targetInGain);
        smoothMasterGain.reset(targetMasterGain);
        gainSmoothersSeeded = true;
    }

    float blockOutPeakL = 0.0f;
    float blockOutPeakR = 0.0f;
    float blockInPeak   = 0.0f;

    auto midiIt = midiMessages.begin();
    const auto midiEnd = midiMessages.end();

    constexpr int kSubChunk = 64;
    std::array<float, kSubChunk> extL {};
    std::array<float, kSubChunk> extR {};

    polySynth.setVoiceMode(getIntChoice(cp.voiceMode), getNatural(cp.droneLatch) > 0.5f);

    for (int offset = 0; offset < numSamples; offset += kSubChunk) {
        const int chunk = std::min(kSubChunk, numSamples - offset);

        // Process MIDI events falling inside this sub-block
        while (midiIt != midiEnd && (*midiIt).samplePosition < offset + chunk) {
            handleMidiEvent((*midiIt).getMessage());
            ++midiIt;
        }

        // Copy external input slice before overwriting mainOut (safe if input/output share buffers)
        float chunkExtPeak = 0.0f;
        for (int s = 0; s < chunk; ++s) {
            const int idx = offset + s;
            const float curInGain = dsp::clampf(smoothInputGain.process(targetInGain), 0.0f, 16.0f);
            const float l = inPtrL ? dsp::sanitizeState(inPtrL[idx] * curInGain, 16.0f) : 0.0f;
            const float r = inPtrR ? dsp::sanitizeState(inPtrR[idx] * curInGain, 16.0f) : 0.0f;
            extL[static_cast<size_t>(s)] = l;
            extR[static_cast<size_t>(s)] = r;
            chunkExtPeak = std::max({ chunkExtPeak, std::abs(l), std::abs(r) });
        }
        blockInPeak = std::max(blockInPeak, chunkExtPeak);

        // 1. Tick Modulators & evaluate Modulation Matrix
        const bool modOn = getNatural(cp.modEnabled) > 0.5f;
        if (modOn) {
            dsp::ModulatorParams mp;
            mp.lfo1Rate   = getNatural(cp.lfo1Rate);
            mp.lfo1Shape  = getIntChoice(cp.lfo1Shape);
            mp.lfo2Rate   = getNatural(cp.lfo2Rate);
            mp.lfo2Shape  = getIntChoice(cp.lfo2Shape);
            mp.chaosType  = getIntChoice(cp.chaosType);
            mp.chaosSpeed = getNatural(cp.chaosSpeed);
            mp.turingRate = getNatural(cp.turingRate);
            mp.turingLock = getNatural(cp.turingLock);
            mp.turingSlew = getNatural(cp.turingSlew);
            mp.envAttack  = getNatural(cp.envAttack);
            mp.envRelease = getNatural(cp.envRelease);
            mp.envSource  = getIntChoice(cp.envSource);

            modBank.setMidiModInputs(midiAftertouch, midiModWheel, midiSlideCC74);
            modBank.process(mp, chunk, lastSynthPeak, chunkExtPeak);
            modMatrix.evaluateBlock(modBank);
        } else {
            modMatrix.clearOffsets();
        }

        // 2. Render Poly / Monolith Drone Synth
        dsp::SynthControlState sc;
        sc.voiceMode         = getIntChoice(cp.voiceMode);
        sc.droneLatch        = getNatural(cp.droneLatch) > 0.5f;
        sc.droneRootNote     = getIntChoice(cp.droneRoot);
        sc.unisonDetuneCents = getModulated(cp.unisonDetune, ModTarget::UnisonDetune);
        sc.stereoSpread      = getModulated(cp.stereoSpread, ModTarget::StereoSpread);

        auto& vp = sc.voiceParams;
        vp.aEnabled      = getNatural(cp.aEnabled) > 0.5f;
        vp.aAlgo         = getIntChoice(cp.aAlgo);
        vp.aPitchSt      = getModulated(cp.aPitch, ModTarget::APitch);
        vp.aFineCents    = getModulated(cp.aFine, ModTarget::AFine);
        vp.aTone         = getModulated(cp.aTone, ModTarget::ATone);
        vp.aTexture      = getModulated(cp.aTexture, ModTarget::ATexture);
        vp.aLevel        = getModulated(cp.aLevel, ModTarget::ALevel);

        vp.bEnabled      = getNatural(cp.bEnabled) > 0.5f;
        vp.bAlgo         = getIntChoice(cp.bAlgo);
        vp.bPitchSt      = getModulated(cp.bPitch, ModTarget::BPitch);
        vp.bFineCents    = getModulated(cp.bFine, ModTarget::BFine);
        vp.bTone         = getModulated(cp.bTone, ModTarget::BTone);
        vp.bTexture      = getModulated(cp.bTexture, ModTarget::BTexture);
        vp.bLevel        = getModulated(cp.bLevel, ModTarget::BLevel);

        vp.morphX        = getModulated(cp.morphX, ModTarget::MorphX);
        vp.morphY        = getModulated(cp.morphY, ModTarget::MorphY);
        vp.morphMode     = getIntChoice(cp.morphMode);
        vp.analogDrift   = getModulated(cp.analogDrift, ModTarget::AnalogDrift);
        vp.ampAttackSec  = getNatural(cp.ampAttack);
        vp.ampReleaseSec = getNatural(cp.ampRelease);

        float* chunkOutL = outL + offset;
        float* chunkOutR = outR + offset;

        polySynth.renderBlock(sc, tuning, extL.data(), extR.data(), chunkOutL, chunkOutR, chunk);

        float chunkSynthPeak = 0.0f;
        for (int s = 0; s < chunk; ++s)
            chunkSynthPeak = std::max({ chunkSynthPeak, std::abs(chunkOutL[s]), std::abs(chunkOutR[s]) });
        lastSynthPeak = chunkSynthPeak;

        // 3-6. Dynamic Reorderable Lower-Deck FX Chain (Spectral / Tape / Dual Filter / Abyssal Reverb)
        const uint32_t desiredOrder = fxOrderPacked.load(std::memory_order_acquire);
        if (desiredOrder != activeAudioFxOrder && desiredOrder != pendingAudioFxOrder) {
            pendingAudioFxOrder = desiredOrder;
            reorderPhase = 1;
        } else if (reorderPhase == 0 && desiredOrder != activeAudioFxOrder) {
            pendingAudioFxOrder = desiredOrder;
            reorderPhase = 1;
        }

        std::array<float, kSubChunk> dryFxL {};
        std::array<float, kSubChunk> dryFxR {};
        auto runWithBypassFade = [&](FxBypassState& st, bool enabled, auto&& resetFn, auto&& processFn) {
            if (!st.seeded) {
                st.gain = enabled ? 1.0f : 0.0f;
                st.needsReset = enabled;
                st.seeded = true;
            }
            if (!enabled && st.gain <= 0.0f) {
                if (st.needsReset) {
                    resetFn();
                    st.needsReset = false;
                }
                return;
            }
            if (enabled && st.gain >= 1.0f) {
                st.needsReset = true;
                processFn();
                return;
            }
            if (enabled && st.gain <= 0.0f && st.needsReset) {
                resetFn();
                st.needsReset = false;
            }
            for (int s = 0; s < chunk; ++s) {
                dryFxL[static_cast<size_t>(s)] = chunkOutL[s];
                dryFxR[static_cast<size_t>(s)] = chunkOutR[s];
            }
            processFn();
            st.needsReset = true;
            for (int s = 0; s < chunk; ++s) {
                if (enabled)
                    st.gain = std::min(1.0f, st.gain + fxBypassStep);
                else
                    st.gain = std::max(0.0f, st.gain - fxBypassStep);
                const float w = st.gain * st.gain * (3.0f - 2.0f * st.gain);
                chunkOutL[s] = dsp::lerpf(dryFxL[static_cast<size_t>(s)], chunkOutL[s], w);
                chunkOutR[s] = dsp::lerpf(dryFxR[static_cast<size_t>(s)], chunkOutR[s], w);
            }
            if (!enabled && st.gain <= 0.0f) {
                resetFn();
                st.needsReset = false;
            }
        };

        const auto fxOrder = unpackFxOrder(activeAudioFxOrder);
        for (int stageIdx : fxOrder) {
            switch (static_cast<FxStage>(stageIdx)) {
                case FxStage::Spectral: {
                    dsp::SpectralParams sp;
                    sp.enabled = getNatural(cp.specEnabled) > 0.5f;
                    sp.freeze  = getNatural(cp.specFreeze) > 0.5f;
                    sp.smear   = getModulated(cp.specSmear, ModTarget::SpecSmear);
                    sp.shiftSt = getModulated(cp.specShift, ModTarget::SpecShift);
                    sp.tilt    = getModulated(cp.specTilt, ModTarget::SpecTilt);
                    sp.mix     = getModulated(cp.specMix, ModTarget::SpecMix);
                    spectralEngine.processBlock(chunkOutL, chunkOutR, chunk, sp, &waterfallFifo);
                    break;
                }
                case FxStage::Tape: {
                    const bool on = getNatural(cp.tapeEnabled) > 0.5f;
                    runWithBypassFade(tapeBypass, on,
                        [&]() { tapeDegradation.reset(); },
                        [&]() {
                            dsp::TapeParams tp;
                            tp.wow      = getModulated(cp.tapeWow, ModTarget::TapeWow);
                            tp.wear     = getModulated(cp.tapeWear, ModTarget::TapeWear);
                            tp.sat      = getModulated(cp.tapeSat, ModTarget::TapeSat);
                            tp.decimate = getModulated(cp.tapeDecimate, ModTarget::TapeDecimate);
                            tapeDegradation.processBlock(chunkOutL, chunkOutR, chunk, tp);
                        });
                    break;
                }
                case FxStage::Filter: {
                    const bool on = getNatural(cp.fltEnabled) > 0.5f;
                    runWithBypassFade(fltBypass, on,
                        [&]() { dualFilter.reset(); },
                        [&]() {
                            dsp::FilterMatrixParams fp;
                            fp.topology   = getIntChoice(cp.fltTopology);
                            fp.flt1Type   = getIntChoice(cp.flt1Type);
                            fp.flt1Cutoff = getModulated(cp.flt1Cutoff, ModTarget::Flt1Cutoff);
                            fp.flt1Res    = getModulated(cp.flt1Res, ModTarget::Flt1Res);
                            fp.flt2Type   = getIntChoice(cp.flt2Type);
                            fp.flt2Cutoff = getModulated(cp.flt2Cutoff, ModTarget::Flt2Cutoff);
                            fp.flt2Res    = getModulated(cp.flt2Res, ModTarget::Flt2Res);
                            fp.drive      = getModulated(cp.fltDrive, ModTarget::FltDrive);
                            dualFilter.processBlock(chunkOutL, chunkOutR, chunk, fp);
                        });
                    break;
                }
                case FxStage::Reverb: {
                    const bool on = getNatural(cp.revEnabled) > 0.5f;
                    runWithBypassFade(revBypass, on,
                        [&]() { abyssalReverb.reset(); },
                        [&]() {
                            dsp::ReverbParams rp;
                            rp.size        = getModulated(cp.revSize, ModTarget::RevSize);
                            rp.decay       = getModulated(cp.revDecay, ModTarget::RevDecay);
                            rp.damp        = getModulated(cp.revDamp, ModTarget::RevDamp);
                            rp.shimmer     = getModulated(cp.revShimmer, ModTarget::RevShimmer);
                            rp.loopPitchSt = loopPitchSemitones(getIntChoice(cp.revLoopPitch));
                            rp.mix         = getModulated(cp.revMix, ModTarget::RevMix);
                            abyssalReverb.processBlock(chunkOutL, chunkOutR, chunk, rp);
                        });
                    break;
                }
                default:
                    break;
            }
        }

        // 7. Master gain, click-free reorder fade, end-of-chain brickwall safety limiter, and telemetry capture
        for (int s = 0; s < chunk; ++s) {
            if (reorderPhase == 1) {
                reorderGain -= reorderFadeStep;
                if (reorderGain <= 0.0f) {
                    reorderGain = 0.0f;
                    activeAudioFxOrder = pendingAudioFxOrder;
                    reorderPhase = 2;
                }
            } else if (reorderPhase == 2) {
                reorderGain += reorderFadeStep;
                if (reorderGain >= 1.0f) {
                    reorderGain = 1.0f;
                    reorderPhase = 0;
                }
            }

            const float curMasterGain = dsp::clampf(smoothMasterGain.process(targetMasterGain), 0.0f, 4.0f);
            const float effectiveGain = curMasterGain * reorderGain;
            float l = chunkOutL[s] * effectiveGain;
            float r = chunkOutR[s] * effectiveGain;
            safetyLimiter.processSample(l, r);
            chunkOutL[s] = l;
            chunkOutR[s] = r;
            blockOutPeakL = std::max(blockOutPeakL, std::abs(l));
            blockOutPeakR = std::max(blockOutPeakR, std::abs(r));
        }

        scopeFifo.push(chunkOutL, chunkOutR, chunk);
    }

    // Flush any remaining MIDI events if any
    while (midiIt != midiEnd) {
        handleMidiEvent((*midiIt).getMessage());
        ++midiIt;
    }

    peakOutL.store(blockOutPeakL, std::memory_order_relaxed);
    peakOutR.store(blockOutPeakR, std::memory_order_relaxed);
    peakIn.store(blockInPeak, std::memory_order_relaxed);
}

void MonolithAudioProcessor::handleAsyncUpdate() {
    float morphPos = 0.0f;
    if (sceneManager.consumePendingUiSync(morphPos)) {
        applyingSceneFromMsg.store(true, std::memory_order_release);
        sceneManager.applyMorphToApvts(morphPos, apvts);
        for (auto* h : sceneOrderedHandles) {
            if (h && h->rawPtr)
                h->lastSeenRaw = h->rawPtr->load(std::memory_order_relaxed);
        }
        sceneOverrideActive.store(false, std::memory_order_release);
        applyingSceneFromMsg.store(false, std::memory_order_release);
    }
}

void MonolithAudioProcessor::recallSceneImmediate(int sceneIndex) {
    undoManager.beginNewTransaction("Recall Scene");
    currentProgramIdx = std::max(0, std::min(3, sceneIndex));
    applyingSceneFromMsg.store(true, std::memory_order_release);
    sceneManager.recallScene(currentProgramIdx, apvts);
    for (auto* h : sceneOrderedHandles) {
        if (h && h->rawPtr)
            h->lastSeenRaw = h->rawPtr->load(std::memory_order_relaxed);
    }
    sceneOverrideActive.store(false, std::memory_order_release);
    applyingSceneFromMsg.store(false, std::memory_order_release);
}

void MonolithAudioProcessor::captureSceneImmediate(int sceneIndex) {
    sceneManager.captureScene(sceneIndex, apvts);
}

void MonolithAudioProcessor::triggerPanic() {
    panicRequested.store(true, std::memory_order_release);
    if (cp.droneLatch.param && cp.droneLatch.rawPtr && cp.droneLatch.rawPtr->load(std::memory_order_relaxed) > 0.5f)
        cp.droneLatch.param->setValueNotifyingHost(0.0f);
    if (cp.specFreeze.param && cp.specFreeze.rawPtr && cp.specFreeze.rawPtr->load(std::memory_order_relaxed) > 0.5f)
        cp.specFreeze.param->setValueNotifyingHost(0.0f);
}

juce::File MonolithAudioProcessor::getUserPresetDirectory() const {
    auto baseDir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
#if JUCE_MAC
    baseDir = baseDir.getChildFile("Application Support");
#endif
    auto dir = baseDir.getChildFile("Forgery")
                      .getChildFile("Monolith")
                      .getChildFile("Presets");
    if (!dir.exists())
        dir.createDirectory();
    return dir;
}

std::vector<MonolithAudioProcessor::PresetEntry> MonolithAudioProcessor::getPresetList() const {
    std::vector<PresetEntry> list;
    list.push_back({ "Lab-09 Default", true, 0, {} });
    list.push_back({ "Init Clean", true, 1, {} });
    list.push_back({ "Submerged Hydrophone", true, 2, {} });
    list.push_back({ "Geiger Fallout", true, 3, {} });
    list.push_back({ "Glass Cathedral", true, 4, {} });
    list.push_back({ "Iron Foundry", true, 5, {} });
    list.push_back({ "Anechoic Sine Lab", true, 6, {} });

    auto userFiles = getUserPresetDirectory().findChildFiles(juce::File::findFiles, false, "*.monolith");
    std::sort(userFiles.begin(), userFiles.end(), [](const juce::File& a, const juce::File& b) {
        return a.getFileNameWithoutExtension().compareIgnoreCase(b.getFileNameWithoutExtension()) < 0;
    });
    for (const auto& f : userFiles) {
        list.push_back({ f.getFileNameWithoutExtension(), false, -1, f });
    }
    return list;
}

void MonolithAudioProcessor::loadFactoryPreset(int factoryId) {
    undoManager.beginNewTransaction("Load Preset");
    applyingSceneFromMsg.store(true, std::memory_order_release);

    auto setParamNat = [&](const char* id, float naturalVal) {
        if (auto* p = apvts.getParameter(id))
            p->setValueNotifyingHost(p->convertTo0to1(naturalVal));
    };

    switch (factoryId) {
        case 1: { // Init Clean
            for (auto* p : getParameters()) {
                if (auto* rp = dynamic_cast<juce::RangedAudioParameter*>(p))
                    rp->setValueNotifyingHost(rp->getDefaultValue());
            }
            setParamNat(ParamID::aAlgo, 1.0f);
            setParamNat(ParamID::bEnabled, 0.0f);
            setParamNat(ParamID::specMix, 0.0f);
            setParamNat(ParamID::tapeWow, 0.0f);
            setParamNat(ParamID::tapeWear, 0.0f);
            setParamNat(ParamID::tapeSat, 0.0f);
            setParamNat(ParamID::tapeDecimate, 0.0f);
            setParamNat(ParamID::revMix, 0.15f);
            modMatrix.clearAll();
            resetFxOrder();
            tuning.setPreset(0);
            lastTuningChoice = 0;
            sceneManager.initFromApvts(apvts);
            currentProgramIdx = 0;
            currentPresetName = "Init Clean";
            break;
        }
        case 2: { // Submerged Hydrophone
            sceneManager.initFromApvts(apvts);
            modMatrix.initFactoryDefaults();
            resetFxOrder();
            tuning.setPreset(0);
            lastTuningChoice = 0;
            currentProgramIdx = 0;
            sceneManager.recallScene(0, apvts);
            currentPresetName = "Submerged Hydrophone";
            break;
        }
        case 3: { // Geiger Fallout
            sceneManager.initFromApvts(apvts);
            modMatrix.initFactoryDefaults();
            setFxOrder({ 1, 2, 0, 3 });
            tuning.setPreset(0);
            lastTuningChoice = 0;
            currentProgramIdx = 1;
            sceneManager.recallScene(1, apvts);
            currentPresetName = "Geiger Fallout";
            break;
        }
        case 4: { // Glass Cathedral
            sceneManager.initFromApvts(apvts);
            modMatrix.initFactoryDefaults();
            resetFxOrder();
            tuning.setPreset(0);
            lastTuningChoice = 0;
            currentProgramIdx = 2;
            sceneManager.recallScene(2, apvts);
            currentPresetName = "Glass Cathedral";
            break;
        }
        case 5: { // Iron Foundry
            sceneManager.initFromApvts(apvts);
            modMatrix.initFactoryDefaults();
            setFxOrder({ 2, 1, 0, 3 });
            tuning.setPreset(0);
            lastTuningChoice = 0;
            currentProgramIdx = 3;
            sceneManager.recallScene(3, apvts);
            currentPresetName = "Iron Foundry";
            break;
        }
        case 6: { // Anechoic Sine Lab
            for (auto* p : getParameters()) {
                if (auto* rp = dynamic_cast<juce::RangedAudioParameter*>(p))
                    rp->setValueNotifyingHost(rp->getDefaultValue());
            }
            setParamNat(ParamID::unisonDetune, 12.0f);
            setParamNat(ParamID::stereoSpread, 0.78f);
            setParamNat(ParamID::analogDrift, 0.22f);
            setParamNat(ParamID::aEnabled, 1.0f);
            setParamNat(ParamID::aAlgo, 12.0f); // 13 Lab Sine Osc
            setParamNat(ParamID::aPitch, 0.0f);
            setParamNat(ParamID::aFine, 0.0f);
            setParamNat(ParamID::aTone, 0.34f);
            setParamNat(ParamID::aTexture, 0.48f);
            setParamNat(ParamID::aLevel, 0.88f);
            setParamNat(ParamID::bEnabled, 1.0f);
            setParamNat(ParamID::bAlgo, 13.0f); // 14 Heterodyne Drift
            setParamNat(ParamID::bPitch, 0.0f);
            setParamNat(ParamID::bFine, 3.0f);
            setParamNat(ParamID::bTone, 0.52f);
            setParamNat(ParamID::bTexture, 0.55f);
            setParamNat(ParamID::bLevel, 0.78f);
            setParamNat(ParamID::morphX, 0.46f);
            setParamNat(ParamID::morphY, 0.12f);
            setParamNat(ParamID::morphMode, 1.0f); // Blend Only
            setParamNat(ParamID::specSmear, 0.55f);
            setParamNat(ParamID::specShift, 0.0f);
            setParamNat(ParamID::specTilt, -0.10f);
            setParamNat(ParamID::specMix, 0.35f);
            setParamNat(ParamID::tapeWow, 0.14f);
            setParamNat(ParamID::tapeWear, 0.0f);
            setParamNat(ParamID::tapeSat, 0.08f);
            setParamNat(ParamID::tapeDecimate, 0.0f);
            setParamNat(ParamID::fltTopology, 0.0f);
            setParamNat(ParamID::flt1Type, 0.0f);
            setParamNat(ParamID::flt1Cutoff, 3200.0f);
            setParamNat(ParamID::flt1Res, 0.15f);
            setParamNat(ParamID::flt2Type, 0.0f);
            setParamNat(ParamID::flt2Cutoff, 6800.0f);
            setParamNat(ParamID::flt2Res, 0.10f);
            setParamNat(ParamID::fltDrive, 0.05f);
            setParamNat(ParamID::revSize, 1.45f);
            setParamNat(ParamID::revDecay, 0.84f);
            setParamNat(ParamID::revDamp, 0.58f);
            setParamNat(ParamID::revShimmer, 0.18f);
            setParamNat(ParamID::revLoopPitch, 5.0f); // +12 st
            setParamNat(ParamID::revMix, 0.44f);
            modMatrix.clearAll();
            modMatrix.addOrUpdateRoute(ModSource::Lfo1, ModTarget::ATexture, 0.20f);
            modMatrix.addOrUpdateRoute(ModSource::Lfo2, ModTarget::MorphX, 0.18f);
            modMatrix.addOrUpdateRoute(ModSource::ChaosX, ModTarget::BTone, 0.15f);
            resetFxOrder();
            tuning.setPreset(0);
            lastTuningChoice = 0;
            sceneManager.initFromApvts(apvts);
            currentProgramIdx = 0;
            currentPresetName = "Anechoic Sine Lab";
            break;
        }
        case 0:
        default: { // Lab-09 Default
            sceneManager.initFromApvts(apvts);
            modMatrix.initFactoryDefaults();
            resetFxOrder();
            tuning.setPreset(0);
            lastTuningChoice = 0;
            currentProgramIdx = 0;
            sceneManager.recallScene(0, apvts);
            currentPresetName = "Lab-09 Default";
            break;
        }
    }

    for (auto* h : sceneOrderedHandles) {
        if (h && h->rawPtr)
            h->lastSeenRaw = h->rawPtr->load(std::memory_order_relaxed);
    }
    sceneOverrideActive.store(false, std::memory_order_release);
    applyingSceneFromMsg.store(false, std::memory_order_release);
}

bool MonolithAudioProcessor::saveUserPreset(const juce::File& file) {
    auto target = file.hasFileExtension(".monolith") ? file : file.withFileExtension(".monolith");
    if (target.getParentDirectory() != juce::File{} && !target.getParentDirectory().exists())
        target.getParentDirectory().createDirectory();

    currentPresetName = target.getFileNameWithoutExtension();
    if (auto xml = createStateXml()) {
        if (xml->writeTo(target))
            return true;
    }
    return false;
}

bool MonolithAudioProcessor::loadUserPreset(const juce::File& file) {
    if (!file.existsAsFile())
        return false;

    auto xml = juce::XmlDocument::parse(file);
    if (!xml || !xml->hasTagName("MonolithPluginState"))
        return false;

    undoManager.beginNewTransaction("Load Preset");
    applyingSceneFromMsg.store(true, std::memory_order_release);
    applyStateXml(*xml);
    currentPresetName = file.getFileNameWithoutExtension();
    applyingSceneFromMsg.store(false, std::memory_order_release);
    return true;
}

void MonolithAudioProcessor::setCurrentProgram(int index) {
    recallSceneImmediate(index);
}

const juce::String MonolithAudioProcessor::getProgramName(int index) {
    return sceneManager.getSceneName(index);
}

void MonolithAudioProcessor::changeProgramName(int index, const juce::String& newName) {
    sceneManager.setSceneName(index, newName);
}

std::unique_ptr<juce::XmlElement> MonolithAudioProcessor::createStateXml() {
    auto root = std::make_unique<juce::XmlElement>("MonolithPluginState");
    root->setAttribute("theme", uiThemeIndex.load(std::memory_order_relaxed));
    root->setAttribute("presetName", currentPresetName);
    const auto ord = getFxOrder();
    root->setAttribute("fxOrder",
                       juce::String(ord[0]) + "," + juce::String(ord[1]) + ","
                       + juce::String(ord[2]) + "," + juce::String(ord[3]));

    auto apvtsState = apvts.copyState();
    if (auto apvtsXml = apvtsState.createXml())
        root->addChildElement(apvtsXml.release());

    if (auto modXml = modMatrix.toXml())
        root->addChildElement(modXml.release());

    if (auto sceneXml = sceneManager.toXml())
        root->addChildElement(sceneXml.release());

    auto* tuningXml = root->createNewChildElement("Tuning");
    tuningXml->setAttribute("preset", tuning.getCurrentPreset());
    if (!tuning.getSclText().empty())
        tuningXml->setAttribute("scl", juce::String(tuning.getSclText()));
    if (!tuning.getKbmText().empty())
        tuningXml->setAttribute("kbm", juce::String(tuning.getKbmText()));

    return root;
}

void MonolithAudioProcessor::applyStateXml(const juce::XmlElement& root) {
    setUiTheme(root.getIntAttribute("theme", 0));

    const auto loadedPresetName = root.getStringAttribute("presetName");
    if (loadedPresetName.isNotEmpty())
        currentPresetName = loadedPresetName;

    const auto fxOrderStr = root.getStringAttribute("fxOrder");
    if (fxOrderStr.isNotEmpty()) {
        auto tokens = juce::StringArray::fromTokens(fxOrderStr, ",", "");
        if (tokens.size() == 4) {
            std::array<int, 4> ord {};
            for (int i = 0; i < 4; ++i)
                ord[static_cast<size_t>(i)] = tokens[i].getIntValue();
            if (isValidFxOrder(ord))
                setFxOrder(ord);
            else
                resetFxOrder();
        } else {
            resetFxOrder();
        }
    } else {
        resetFxOrder();
    }

    if (auto* apvtsXml = root.getChildByName(apvts.state.getType())) {
        apvts.replaceState(juce::ValueTree::fromXml(*apvtsXml));
        // Sanitize any NaN/Inf/out-of-range values imported from corrupt host/preset XML
        for (auto* p : getParameters()) {
            if (auto* rp = dynamic_cast<juce::RangedAudioParameter*>(p)) {
                const float norm = rp->getValue();
                if (!dsp::isFiniteBits(norm) || norm < 0.0f || norm > 1.0f)
                    rp->setValueNotifyingHost(dsp::clamp01(rp->getDefaultValue()));
                else if (auto* raw = apvts.getRawParameterValue(rp->paramID)) {
                    const float rv = raw->load(std::memory_order_relaxed);
                    if (!dsp::isFiniteBits(rv))
                        rp->setValueNotifyingHost(dsp::clamp01(rp->getDefaultValue()));
                }
            }
        }
    }

    if (auto* modXml = root.getChildByName("ModMatrix"))
        modMatrix.fromXml(*modXml);

    if (auto* sceneXml = root.getChildByName("Scenes"))
        sceneManager.fromXml(*sceneXml, apvts);

    if (auto* tuningXml = root.getChildByName("Tuning")) {
        const int preset = tuningXml->getIntAttribute("preset", 0);
        const auto scl = tuningXml->getStringAttribute("scl");
        const auto kbm = tuningXml->getStringAttribute("kbm");
        if (scl.isNotEmpty())
            tuning.loadSclFromString(scl.toStdString(), "Saved.scl");
        else
            tuning.setPreset(preset);
        if (kbm.isNotEmpty())
            tuning.loadKbmFromString(kbm.toStdString(), "Saved.kbm");
        lastTuningChoice = tuning.getCurrentPreset();
    }

    for (auto* h : sceneOrderedHandles) {
        if (h && h->rawPtr)
            h->lastSeenRaw = h->rawPtr->load(std::memory_order_relaxed);
    }
    sceneOverrideActive.store(false, std::memory_order_release);
}

void MonolithAudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
    if (auto root = createStateXml())
        copyXmlToBinary(*root, destData);
}

void MonolithAudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> root(getXmlFromBinary(data, sizeInBytes));
    if (!root || !root->hasTagName("MonolithPluginState"))
        return;

    applyStateXml(*root);
    undoManager.clearUndoHistory();
}

juce::AudioProcessorEditor* MonolithAudioProcessor::createEditor() {
    return new MonolithAudioProcessorEditor(*this);
}

} // namespace monolith

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new monolith::MonolithAudioProcessor();
}
