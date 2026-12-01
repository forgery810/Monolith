#include "SceneManager.h"
#include "../Parameters.h"
#include "../DSP/DspUtils.h"

#include <algorithm>
#include <cmath>
#include <map>

namespace monolith::state {

bool SceneManager::isExcludedFromScene(const juce::String& paramId) noexcept {
    return paramId == ParamID::sceneMorph
        || paramId == ParamID::masterGain
        || paramId == ParamID::inputGain
        || paramId == ParamID::tuningPreset
        || paramId == ParamID::voiceMode
        || paramId == ParamID::droneLatch
        || paramId == ParamID::droneRoot
        || paramId == ParamID::aEnabled
        || paramId == ParamID::bEnabled
        || paramId == ParamID::specEnabled
        || paramId == ParamID::tapeEnabled
        || paramId == ParamID::fltEnabled
        || paramId == ParamID::revEnabled
        || paramId == ParamID::modEnabled;
}

void SceneManager::initFromApvts(const juce::AudioProcessorValueTreeState& apvts) {
    paramOrderIds.clear();
    for (auto* p : apvts.processor.getParameters()) {
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*>(p)) {
            if (!isExcludedFromScene(rp->paramID))
                paramOrderIds.push_back(rp->paramID);
        }
    }

    populateFactoryScenes(apvts);
    lastAudioMorphPos = 0.0f;
    initialized.store(true, std::memory_order_release);
}

