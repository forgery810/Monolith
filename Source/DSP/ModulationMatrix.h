#pragma once

#include <JuceHeader.h>
#include "../Parameters.h"
#include "Modulators.h"
#include <array>
#include <atomic>
#include <vector>

namespace monolith::dsp {

struct ModRoute {
    int       slotIndex = -1;
    bool      active    = false;
    ModSource source    = ModSource::Lfo1;
    ModTarget target    = ModTarget::None;
    float     depth     = 0.0f; // -1.0 .. +1.0
};

class ModulationMatrix {
public:
    static constexpr int kMaxSlots = 32;

    ModulationMatrix();

    void initFactoryDefaults();
    void clearAll();

    // Thread-safe mutation from UI / State loading
    int  addOrUpdateRoute(ModSource src, ModTarget tgt, float depth);
    int  addRouteIfMissing(ModSource src, ModTarget tgt, float defaultDepth);
    void setSlotDepth(int slotIndex, float depth);
    void removeSlot(int slotIndex);
    void removeRoutesForTarget(ModTarget tgt);

    ModRoute getSlot(int slotIndex) const;
    std::vector<ModRoute> getActiveRoutes() const;
    std::vector<ModRoute> getRoutesForTarget(ModTarget tgt) const;

    // Audio-thread evaluation (lock-free, zero allocations)
    void evaluateBlock(const ModulatorBank& modBank) noexcept;
    void clearOffsets() noexcept;

    // Normalized modulation offset summed for target in audio thread
    float getTargetOffset(ModTarget tgt) const noexcept {
        const int idx = static_cast<int>(tgt);
        if (idx < 0 || idx >= static_cast<int>(ModTarget::Count))
            return 0.0f;
        return audioTargetOffsets[static_cast<size_t>(idx)];
    }

    // Apply modulation to an APVTS normalized parameter value (returns natural value via range)
    float applyModulation(float baseNormalized01, ModTarget tgt,
                          const juce::NormalisableRange<float>& range) const noexcept;

    // Lock-free UI reads for animated bipolar knob rings
    float getUiTargetOffset(ModTarget tgt) const noexcept {
        const int idx = static_cast<int>(tgt);
        if (idx < 0 || idx >= static_cast<int>(ModTarget::Count))
            return 0.0f;
        return uiTargetOffsets[static_cast<size_t>(idx)].load(std::memory_order_relaxed);
    }

    void getUiTargetDepthBounds(ModTarget tgt, float& negDepthOut, float& posDepthOut) const noexcept;

    // XML persistence
    std::unique_ptr<juce::XmlElement> toXml() const;
    void fromXml(const juce::XmlElement& xml);

private:
    struct AtomicSlot {
        std::atomic<bool>  active { false };
        std::atomic<int>   source { 0 };
        std::atomic<int>   target { -1 };
        std::atomic<float> depth  { 0.0f };
    };

    int setRouteInternal(ModSource src, ModTarget tgt, float depth, bool overwriteExisting);

    std::array<AtomicSlot, kMaxSlots> slots {};
    std::array<float, static_cast<size_t>(ModTarget::Count)> audioTargetOffsets {};
    std::array<std::atomic<float>, static_cast<size_t>(ModTarget::Count)> uiTargetOffsets {};
};

} // namespace monolith::dsp
