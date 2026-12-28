cmake_minimum_required(VERSION 3.22)

if(CMAKE_HOST_APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS deployment version")
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS architectures (Universal Binary)")
endif()

project(Monolith VERSION 1.1.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.8
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(JUCE)

FetchContent_Declare(
    clap-juce-extensions
    GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git
    GIT_TAG        3837f4a6ed2ab0ba46aba69ae5b7041c7c64ce74
    GIT_SUBMODULES_RECURSE TRUE
)
FetchContent_MakeAvailable(clap-juce-extensions)

set(MONOLITH_DSP_SOURCES
    Source/DSP/MicrotonalTuning.cpp
    Source/DSP/EngineAlgorithms.cpp
    Source/DSP/DualMorphVoice.cpp
    Source/DSP/PolyDroneSynth.cpp
    Source/DSP/SpectralEngine.cpp
    Source/DSP/TapeDegradation.cpp
    Source/DSP/DualFilterMatrix.cpp
    Source/DSP/AbyssalReverb.cpp
    Source/DSP/Modulators.cpp
    Source/DSP/ModulationMatrix.cpp
    Source/State/SceneManager.cpp
)

set(MONOLITH_UI_SOURCES
    Source/UI/BrutalistLookAndFeel.cpp
    Source/UI/ModulatedKnob.cpp
    Source/UI/MorphXYPad.cpp
    Source/UI/LissajousScope.cpp
    Source/UI/WaterfallSpectrogram.cpp
    Source/UI/ModMatrixPanel.cpp
    Source/UI/SceneMorphBar.cpp
)

set(MONOLITH_PLUGIN_SOURCES
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    ${MONOLITH_DSP_SOURCES}
    ${MONOLITH_UI_SOURCES}
)

if(APPLE)
    set(MONOLITH_FORMATS VST3 AU Standalone)
    set(MONOLITH_FX_FORMATS VST3 AU)
else()
    set(MONOLITH_FORMATS VST3 Standalone)
    set(MONOLITH_FX_FORMATS VST3)
endif()

set(MONOLITH_RELEASE_OPT_FLAGS
    $<$<AND:$<CXX_COMPILER_ID:MSVC>,$<CONFIG:Release>>:/O2;/Oi;/Ot;/fp:fast>
    $<$<AND:$<CXX_COMPILER_ID:Clang,AppleClang,GNU>,$<CONFIG:Release>>:-O3>
)

juce_add_plugin(Monolith
    COMPANY_NAME                "Forgery"
    BUNDLE_ID                   "com.forgery.monolith"
    PLUGIN_MANUFACTURER_CODE    Frgy
    PLUGIN_CODE                 Mnl9
    PRODUCT_NAME                "Monolith"
    FORMATS                     ${MONOLITH_FORMATS}
    IS_SYNTH                    TRUE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    VST3_CATEGORIES             Instrument Synth Fx
    COPY_PLUGIN_AFTER_BUILD     FALSE
)

target_sources(Monolith PRIVATE ${MONOLITH_PLUGIN_SOURCES})

target_include_directories(Monolith PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/Source
)

target_compile_definitions(Monolith PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    NOMINMAX
)

target_compile_options(Monolith PRIVATE
    ${MONOLITH_RELEASE_OPT_FLAGS}
)

target_link_libraries(Monolith
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

juce_generate_juce_header(Monolith)

clap_juce_extensions_plugin(
    TARGET Monolith
    CLAP_ID "com.forgery.monolith"
    CLAP_FEATURES instrument synthesizer "audio-effect" stereo
)

# Dedicated Effect-classified build (IS_SYNTH FALSE) for hosts like FL Studio
# that only route main stereo audio inputs into Effect-classified plugins
juce_add_plugin(MonolithFX
    COMPANY_NAME                "Forgery"
    BUNDLE_ID                   "com.forgery.monolith-fx"
    PLUGIN_MANUFACTURER_CODE    Frgy
    PLUGIN_CODE                 MnFx
    PRODUCT_NAME                "Monolith FX"
    FORMATS                     ${MONOLITH_FX_FORMATS}
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    VST3_CATEGORIES             Fx Filter Reverb Distortion
    COPY_PLUGIN_AFTER_BUILD     FALSE
)

target_sources(MonolithFX PRIVATE ${MONOLITH_PLUGIN_SOURCES})

target_include_directories(MonolithFX PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/Source
)

target_compile_definitions(MonolithFX PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    NOMINMAX
)

target_compile_options(MonolithFX PRIVATE
    ${MONOLITH_RELEASE_OPT_FLAGS}
)

target_link_libraries(MonolithFX
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

juce_generate_juce_header(MonolithFX)

clap_juce_extensions_plugin(
    TARGET MonolithFX
    CLAP_ID "com.forgery.monolith-fx"
    CLAP_FEATURES "audio-effect" filter reverb distortion stereo
)

# Headless DSP Smoke & Verification Test Console Executable
juce_add_console_app(Monolith_DspSmokeTest
    PRODUCT_NAME "Monolith_DspSmokeTest"
)

target_sources(Monolith_DspSmokeTest PRIVATE
    Tests/DspSmokeTest.cpp
    ${MONOLITH_DSP_SOURCES}
)

target_include_directories(Monolith_DspSmokeTest PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/Source
)

target_compile_definitions(Monolith_DspSmokeTest PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    MONOLITH_BUILD_DIR="${CMAKE_BINARY_DIR}"
    NOMINMAX
)

target_compile_options(Monolith_DspSmokeTest PRIVATE
    ${MONOLITH_RELEASE_OPT_FLAGS}
)

target_link_libraries(Monolith_DspSmokeTest
    PRIVATE
        juce::juce_audio_basics
        juce::juce_audio_formats
        juce::juce_audio_processors
        juce::juce_dsp
        juce::juce_core
        juce::juce_data_structures
        juce::juce_events
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

juce_generate_juce_header(Monolith_DspSmokeTest)

# Adversarial Hearing/Speaker Safety, Spike & Glitch Verification Console Executable
juce_add_console_app(Monolith_DspSafetyTest
    PRODUCT_NAME "Monolith_DspSafetyTest"
)

target_sources(Monolith_DspSafetyTest PRIVATE
    Tests/DspSafetyTest.cpp
    ${MONOLITH_PLUGIN_SOURCES}
)

target_include_directories(Monolith_DspSafetyTest PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/Source
)

target_compile_definitions(Monolith_DspSafetyTest PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JucePlugin_IsSynth=1
    JucePlugin_Name="Monolith"
    NOMINMAX
)

target_compile_options(Monolith_DspSafetyTest PRIVATE
    ${MONOLITH_RELEASE_OPT_FLAGS}
)

target_link_libraries(Monolith_DspSafetyTest
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

juce_generate_juce_header(Monolith_DspSafetyTest)