void SceneManager::populateFactoryScenes(const juce::AudioProcessorValueTreeState& apvts) {
    Bank b;
    b.names = { "HYDROPHONE", "RADIATION", "GLASS MONOLITH", "IRON CATHEDRAL" };

    auto makeSnapshot = [&](const std::map<juce::String, float>& naturalOverrides) -> SceneSnapshot {
        SceneSnapshot snap;
        snap.reserve(paramOrderIds.size());
        for (const auto& id : paramOrderIds) {
            if (auto* rp = apvts.getParameter(id)) {
                float norm = rp->getDefaultValue();
                auto it = naturalOverrides.find(id);
                if (it != naturalOverrides.end()) {
                    norm = rp->convertTo0to1(it->second);
                }
                snap.push_back({ id, dsp::clamp01(norm), rp->isDiscrete() });
            }
        }
        return snap;
    };

    // Scene I: HYDROPHONE
    b.scenes[0] = makeSnapshot({
        { ParamID::aAlgo, 0.0f },        // Bowed Waveguide
        { ParamID::aPitch, 0.0f },
        { ParamID::aTone, 0.42f },
        { ParamID::aTexture, 0.55f },
        { ParamID::aLevel, 0.88f },
        { ParamID::bAlgo, 10.0f },       // Hydro Cavitation
        { ParamID::bPitch, -12.0f },
        { ParamID::bTone, 0.38f },
        { ParamID::bTexture, 0.68f },
        { ParamID::bLevel, 0.82f },
        { ParamID::morphX, 0.40f },
        { ParamID::morphY, 0.32f },
        { ParamID::morphMode, 0.0f },
        { ParamID::specFreeze, 0.0f },
        { ParamID::specSmear, 0.45f },
        { ParamID::specShift, 0.0f },
        { ParamID::specTilt, -0.25f },
        { ParamID::specMix, 0.46f },
        { ParamID::tapeWow, 0.28f },
        { ParamID::tapeWear, 0.16f },
        { ParamID::tapeSat, 0.26f },
        { ParamID::tapeDecimate, 0.04f },
        { ParamID::fltTopology, 0.0f },
        { ParamID::flt1Type, 0.0f },
        { ParamID::flt1Cutoff, 1850.0f },
        { ParamID::flt1Res, 0.30f },
        { ParamID::flt2Type, 1.0f },
        { ParamID::flt2Cutoff, 620.0f },
        { ParamID::flt2Res, 0.40f },
        { ParamID::fltDrive, 0.20f },
        { ParamID::revSize, 1.35f },
        { ParamID::revDecay, 0.82f },
        { ParamID::revDamp, 0.62f },
        { ParamID::revShimmer, 0.28f },
        { ParamID::revLoopPitch, 0.0f }, // -12 st
        { ParamID::revMix, 0.48f }
    });

    // Scene II: RADIATION
    b.scenes[1] = makeSnapshot({
        { ParamID::aAlgo, 6.0f },        // Geiger Cloud
        { ParamID::aPitch, 7.0f },
        { ParamID::aTone, 0.68f },
        { ParamID::aTexture, 0.72f },
        { ParamID::aLevel, 0.82f },
        { ParamID::bAlgo, 8.0f },        // Bit-Crush Hum
        { ParamID::bPitch, -12.0f },
        { ParamID::bTone, 0.48f },
        { ParamID::bTexture, 0.60f },
        { ParamID::bLevel, 0.86f },
        { ParamID::morphX, 0.56f },
        { ParamID::morphY, 0.62f },
        { ParamID::morphMode, 0.0f },
        { ParamID::specFreeze, 0.0f },
        { ParamID::specSmear, 0.60f },
        { ParamID::specShift, 7.0f },
        { ParamID::specTilt, 0.18f },
        { ParamID::specMix, 0.54f },
        { ParamID::tapeWow, 0.16f },
        { ParamID::tapeWear, 0.44f },
        { ParamID::tapeSat, 0.56f },
        { ParamID::tapeDecimate, 0.34f },
        { ParamID::fltTopology, 1.0f },  // Parallel
        { ParamID::flt1Type, 1.0f },     // BP
        { ParamID::flt1Cutoff, 1350.0f },
        { ParamID::flt1Res, 0.64f },
        { ParamID::flt2Type, 4.0f },     // Comb
        { ParamID::flt2Cutoff, 220.0f },
        { ParamID::flt2Res, 0.72f },
        { ParamID::fltDrive, 0.52f },
        { ParamID::revSize, 0.95f },
        { ParamID::revDecay, 0.74f },
        { ParamID::revDamp, 0.42f },
        { ParamID::revShimmer, 0.44f },
        { ParamID::revLoopPitch, 1.0f }, // -7 st
        { ParamID::revMix, 0.44f }
    });

    // Scene III: GLASS MONOLITH
    b.scenes[2] = makeSnapshot({
        { ParamID::aAlgo, 3.0f },        // Phase-Mod Bells
        { ParamID::aPitch, 12.0f },
        { ParamID::aTone, 0.64f },
        { ParamID::aTexture, 0.48f },
        { ParamID::aLevel, 0.84f },
        { ParamID::bAlgo, 4.0f },        // Formant Choir
        { ParamID::bPitch, 0.0f },
        { ParamID::bTone, 0.52f },
        { ParamID::bTexture, 0.42f },
        { ParamID::bLevel, 0.88f },
        { ParamID::morphX, 0.50f },
        { ParamID::morphY, 0.84f },
        { ParamID::morphMode, 3.0f },    // Spectral X-Conv
        { ParamID::specFreeze, 0.0f },
        { ParamID::specSmear, 0.86f },
        { ParamID::specShift, 12.0f },
        { ParamID::specTilt, 0.12f },
        { ParamID::specMix, 0.76f },
        { ParamID::tapeWow, 0.32f },
        { ParamID::tapeWear, 0.08f },
        { ParamID::tapeSat, 0.18f },
        { ParamID::tapeDecimate, 0.0f },
        { ParamID::fltTopology, 2.0f },  // Stereo Split
        { ParamID::flt1Type, 0.0f },     // LP
        { ParamID::flt1Cutoff, 4200.0f },
        { ParamID::flt1Res, 0.25f },
        { ParamID::flt2Type, 2.0f },     // HP
        { ParamID::flt2Cutoff, 180.0f },
        { ParamID::flt2Res, 0.30f },
        { ParamID::fltDrive, 0.12f },
        { ParamID::revSize, 1.85f },
        { ParamID::revDecay, 0.92f },
        { ParamID::revDamp, 0.35f },
        { ParamID::revShimmer, 0.68f },
        { ParamID::revLoopPitch, 5.0f }, // +12 st
        { ParamID::revMix, 0.62f }
    });

    // Scene IV: IRON CATHEDRAL
    b.scenes[3] = makeSnapshot({
        { ParamID::aAlgo, 1.0f },        // Saw/Pulse Swarm
        { ParamID::aPitch, -12.0f },
        { ParamID::aTone, 0.35f },
        { ParamID::aTexture, 0.78f },
        { ParamID::aLevel, 0.90f },
        { ParamID::bAlgo, 9.0f },        // Resonant Tube
        { ParamID::bPitch, 0.0f },
        { ParamID::bTone, 0.62f },
        { ParamID::bTexture, 0.85f },
        { ParamID::bLevel, 0.86f },
        { ParamID::morphX, 0.48f },
        { ParamID::morphY, 0.44f },
        { ParamID::morphMode, 0.0f },
        { ParamID::specFreeze, 0.0f },
        { ParamID::specSmear, 0.52f },
        { ParamID::specShift, -12.0f },
        { ParamID::specTilt, -0.42f },
        { ParamID::specMix, 0.58f },
        { ParamID::tapeWow, 0.18f },
        { ParamID::tapeWear, 0.28f },
        { ParamID::tapeSat, 0.72f },
        { ParamID::tapeDecimate, 0.18f },
        { ParamID::fltTopology, 0.0f },  // Series
        { ParamID::flt1Type, 0.0f },
        { ParamID::flt1Cutoff, 950.0f },
        { ParamID::flt1Res, 0.48f },
        { ParamID::flt2Type, 4.0f },     // Comb
        { ParamID::flt2Cutoff, 110.0f },
        { ParamID::flt2Res, 0.64f },
        { ParamID::fltDrive, 0.68f },
        { ParamID::revSize, 1.95f },
        { ParamID::revDecay, 0.95f },
        { ParamID::revDamp, 0.68f },
        { ParamID::revShimmer, 0.54f },
        { ParamID::revLoopPitch, 0.0f }, // -12 st
        { ParamID::revMix, 0.58f }
    });

    b.populated = { true, true, true, true };

    const int nextSlot = 1 - activeBank.load(std::memory_order_acquire);
    banks[static_cast<size_t>(nextSlot)] = std::move(b);
    activeBank.store(nextSlot, std::memory_order_release);
}

