#include "ModulationMatrix.h"
#include "DspUtils.h"

namespace monolith::dsp {

ModulationMatrix::ModulationMatrix() {
    initFactoryDefaults();
}

void ModulationMatrix::initFactoryDefaults() {
    clearAll();
    // 4 subtle industrial/ambient starter routes
    addOrUpdateRoute(ModSource::ChaosX, ModTarget::MorphX,     0.24f);
    addOrUpdateRoute(ModSource::Lfo1,   ModTarget::Flt1Cutoff, 0.28f);
    addOrUpdateRoute(ModSource::Turing, ModTarget::BTone,      0.22f);
    addOrUpdateRoute(ModSource::ChaosY, ModTarget::SpecSmear,  0.20f);
}

void ModulationMatrix::clearAll() {
    for (auto& s : slots) {
        s.active.store(false, std::memory_order_release);
        s.source.store(0, std::memory_order_relaxed);
        s.target.store(-1, std::memory_order_relaxed);
        s.depth.store(0.0f, std::memory_order_relaxed);
    }
    audioTargetOffsets.fill(0.0f);
    for (auto& u : uiTargetOffsets)
        u.store(0.0f, std::memory_order_relaxed);
}

int ModulationMatrix::setRouteInternal(ModSource src, ModTarget tgt, float depth, bool overwriteExisting) {
    if (tgt == ModTarget::None)
        return -1;

    const float clampedDepth = clampf(depth, -1.0f, 1.0f);
    const int srcInt = static_cast<int>(src);
    const int tgtInt = static_cast<int>(tgt);

    // Check existing route for same source & target
    for (int i = 0; i < kMaxSlots; ++i) {
        auto& s = slots[static_cast<size_t>(i)];
        if (s.active.load(std::memory_order_acquire) &&
            s.source.load(std::memory_order_relaxed) == srcInt &&
            s.target.load(std::memory_order_relaxed) == tgtInt) {
            if (overwriteExisting)
                s.depth.store(clampedDepth, std::memory_order_relaxed);
            return i;
        }
    }

    // Find free slot
    for (int i = 0; i < kMaxSlots; ++i) {
        auto& s = slots[static_cast<size_t>(i)];
        if (!s.active.load(std::memory_order_acquire)) {
            s.source.store(srcInt, std::memory_order_relaxed);
            s.target.store(tgtInt, std::memory_order_relaxed);
            s.depth.store(clampedDepth, std::memory_order_relaxed);
            s.active.store(true, std::memory_order_release);
            return i;
        }
    }

    return -1;
}

int ModulationMatrix::addOrUpdateRoute(ModSource src, ModTarget tgt, float depth) {
    return setRouteInternal(src, tgt, depth, true);
}

int ModulationMatrix::addRouteIfMissing(ModSource src, ModTarget tgt, float defaultDepth) {
    return setRouteInternal(src, tgt, defaultDepth, false);
}

void ModulationMatrix::setSlotDepth(int slotIndex, float depth) {
    if (slotIndex < 0 || slotIndex >= kMaxSlots)
        return;
    slots[static_cast<size_t>(slotIndex)].depth.store(clampf(depth, -1.0f, 1.0f), std::memory_order_relaxed);
}

void ModulationMatrix::removeSlot(int slotIndex) {
    if (slotIndex < 0 || slotIndex >= kMaxSlots)
        return;
    slots[static_cast<size_t>(slotIndex)].active.store(false, std::memory_order_release);
}

void ModulationMatrix::removeRoutesForTarget(ModTarget tgt) {
    const int tgtInt = static_cast<int>(tgt);
    for (auto& s : slots) {
        if (s.active.load(std::memory_order_acquire) &&
            s.target.load(std::memory_order_relaxed) == tgtInt) {
            s.active.store(false, std::memory_order_release);
        }
    }
}

ModRoute ModulationMatrix::getSlot(int slotIndex) const {
    ModRoute r;
    if (slotIndex < 0 || slotIndex >= kMaxSlots)
        return r;
    const auto& s = slots[static_cast<size_t>(slotIndex)];
    r.slotIndex = slotIndex;
    r.active    = s.active.load(std::memory_order_acquire);
    r.source    = static_cast<ModSource>(s.source.load(std::memory_order_relaxed));
    r.target    = static_cast<ModTarget>(s.target.load(std::memory_order_relaxed));
    r.depth     = s.depth.load(std::memory_order_relaxed);
    return r;
}

std::vector<ModRoute> ModulationMatrix::getActiveRoutes() const {
    std::vector<ModRoute> result;
    result.reserve(kMaxSlots);
    for (int i = 0; i < kMaxSlots; ++i) {
        auto r = getSlot(i);
        if (r.active && r.target != ModTarget::None)
            result.push_back(r);
    }
    return result;
}

std::vector<ModRoute> ModulationMatrix::getRoutesForTarget(ModTarget tgt) const {
    std::vector<ModRoute> result;
    for (int i = 0; i < kMaxSlots; ++i) {
        auto r = getSlot(i);
        if (r.active && r.target == tgt)
            result.push_back(r);
    }
    return result;
}

void ModulationMatrix::clearOffsets() noexcept {
    audioTargetOffsets.fill(0.0f);
    for (auto& u : uiTargetOffsets)
        u.store(0.0f, std::memory_order_relaxed);
}

void ModulationMatrix::evaluateBlock(const ModulatorBank& modBank) noexcept {
    audioTargetOffsets.fill(0.0f);
    const auto& modVals = modBank.getAllValues();

    for (const auto& s : slots) {
        if (!s.active.load(std::memory_order_acquire))
            continue;

        const int srcIdx = s.source.load(std::memory_order_relaxed);
        const int tgtIdx = s.target.load(std::memory_order_relaxed);
        if (srcIdx < 0 || srcIdx >= static_cast<int>(ModSource::Count))
            continue;
        if (tgtIdx < 0 || tgtIdx >= static_cast<int>(ModTarget::Count))
            continue;

        const float depth = s.depth.load(std::memory_order_relaxed);
        audioTargetOffsets[static_cast<size_t>(tgtIdx)] += modVals[static_cast<size_t>(srcIdx)] * depth;
    }

    for (size_t i = 0; i < audioTargetOffsets.size(); ++i) {
        audioTargetOffsets[i] = clampf(audioTargetOffsets[i], -1.0f, 1.0f);
        uiTargetOffsets[i].store(audioTargetOffsets[i], std::memory_order_relaxed);
    }
}

float ModulationMatrix::applyModulation(float baseNormalized01, ModTarget tgt,
                                        const juce::NormalisableRange<float>& range) const noexcept {
    const float mod = getTargetOffset(tgt);
    const float totalNorm = clamp01(baseNormalized01 + mod);
    return range.convertFrom0to1(totalNorm);
}

void ModulationMatrix::getUiTargetDepthBounds(ModTarget tgt, float& negDepthOut, float& posDepthOut) const noexcept {
    negDepthOut = 0.0f;
    posDepthOut = 0.0f;
    const int tgtInt = static_cast<int>(tgt);
    if (tgtInt < 0 || tgtInt >= static_cast<int>(ModTarget::Count))
        return;

    for (const auto& s : slots) {
        if (!s.active.load(std::memory_order_acquire))
            continue;
        if (s.target.load(std::memory_order_relaxed) != tgtInt)
            continue;
        const float d = s.depth.load(std::memory_order_relaxed);
        if (d < 0.0f)
            negDepthOut += d;
        else
            posDepthOut += d;
    }
    negDepthOut = clampf(negDepthOut, -1.0f, 0.0f);
    posDepthOut = clampf(posDepthOut, 0.0f, 1.0f);
}

std::unique_ptr<juce::XmlElement> ModulationMatrix::toXml() const {
    auto xml = std::make_unique<juce::XmlElement>("ModMatrix");
    for (int i = 0; i < kMaxSlots; ++i) {
        auto r = getSlot(i);
        if (!r.active || r.target == ModTarget::None)
            continue;
        auto* el = xml->createNewChildElement("Route");
        el->setAttribute("source", static_cast<int>(r.source));
        el->setAttribute("target", modTargetParamId(r.target));
        el->setAttribute("depth", static_cast<double>(r.depth));
    }
    return xml;
}

void ModulationMatrix::fromXml(const juce::XmlElement& xml) {
    clearAll();
    for (auto* child : xml.getChildIterator()) {
        if (!child->hasTagName("Route"))
            continue;
        const int srcInt = child->getIntAttribute("source", -1);
        const auto tgtId = child->getStringAttribute("target");
        const float depth = static_cast<float>(child->getDoubleAttribute("depth", 0.0));
        const ModTarget tgt = modTargetFromParamId(tgtId);
        if (srcInt >= 0 && srcInt < static_cast<int>(ModSource::Count) && tgt != ModTarget::None) {
            addOrUpdateRoute(static_cast<ModSource>(srcInt), tgt, depth);
        }
    }
}

} // namespace monolith::dsp
