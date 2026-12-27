#pragma once

#include <JuceHeader.h>
#include <array>
#include <cstdint>
#include <vector>

namespace monolith {

namespace ParamID {
    // Global & Voice
    inline constexpr const char* voiceMode     = "voice_mode";
    inline constexpr const char* droneLatch    = "drone_latch";
    inline constexpr const char* droneRoot     = "drone_root";
    inline constexpr const char* unisonDetune  = "unison_detune";
    inline constexpr const char* stereoSpread  = "stereo_spread";
    inline constexpr const char* analogDrift   = "analog_drift";
    inline constexpr const char* ampAttack     = "amp_attack";
    inline constexpr const char* ampRelease    = "amp_release";
    inline constexpr const char* tuningPreset  = "tuning_preset";
    inline constexpr const char* inputGain     = "input_gain";
    inline constexpr const char* masterGain    = "master_gain";

    // Layer A
    inline constexpr const char* aEnabled      = "a_enabled";
    inline constexpr const char* aAlgo         = "a_algo";
    inline constexpr const char* aPitch        = "a_pitch";
    inline constexpr const char* aFine         = "a_fine";
    inline constexpr const char* aTone         = "a_tone";
    inline constexpr const char* aTexture      = "a_texture";
    inline constexpr const char* aLevel        = "a_level";

    // Layer B
    inline constexpr const char* bEnabled      = "b_enabled";
    inline constexpr const char* bAlgo         = "b_algo";
    inline constexpr const char* bPitch        = "b_pitch";
    inline constexpr const char* bFine         = "b_fine";
    inline constexpr const char* bTone         = "b_tone";
    inline constexpr const char* bTexture      = "b_texture";
    inline constexpr const char* bLevel        = "b_level";

    // Morph Core
    inline constexpr const char* morphX        = "morph_x";
    inline constexpr const char* morphY        = "morph_y";
    inline constexpr const char* morphMode     = "morph_mode";

    // Spectral Engine
    inline constexpr const char* specEnabled   = "spec_enabled";
    inline constexpr const char* specFreeze    = "spec_freeze";
    inline constexpr const char* specSmear     = "spec_smear";
    inline constexpr const char* specShift     = "spec_shift";
    inline constexpr const char* specTilt      = "spec_tilt";
    inline constexpr const char* specMix       = "spec_mix";

    // Tape & Mechanical Wear
    inline constexpr const char* tapeEnabled   = "tape_enabled";
    inline constexpr const char* tapeWow       = "tape_wow";
    inline constexpr const char* tapeWear      = "tape_wear";
    inline constexpr const char* tapeSat       = "tape_sat";
    inline constexpr const char* tapeDecimate  = "tape_decimate";

    // Dual Filter Matrix
    inline constexpr const char* fltEnabled    = "flt_enabled";
    inline constexpr const char* fltTopology   = "flt_topology";
    inline constexpr const char* flt1Type      = "flt1_type";
    inline constexpr const char* flt1Cutoff    = "flt1_cutoff";
    inline constexpr const char* flt1Res       = "flt1_res";
    inline constexpr const char* flt2Type      = "flt2_type";
    inline constexpr const char* flt2Cutoff    = "flt2_cutoff";
    inline constexpr const char* flt2Res       = "flt2_res";
    inline constexpr const char* fltDrive      = "flt_drive";

    // Abyssal FDN Reverb & Micro-Looper
    inline constexpr const char* revEnabled    = "rev_enabled";
    inline constexpr const char* revSize       = "rev_size";
    inline constexpr const char* revDecay      = "rev_decay";
    inline constexpr const char* revDamp       = "rev_damp";
    inline constexpr const char* revShimmer    = "rev_shimmer";
    inline constexpr const char* revLoopPitch  = "rev_loop_pitch";
    inline constexpr const char* revMix        = "rev_mix";