void SceneManager::captureScene(int sceneIndex, const juce::AudioProcessorValueTreeState& apvts) {
    if (sceneIndex < 0 || sceneIndex >= kNumScenes)
        return;

    const int curSlot = activeBank.load(std::memory_order_acquire);
    Bank copy = banks[static_cast<size_t>(curSlot)];

    SceneSnapshot snap;
    snap.reserve(paramOrderIds.size());
    for (const auto& id : paramOrderIds) {
        if (auto* rp = apvts.getParameter(id)) {
            snap.push_back({ id, rp->getValue(), rp->isDiscrete() });
        }
    }
    copy.scenes[static_cast<size_t>(sceneIndex)] = std::move(snap);
    copy.populated[static_cast<size_t>(sceneIndex)] = true;

    const int nextSlot = 1 - curSlot;
    banks[static_cast<size_t>(nextSlot)] = std::move(copy);
    activeBank.store(nextSlot, std::memory_order_release);
}

void SceneManager::recallScene(int sceneIndex, juce::AudioProcessorValueTreeState& apvts) {
    if (sceneIndex < 0 || sceneIndex >= kNumScenes)
        return;
    applyMorphToApvts(static_cast<float>(sceneIndex), apvts);
    if (auto* morphParam = apvts.getParameter(ParamID::sceneMorph)) {
        morphParam->setValueNotifyingHost(morphParam->convertTo0to1(static_cast<float>(sceneIndex)));
    }
    lastAudioMorphPos = static_cast<float>(sceneIndex);
}

void SceneManager::applyMorphToApvts(float morphPos, juce::AudioProcessorValueTreeState& apvts) {
    const int curSlot = activeBank.load(std::memory_order_acquire);
    const Bank& b = banks[static_cast<size_t>(curSlot)];

    const float clamped = dsp::clampf(morphPos, 0.0f, static_cast<float>(kNumScenes - 1));
    const int idxA = std::min(kNumScenes - 2, static_cast<int>(std::floor(clamped)));
    const int idxB = idxA + 1;
    const float frac = clamped - static_cast<float>(idxA);

    const auto& sA = b.scenes[static_cast<size_t>(idxA)];
    const auto& sB = b.scenes[static_cast<size_t>(idxB)];
    const size_t n = std::min(sA.size(), sB.size());

    for (size_t i = 0; i < n; ++i) {
        const float val = sA[i].isDiscrete
            ? (frac < 0.5f ? sA[i].normValue : sB[i].normValue)
            : dsp::lerpf(sA[i].normValue, sB[i].normValue, frac);

        if (auto* rp = apvts.getParameter(sA[i].id)) {
            if (std::abs(rp->getValue() - val) > 1.0e-4f)
                rp->setValueNotifyingHost(val);
        }
    }
    lastAudioMorphPos = clamped;
}

bool SceneManager::evaluateMorphIfChanged(float morphPos, std::vector<float>& outNorms) noexcept {
    if (!initialized.load(std::memory_order_acquire))
        return false;

    const float clamped = dsp::clampf(morphPos, 0.0f, static_cast<float>(kNumScenes - 1));
    if (std::abs(clamped - lastAudioMorphPos) < 1.0e-4f)
        return false;

    lastAudioMorphPos = clamped;
    pendingUiMorphPos.store(clamped, std::memory_order_relaxed);
    pendingUiSync.store(true, std::memory_order_release);

    const int curSlot = activeBank.load(std::memory_order_acquire);
    const Bank& b = banks[static_cast<size_t>(curSlot)];

    const int idxA = std::min(kNumScenes - 2, static_cast<int>(std::floor(clamped)));
    const int idxB = idxA + 1;
    const float frac = clamped - static_cast<float>(idxA);

    const auto& sA = b.scenes[static_cast<size_t>(idxA)];
    const auto& sB = b.scenes[static_cast<size_t>(idxB)];
    const size_t n = std::min({ sA.size(), sB.size(), outNorms.size() });

    for (size_t i = 0; i < n; ++i) {
        outNorms[i] = sA[i].isDiscrete
            ? (frac < 0.5f ? sA[i].normValue : sB[i].normValue)
            : dsp::lerpf(sA[i].normValue, sB[i].normValue, frac);
    }
    return true;
}

