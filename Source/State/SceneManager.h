#pragma once

#include <JuceHeader.h>
#include <array>
#include <atomic>
#include <vector>

namespace monolith::state {

class SceneManager {
public:
    static constexpr int kNumScenes = 4;

    struct ParamEntry {
        juce::String id;
        float normValue = 0.0f;
        bool  isDiscrete = false;
    };

    using SceneSnapshot = std::vector<ParamEntry>;

    SceneManager() = default;

    void initFromApvts(const juce::AudioProcessorValueTreeState& apvts);

    void captureScene(int sceneIndex, const juce::AudioProcessorValueTreeState& apvts);
    void recallScene(int sceneIndex, juce::AudioProcessorValueTreeState& apvts);
    void applyMorphToApvts(float morphPos, juce::AudioProcessorValueTreeState& apvts);

    // Zero-allocation lock-free evaluation for audio thread when scene_morph is automated.
    // `outNorms` must be pre-reserved to `getParamCount()`.
    bool evaluateMorphIfChanged(float morphPos, std::vector<float>& outNorms) noexcept;

    int getParamCount() const noexcept {
        return static_cast<int>(paramOrderIds.size());
    }

    const std::vector<juce::String>& getParamOrderIds() const noexcept {
        return paramOrderIds;
    }

    bool isScenePopulated(int sceneIndex) const noexcept;
    juce::String getSceneName(int sceneIndex) const;
    void setSceneName(int sceneIndex, const juce::String& name);

    bool consumePendingUiSync(float& outMorphPos) noexcept {
        if (pendingUiSync.exchange(false, std::memory_order_acq_rel)) {
            outMorphPos = pendingUiMorphPos.load(std::memory_order_relaxed);
            return true;
        }
        return false;
    }

    void notifyManualMorphSync(float morphPos) noexcept {
        lastAudioMorphPos = morphPos;
    }

    std::unique_ptr<juce::XmlElement> toXml() const;
    void fromXml(const juce::XmlElement& xml, const juce::AudioProcessorValueTreeState& apvts);

private:
    static bool isExcludedFromScene(const juce::String& paramId) noexcept;
    void populateFactoryScenes(const juce::AudioProcessorValueTreeState& apvts);

    struct Bank {
        std::array<SceneSnapshot, kNumScenes> scenes {};
        std::array<bool, kNumScenes> populated { false, false, false, false };
        std::array<juce::String, kNumScenes> names {
            "HYDROPHONE", "RADIATION", "GLASS MONOLITH", "IRON CATHEDRAL"
        };
    };

    std::vector<juce::String> paramOrderIds;
    std::array<Bank, 2> banks {};
    std::atomic<int> activeBank { 0 };
    std::atomic<bool> initialized { false };

    float lastAudioMorphPos = -1.0f;
    std::atomic<bool> pendingUiSync { false };
    std::atomic<float> pendingUiMorphPos { 0.0f };
};

} // namespace monolith::state