    // Modulators
    inline constexpr const char* modEnabled    = "mod_enabled";
    inline constexpr const char* lfo1Rate      = "lfo1_rate";
    inline constexpr const char* lfo1Shape     = "lfo1_shape";
    inline constexpr const char* lfo2Rate      = "lfo2_rate";
    inline constexpr const char* lfo2Shape     = "lfo2_shape";
    inline constexpr const char* chaosType     = "chaos_type";
    inline constexpr const char* chaosSpeed    = "chaos_speed";
    inline constexpr const char* turingRate    = "turing_rate";
    inline constexpr const char* turingLock    = "turing_lock";
    inline constexpr const char* turingSlew    = "turing_slew";
    inline constexpr const char* envAttack     = "env_attack";
    inline constexpr const char* envRelease    = "env_release";
    inline constexpr const char* envSource     = "env_source";

    // Scene Performance
    inline constexpr const char* sceneMorph    = "scene_morph";
} // namespace ParamID

enum class ModSource : int {
    Lfo1 = 0,
    Lfo2,
    ChaosX,
    ChaosY,
    ChaosZ,
    Turing,
    EnvFollower,
    MpeAftertouch,
    Count
};

inline const char* modSourceName(ModSource s) noexcept {
    switch (s) {
        case ModSource::Lfo1:          return "LFO 1";
        case ModSource::Lfo2:          return "LFO 2";
        case ModSource::ChaosX:        return "CHAOS X";
        case ModSource::ChaosY:        return "CHAOS Y";
        case ModSource::ChaosZ:        return "CHAOS Z";
        case ModSource::Turing:        return "TURING";
        case ModSource::EnvFollower:   return "ENV FOL";
        case ModSource::MpeAftertouch: return "MPE / AT";
        default:                       return "NONE";
    }
}

inline const char* modSourceShort(ModSource s) noexcept {
    switch (s) {
        case ModSource::Lfo1:          return "L1";
        case ModSource::Lfo2:          return "L2";
        case ModSource::ChaosX:        return "CX";
        case ModSource::ChaosY:        return "CY";
        case ModSource::ChaosZ:        return "CZ";
        case ModSource::Turing:        return "TR";
        case ModSource::EnvFollower:   return "EV";
        case ModSource::MpeAftertouch: return "MP";
        default:                       return "--";
    }
}

enum class ModTarget : int {
    None = -1,
    APitch = 0,
    AFine,
    ATone,
    ATexture,
    ALevel,
    BPitch,
    BFine,
    BTone,
    BTexture,
    BLevel,
    MorphX,
    MorphY,
    SpecSmear,
    SpecShift,
    SpecTilt,
    SpecMix,
    TapeWow,
    TapeWear,
    TapeSat,
    TapeDecimate,
    Flt1Cutoff,
    Flt1Res,
    Flt2Cutoff,
    Flt2Res,
    FltDrive,
    RevSize,
    RevDecay,
    RevDamp,
    RevShimmer,
    RevMix,
    UnisonDetune,
    StereoSpread,
    AnalogDrift,
    Count
};

struct ModTargetInfo {
    ModTarget target;
    const char* paramId;
    const char* label;
};

inline constexpr std::array<ModTargetInfo, static_cast<size_t>(ModTarget::Count)> kModTargetTable {{
    { ModTarget::APitch,       ParamID::aPitch,       "A PITCH" },
    { ModTarget::AFine,        ParamID::aFine,        "A FINE" },
    { ModTarget::ATone,        ParamID::aTone,        "A TONE" },
    { ModTarget::ATexture,     ParamID::aTexture,     "A TEXTURE" },
    { ModTarget::ALevel,       ParamID::aLevel,       "A LEVEL" },
    { ModTarget::BPitch,       ParamID::bPitch,       "B PITCH" },
    { ModTarget::BFine,        ParamID::bFine,        "B FINE" },
    { ModTarget::BTone,        ParamID::bTone,        "B TONE" },
    { ModTarget::BTexture,     ParamID::bTexture,     "B TEXTURE" },
    { ModTarget::BLevel,       ParamID::bLevel,       "B LEVEL" },
    { ModTarget::MorphX,       ParamID::morphX,       "MORPH X" },
    { ModTarget::MorphY,       ParamID::morphY,       "MORPH Y" },
    { ModTarget::SpecSmear,    ParamID::specSmear,    "SPEC SMEAR" },
    { ModTarget::SpecShift,    ParamID::specShift,    "SPEC SHIFT" },
    { ModTarget::SpecTilt,     ParamID::specTilt,     "SPEC TILT" },
    { ModTarget::SpecMix,      ParamID::specMix,      "SPEC MIX" },
    { ModTarget::TapeWow,      ParamID::tapeWow,      "TAPE WOW" },
    { ModTarget::TapeWear,     ParamID::tapeWear,     "TAPE WEAR" },
    { ModTarget::TapeSat,      ParamID::tapeSat,      "TAPE SAT" },
    { ModTarget::TapeDecimate, ParamID::tapeDecimate, "DECIMATE" },
    { ModTarget::Flt1Cutoff,   ParamID::flt1Cutoff,   "FLT1 FREQ" },
    { ModTarget::Flt1Res,      ParamID::flt1Res,      "FLT1 RES" },
    { ModTarget::Flt2Cutoff,   ParamID::flt2Cutoff,   "FLT2 FREQ" },
    { ModTarget::Flt2Res,      ParamID::flt2Res,      "FLT2 RES" },
    { ModTarget::FltDrive,     ParamID::fltDrive,     "FLT DRIVE" },
    { ModTarget::RevSize,      ParamID::revSize,      "REV SIZE" },
    { ModTarget::RevDecay,     ParamID::revDecay,     "REV DECAY" },
    { ModTarget::RevDamp,      ParamID::revDamp,      "REV DAMP" },
    { ModTarget::RevShimmer,   ParamID::revShimmer,   "SHIMMER" },
    { ModTarget::RevMix,       ParamID::revMix,       "REV MIX" },
    { ModTarget::UnisonDetune, ParamID::unisonDetune, "DETUNE" },
    { ModTarget::StereoSpread, ParamID::stereoSpread, "SPREAD" },
    { ModTarget::AnalogDrift,  ParamID::analogDrift,  "DRIFT" }
}};

inline ModTarget modTargetFromParamId(const juce::String& id) noexcept {
    for (const auto& info : kModTargetTable) {
        if (id == info.paramId)
            return info.target;
    }
    return ModTarget::None;
}

inline const char* modTargetLabel(ModTarget t) noexcept {
    const int idx = static_cast<int>(t);
    if (idx >= 0 && idx < static_cast<int>(ModTarget::Count))
        return kModTargetTable[static_cast<size_t>(idx)].label;
    return "NONE";
}

inline const char* modTargetParamId(ModTarget t) noexcept {
    const int idx = static_cast<int>(t);
    if (idx >= 0 && idx < static_cast<int>(ModTarget::Count))
        return kModTargetTable[static_cast<size_t>(idx)].paramId;
    return "";
}

inline constexpr int kNumEngineAlgos = 18;

inline constexpr bool isExternalInputAlgo(int algo) noexcept {
    return algo >= 12 && algo <= 15;
}

inline juce::StringArray getEngineAlgoChoices() {
    return {
        "01 Bowed Waveguide",
        "02 Saw/Pulse Swarm",
        "03 Sub-Harm Organ",
        "04 Phase-Mod Bells",
        "05 Formant Choir",
        "06 Harmonic Chord",
        "07 Geiger Cloud",
        "08 Tape Hiss Band",
        "09 Bit-Crush Hum",
        "10 Resonant Tube",
        "11 Hydro Cavitation",
        "12 Scrape FM Metal",
        "13 In: +36dB Tube",
        "14 In: Pitch Reson",
        "15 In: 8B Vocoder",
        "16 In: Tape Tank",
        "17 Lab Sine Osc",
        "18 Heterodyne Drift"
    };
}

inline juce::StringArray getMorphModeChoices() {
    return { "Auto X/Y", "Blend Only", "Ring Mod", "Spectral X-Conv" };
}

inline juce::StringArray getVoiceModeChoices() {
    return { "Poly 6V", "Monolith Drone" };
}

inline juce::StringArray getTuningPresetChoices() {
    return {
        "12-TET Equal",
        "Just Intonation",
        "Slendro 5-Tone",
        "Dark Phrygian",
        "Bohlen-Pierce",
        "Hydrophone Harm",
        "Custom (.scl/.kbm)"
    };
}

inline juce::StringArray getFilterTopologyChoices() {
    return { "Series", "Parallel", "Stereo Split" };
}

inline juce::StringArray getFilterTypeChoices() {
    return { "LP", "BP", "HP", "Notch", "Comb" };
}

inline juce::StringArray getLfoShapeChoices() {
    return { "Sine", "Triangle", "Ramp", "Smooth Rand", "S&H" };
}

inline juce::StringArray getChaosTypeChoices() {
    return { "Lorenz", "Rossler" };
}

inline juce::StringArray getLoopPitchChoices() {
    return { "-12 st", "-7 st", "-5 st", "0 st", "+7 st", "+12 st" };
}

inline float loopPitchSemitones(int idx) noexcept {
    static constexpr std::array<float, 6> kPitches { -12.0f, -7.0f, -5.0f, 0.0f, 7.0f, 12.0f };
    if (idx < 0) idx = 0;
    if (idx >= static_cast<int>(kPitches.size())) idx = static_cast<int>(kPitches.size()) - 1;
    return kPitches[static_cast<size_t>(idx)];
}

enum class FxStage : int {
    Spectral = 0,
    Tape     = 1,
    Filter   = 2,
    Reverb   = 3,
    Count    = 4
};

inline constexpr std::array<int, 4> kDefaultFxOrder { 0, 1, 2, 3 };

inline constexpr bool isValidFxOrder(const std::array<int, 4>& order) noexcept {
    uint32_t seen = 0u;
    for (int s : order) {
        if (s < 0 || s >= 4)
            return false;
        seen |= (1u << static_cast<uint32_t>(s));
    }
    return seen == 0xFu;
}

inline constexpr uint32_t packFxOrder(const std::array<int, 4>& order) noexcept {
    return (static_cast<uint32_t>(order[0]) & 0xFFu)
         | ((static_cast<uint32_t>(order[1]) & 0xFFu) << 8)
         | ((static_cast<uint32_t>(order[2]) & 0xFFu) << 16)
         | ((static_cast<uint32_t>(order[3]) & 0xFFu) << 24);
}

inline constexpr std::array<int, 4> unpackFxOrder(uint32_t packed) noexcept {
    std::array<int, 4> out {
        static_cast<int>(packed & 0xFFu),
        static_cast<int>((packed >> 8) & 0xFFu),
        static_cast<int>((packed >> 16) & 0xFFu),
        static_cast<int>((packed >> 24) & 0xFFu)
    };
    return isValidFxOrder(out) ? out : kDefaultFxOrder;
}

inline const char* fxStageShortName(int stage) noexcept {
    switch (static_cast<FxStage>(stage)) {
        case FxStage::Spectral: return "SPECTRAL";
        case FxStage::Tape:     return "TAPE";
        case FxStage::Filter:   return "FILTER";
        case FxStage::Reverb:   return "REVERB";
        default:                return "FX";
    }
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    auto makeFloat = [&](const char* id, const char* name, float minV, float maxV, float defV,
                         float skew = 1.0f, const char* unit = "") {
        juce::NormalisableRange<float> range(minV, maxV, 0.0f, skew);
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{ id, 1 }, name, range, defV,
            juce::AudioParameterFloatAttributes().withLabel(unit)));
    };

    auto makeChoice = [&](const char* id, const char* name, const juce::StringArray& choices, int defIdx) {
        params.push_back(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID{ id, 1 }, name, choices, defIdx));
    };

    auto makeBool = [&](const char* id, const char* name, bool defVal) {
        params.push_back(std::make_unique<juce::AudioParameterBool>(
            juce::ParameterID{ id, 1 }, name, defVal));
    };

    auto makeInt = [&](const char* id, const char* name, int minV, int maxV, int defV) {
        params.push_back(std::make_unique<juce::AudioParameterInt>(
            juce::ParameterID{ id, 1 }, name, minV, maxV, defV));
    };

    // Global & Voice
    makeChoice(ParamID::voiceMode, "Voice Mode", getVoiceModeChoices(), 1);
    makeBool(ParamID::droneLatch, "Drone Latch", true);
    makeInt(ParamID::droneRoot, "Drone Root", 24, 72, 36);
    makeFloat(ParamID::unisonDetune, "Unison Detune", 0.0f, 100.0f, 22.0f, 1.0f, "ct");
    makeFloat(ParamID::stereoSpread, "Stereo Spread", 0.0f, 1.0f, 0.72f);
    makeFloat(ParamID::analogDrift, "Analog Drift", 0.0f, 1.0f, 0.28f);
    makeFloat(ParamID::ampAttack, "Amp Attack", 0.005f, 8.0f, 0.45f, 0.35f, "s");
    makeFloat(ParamID::ampRelease, "Amp Release", 0.05f, 15.0f, 2.2f, 0.35f, "s");
    makeChoice(ParamID::tuningPreset, "Tuning Scale", getTuningPresetChoices(), 0);
    makeFloat(ParamID::inputGain, "Input Gain", -24.0f, 24.0f, 0.0f, 1.0f, "dB");
    makeFloat(ParamID::masterGain, "Master Gain", -36.0f, 6.0f, -6.0f, 1.0f, "dB");

    // Layer A
    auto algos = getEngineAlgoChoices();
    makeBool(ParamID::aEnabled, "Engine A Power", true);
    makeChoice(ParamID::aAlgo, "Layer A Engine", algos, 0);
    makeFloat(ParamID::aPitch, "Layer A Pitch", -24.0f, 24.0f, 0.0f, 1.0f, "st");
    makeFloat(ParamID::aFine, "Layer A Fine", -100.0f, 100.0f, 0.0f, 1.0f, "ct");
    makeFloat(ParamID::aTone, "Layer A Tone", 0.0f, 1.0f, 0.48f);
    makeFloat(ParamID::aTexture, "Layer A Texture", 0.0f, 1.0f, 0.55f);
    makeFloat(ParamID::aLevel, "Layer A Level", 0.0f, 1.0f, 0.85f);

    // Layer B
    makeBool(ParamID::bEnabled, "Engine B Power", true);
    makeChoice(ParamID::bAlgo, "Layer B Engine", algos, 10);
    makeFloat(ParamID::bPitch, "Layer B Pitch", -24.0f, 24.0f, -12.0f, 1.0f, "st");
    makeFloat(ParamID::bFine, "Layer B Fine", -100.0f, 100.0f, 4.0f, 1.0f, "ct");
    makeFloat(ParamID::bTone, "Layer B Tone", 0.0f, 1.0f, 0.42f);
    makeFloat(ParamID::bTexture, "Layer B Texture", 0.0f, 1.0f, 0.62f);
    makeFloat(ParamID::bLevel, "Layer B Level", 0.0f, 1.0f, 0.80f);

    // Morph Core
    makeFloat(ParamID::morphX, "Morph X", 0.0f, 1.0f, 0.42f);
    makeFloat(ParamID::morphY, "Morph Y", 0.0f, 1.0f, 0.35f);
    makeChoice(ParamID::morphMode, "Morph Mode", getMorphModeChoices(), 0);

    // Spectral Engine
    makeBool(ParamID::specEnabled, "Spectral Power", true);
    makeBool(ParamID::specFreeze, "Spectral Freeze", false);
    makeFloat(ParamID::specSmear, "Spectral Smear", 0.0f, 1.0f, 0.38f);
    makeFloat(ParamID::specShift, "Formant Shift", -12.0f, 12.0f, 0.0f, 1.0f, "st");
    makeFloat(ParamID::specTilt, "Spectral Tilt", -1.0f, 1.0f, -0.15f);
    makeFloat(ParamID::specMix, "Spectral Mix", 0.0f, 1.0f, 0.45f);

    // Tape & Mechanical Wear
    makeBool(ParamID::tapeEnabled, "Tape Power", true);
    makeFloat(ParamID::tapeWow, "Tape Wow/Flutter", 0.0f, 1.0f, 0.22f);
    makeFloat(ParamID::tapeWear, "Tape Dropouts", 0.0f, 1.0f, 0.14f);
    makeFloat(ParamID::tapeSat, "Tape Bias Sat", 0.0f, 1.0f, 0.30f);
    makeFloat(ParamID::tapeDecimate, "SR Decimation", 0.0f, 1.0f, 0.05f);

    // Dual Filter Matrix
    makeBool(ParamID::fltEnabled, "Filter Power", true);
    makeChoice(ParamID::fltTopology, "Filter Topology", getFilterTopologyChoices(), 0);
    makeChoice(ParamID::flt1Type, "Filter 1 Type", getFilterTypeChoices(), 0);
    makeFloat(ParamID::flt1Cutoff, "Filter 1 Cutoff", 20.0f, 20000.0f, 2400.0f, 0.28f, "Hz");
    makeFloat(ParamID::flt1Res, "Filter 1 Res", 0.0f, 0.98f, 0.28f);
    makeChoice(ParamID::flt2Type, "Filter 2 Type", getFilterTypeChoices(), 1);
    makeFloat(ParamID::flt2Cutoff, "Filter 2 Cutoff", 20.0f, 20000.0f, 780.0f, 0.28f, "Hz");
    makeFloat(ParamID::flt2Res, "Filter 2 Res", 0.0f, 0.98f, 0.35f);
    makeFloat(ParamID::fltDrive, "Filter Drive", 0.0f, 1.0f, 0.22f);

    // Abyssal FDN Reverb & Micro-Looper
    makeBool(ParamID::revEnabled, "Reverb Power", true);
    makeFloat(ParamID::revSize, "Reverb Size", 0.2f, 2.0f, 1.15f);
    makeFloat(ParamID::revDecay, "Reverb Decay", 0.0f, 1.0f, 0.78f);
    makeFloat(ParamID::revDamp, "Reverb Damping", 0.0f, 1.0f, 0.55f);
    makeFloat(ParamID::revShimmer, "Loop Shimmer", 0.0f, 1.0f, 0.32f);
    makeChoice(ParamID::revLoopPitch, "Loop Pitch", getLoopPitchChoices(), 0);
    makeFloat(ParamID::revMix, "Reverb Mix", 0.0f, 1.0f, 0.42f);

    // Modulators (LFO cycles up to 10 minutes = 1/600 Hz = 0.0016667 Hz)
    makeBool(ParamID::modEnabled, "Modulation Power", true);
    auto lfoShapes = getLfoShapeChoices();
    makeFloat(ParamID::lfo1Rate, "LFO 1 Rate", 0.0016667f, 20.0f, 0.08f, 0.20f, "Hz");
    makeChoice(ParamID::lfo1Shape, "LFO 1 Shape", lfoShapes, 3);
    makeFloat(ParamID::lfo2Rate, "LFO 2 Rate", 0.0016667f, 20.0f, 0.025f, 0.20f, "Hz");
    makeChoice(ParamID::lfo2Shape, "LFO 2 Shape", lfoShapes, 0);
    makeChoice(ParamID::chaosType, "Chaos Model", getChaosTypeChoices(), 0);
    makeFloat(ParamID::chaosSpeed, "Chaos Speed", 0.02f, 4.0f, 0.65f, 0.5f);
    makeFloat(ParamID::turingRate, "Turing Rate", 0.05f, 24.0f, 2.2f, 0.35f, "Hz");
    makeFloat(ParamID::turingLock, "Turing Lock", 0.0f, 1.0f, 0.65f);
    makeFloat(ParamID::turingSlew, "Turing Slew", 0.0f, 1.0f, 0.25f);
    makeFloat(ParamID::envAttack, "Env Fol Attack", 0.002f, 0.5f, 0.018f, 0.4f, "s");
    makeFloat(ParamID::envRelease, "Env Fol Release", 0.02f, 3.0f, 0.28f, 0.4f, "s");
    makeChoice(ParamID::envSource, "Env Fol Source", { "Synth Bus", "Live Input" }, 0);

    // Scene Performance
    makeFloat(ParamID::sceneMorph, "Scene Morph", 0.0f, 3.0f, 0.0f);

    return { params.begin(), params.end() };
}

} // namespace monolith
