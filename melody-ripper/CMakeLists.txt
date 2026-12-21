cmake_minimum_required(VERSION 3.22)

# Statically link the MSVC runtime so users don't need to install redistributables
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(MelodyRipper VERSION 1.6.2)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
option(MELODY_RIPPER_TESTS "Build the tests and the preview renderer" OFF)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW ON)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(MelodyRipper
    COMPANY_NAME "MelodyRipper"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Mrip
    PLUGIN_CODE Mrp1
    FORMATS VST3
    PRODUCT_NAME "Melody Ripper")

file(GLOB PIANO CONFIGURE_DEPENDS Assets/piano/*.ogg Assets/bass/*.ogg Assets/guitar/*.ogg)
juce_add_binary_data(MelodyRipperAssets SOURCES
    ${PIANO}
    Assets/BodoniModa-SemiBold.ttf
    Assets/SchibstedGrotesk-Medium.ttf
    Assets/SchibstedGrotesk-Bold.ttf
    Assets/NotoMusic-Accidentals.ttf)

target_sources(MelodyRipper PRIVATE
    Source/Theory.cpp
    Source/Library.cpp
    Source/Generator.cpp
    Source/Piano.cpp
    Source/Bass.cpp
    Source/PluginProcessor.cpp
    Source/ui/Look.cpp
    Source/ui/Controls.cpp
    Source/ui/Reels.cpp
    Source/ui/Roll.cpp
    Source/ui/Sheet.cpp
    Source/ui/PluginEditor.cpp)

target_include_directories(MelodyRipper PUBLIC Source)

target_compile_definitions(MelodyRipper PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(MelodyRipper
    PRIVATE juce::juce_audio_utils MelodyRipperAssets
    PUBLIC juce::juce_recommended_config_flags)

if(MELODY_RIPPER_TESTS)
    enable_testing()
    foreach(tool tests preview bench film melq)
        add_executable(${tool} tests/${tool}.cpp)
        target_link_libraries(${tool} PRIVATE MelodyRipper juce::juce_audio_utils)
    endforeach()
    add_test(NAME engine COMMAND tests)
endif()