bool SceneManager::isScenePopulated(int sceneIndex) const noexcept {
    if (sceneIndex < 0 || sceneIndex >= kNumScenes)
        return false;
    const int curSlot = activeBank.load(std::memory_order_acquire);
    return banks[static_cast<size_t>(curSlot)].populated[static_cast<size_t>(sceneIndex)];
}

juce::String SceneManager::getSceneName(int sceneIndex) const {
    if (sceneIndex < 0 || sceneIndex >= kNumScenes)
        return {};
    const int curSlot = activeBank.load(std::memory_order_acquire);
    return banks[static_cast<size_t>(curSlot)].names[static_cast<size_t>(sceneIndex)];
}

void SceneManager::setSceneName(int sceneIndex, const juce::String& name) {
    if (sceneIndex < 0 || sceneIndex >= kNumScenes)
        return;
    const int curSlot = activeBank.load(std::memory_order_acquire);
    Bank copy = banks[static_cast<size_t>(curSlot)];
    copy.names[static_cast<size_t>(sceneIndex)] = name;
    const int nextSlot = 1 - curSlot;
    banks[static_cast<size_t>(nextSlot)] = std::move(copy);
    activeBank.store(nextSlot, std::memory_order_release);
}

std::unique_ptr<juce::XmlElement> SceneManager::toXml() const {
    const int curSlot = activeBank.load(std::memory_order_acquire);
    const Bank& b = banks[static_cast<size_t>(curSlot)];

    auto xml = std::make_unique<juce::XmlElement>("Scenes");
    for (int s = 0; s < kNumScenes; ++s) {
        auto* scEl = xml->createNewChildElement("Scene");
        scEl->setAttribute("index", s);
        scEl->setAttribute("name", b.names[static_cast<size_t>(s)]);
        scEl->setAttribute("populated", b.populated[static_cast<size_t>(s)]);
        for (const auto& entry : b.scenes[static_cast<size_t>(s)]) {
            auto* pEl = scEl->createNewChildElement("P");
            pEl->setAttribute("id", entry.id);
            pEl->setAttribute("v", static_cast<double>(entry.normValue));
        }
    }
    return xml;
}

void SceneManager::fromXml(const juce::XmlElement& xml, const juce::AudioProcessorValueTreeState& apvts) {
    const int curSlot = activeBank.load(std::memory_order_acquire);
    Bank copy = banks[static_cast<size_t>(curSlot)];

    for (auto* scEl : xml.getChildIterator()) {
        if (!scEl->hasTagName("Scene"))
            continue;
        const int idx = scEl->getIntAttribute("index", -1);
        if (idx < 0 || idx >= kNumScenes)
            continue;

        copy.names[static_cast<size_t>(idx)] = scEl->getStringAttribute("name", copy.names[static_cast<size_t>(idx)]);
        copy.populated[static_cast<size_t>(idx)] = scEl->getBoolAttribute("populated", true);

        std::map<juce::String, float> loadedNorms;
        for (auto* pEl : scEl->getChildIterator()) {
            if (pEl->hasTagName("P")) {
                loadedNorms[pEl->getStringAttribute("id")] = static_cast<float>(pEl->getDoubleAttribute("v", 0.0));
            }
        }

        SceneSnapshot snap;
        snap.reserve(paramOrderIds.size());
        for (const auto& id : paramOrderIds) {
            if (auto* rp = apvts.getParameter(id)) {
                auto it = loadedNorms.find(id);
                const float v = (it != loadedNorms.end()) ? dsp::clamp01(it->second) : rp->getDefaultValue();
                snap.push_back({ id, v, rp->isDiscrete() });
            }
        }
        copy.scenes[static_cast<size_t>(idx)] = std::move(snap);
    }

    const int nextSlot = 1 - curSlot;
    banks[static_cast<size_t>(nextSlot)] = std::move(copy);
    activeBank.store(nextSlot, std::memory_order_release);
}

} // namespace monolith::state
