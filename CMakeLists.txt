cmake_minimum_required(VERSION 3.22)
project(CoreSynth VERSION 1.0.0)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(CoreSynth
    COMPANY_NAME "Edgars Dzenis"
    BUNDLE_ID "com.edgarsdzenis.coresynth"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    PLUGIN_MANUFACTURER_CODE Edgs
    PLUGIN_CODE CrSy
    FORMATS VST3 Standalone
    PRODUCT_NAME "CORE-SYNTH")

target_sources(CoreSynth PRIVATE Processor.cpp Editor.cpp)
target_compile_definitions(CoreSynth PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(CoreSynth
    PRIVATE juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags)

include(CTest)
if(BUILD_TESTING)
    add_executable(OscillatorRackTests tests/OscillatorRackTests.cpp)
    target_include_directories(OscillatorRackTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_features(OscillatorRackTests PRIVATE cxx_std_17)
    target_link_libraries(OscillatorRackTests PRIVATE Threads::Threads)
    add_test(NAME OscillatorRackTests COMMAND OscillatorRackTests)

    add_executable(PluginRackStateTests tests/PluginRackStateTests.cpp)
    target_include_directories(PluginRackStateTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_features(PluginRackStateTests PRIVATE cxx_std_17)
    target_link_libraries(PluginRackStateTests
        PRIVATE CoreSynth juce::juce_audio_utils juce::juce_dsp)
    add_test(NAME PluginRackStateTests COMMAND PluginRackStateTests)
endif()

