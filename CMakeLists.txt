cmake_minimum_required(VERSION 3.22)

# Must be set before project(): the oldest macOS the plug-in will load on.
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "Minimum macOS version")

project(ArtFreq VERSION 0.12.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Windows (MSVC): link the C and C++ runtime into each binary, so the plug-ins need no Visual C++
# redistributable on the buyer's machine. Set before any target (JUCE's included) is created:
# targets take it from here when they are made. CI checks the plug-ins' imports.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

option(ARTFREQ_BUILD_TESTS "Build the test runner" ON)
option(ARTFREQ_BUILD_TOOLS "Build the headless UI snapshot tool and the lows and carving labs" ON)
option(ARTFREQ_COPY_PLUGIN_AFTER_BUILD "Copy the built plug-in into the user's VST3 folder" OFF)
option(ARTFREQ_ENABLE_LTO "Enable link-time optimisation in Release builds" ON)

# ---------------------------------------------------------------------------
# JUCE (pinned). Point FETCHCONTENT_SOURCE_DIR_JUCE at a local checkout to
# skip the download (FetchContent applies no patch to such a checkout: apply
# the ones in cmake/patches yourself, with git apply).
#
# Patches (cmake/patches):
#   juce-au-nonparam-dirty.patch  The Audio Unit wrapper drops a change that is
#       only nonParameterStateChanged, so Logic Pro and GarageBand would never
#       hear that the drawing changed (it is not a parameter) and could close a
#       project without offering to save it. Patched, it posts
#       kAudioUnitProperty_ClassInfo, as it does for the other changes.
# ---------------------------------------------------------------------------
include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.15
    GIT_SHALLOW    TRUE
    PATCH_COMMAND  ${CMAKE_COMMAND}
                   -DPATCH=${CMAKE_CURRENT_SOURCE_DIR}/cmake/patches/juce-au-nonparam-dirty.patch
                   -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/ApplyJucePatch.cmake)
FetchContent_MakeAvailable(JUCE)

# Only the Audio Units (macOS) need the patch, and a release must have it: a macOS build from an
# unpatched checkout stops here unless told otherwise.
option(ARTFREQ_ALLOW_UNPATCHED_JUCE "Build the Audio Units from a JUCE without cmake/patches applied" OFF)
file(STRINGS "${juce_SOURCE_DIR}/modules/juce_audio_plugin_client/juce_audio_plugin_client_AU_1.mm"
     ARTFREQ_JUCE_AU_PATCHED REGEX "nonParameterStateChangedFlag")
if(NOT ARTFREQ_JUCE_AU_PATCHED)
    if(APPLE AND NOT ARTFREQ_ALLOW_UNPATCHED_JUCE)
        message(FATAL_ERROR "JUCE at ${juce_SOURCE_DIR} lacks cmake/patches/juce-au-nonparam-dirty.patch: "
                            "apply it (git -C <JUCE> apply <patch>), or configure with "
                            "-DARTFREQ_ALLOW_UNPATCHED_JUCE=ON for a build whose Audio Units do not tell "
                            "Logic Pro that the drawing changed.")
    endif()
    message(STATUS "JUCE without cmake/patches/juce-au-nonparam-dirty.patch (it only matters to the Audio Units)")
endif()

# ---------------------------------------------------------------------------
# Sources
# ---------------------------------------------------------------------------
# core: the drawing (document, text, images, compositing, the frequency scale) and the
#       plan that turns it into sound. No audio-thread code, no UI widgets.
# dsp:  everything the audio thread runs, plus the offline WAV export and the live analyser.
# ui:   the editor.
file(GLOB_RECURSE ARTFREQ_CORE_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/core/*.cpp")
file(GLOB_RECURSE ARTFREQ_DSP_SOURCES  CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/dsp/*.cpp")
file(GLOB_RECURSE ARTFREQ_UI_SOURCES   CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/ui/*.cpp")
# The fonts: Space Grotesk and DM Mono for the UI, the art fonts for text in the drawing, and Noto Emoji
# Bold for the emoji in that text (monochrome outlines, the same on every system; made from the
# npm package @fontsource/noto-emoji by tools/make_noto_emoji.py). Their licences are beside them.
file(GLOB         ARTFREQ_FONT_ASSETS  CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/*.ttf")

set(ARTFREQ_PLUGIN_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/src/PluginProcessor.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/Parameters.cpp)

set(ARTFREQ_COMMON_DEFINITIONS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1
    ARTFREQ_VERSION_STRING="${PROJECT_VERSION}")

juce_add_binary_data(ArtFreqAssets
    HEADER_NAME ArtFreqAssets.h
    NAMESPACE   ArtFreqAssets
    SOURCES     ${ARTFREQ_FONT_ASSETS})

add_library(ArtFreqBuildFlags INTERFACE)
target_link_libraries(ArtFreqBuildFlags INTERFACE
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
if(ARTFREQ_ENABLE_LTO)
    target_link_libraries(ArtFreqBuildFlags INTERFACE juce::juce_recommended_lto_flags)
endif()
# MSVC reads a source file without a byte order mark in the system's code page; read every
# file as UTF-8 (as GCC and Clang do), and keep string literals UTF-8.
target_compile_options(ArtFreqBuildFlags INTERFACE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)

set(ARTFREQ_JUCE_MODULES
    juce::juce_audio_processors
    juce::juce_audio_formats
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_gui_basics
    juce::juce_gui_extra)

# license: activation and the signed licence (src/license/README.md). Self-contained, it needs only
# JUCE (juce_cryptography for SHA-256), so the same folder goes into the other AnyMeans plug-ins.
# Everything that builds the processor builds it: both plug-ins, the tests and the tools.
file(GLOB ARTFREQ_LICENSE_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/license/*.cpp")
list(APPEND ARTFREQ_PLUGIN_SOURCES ${ARTFREQ_LICENSE_SOURCES})
list(APPEND ARTFREQ_JUCE_MODULES juce::juce_cryptography)

# update: the daily update check (docs/DESIGN.md, "Update check"). Built into everything that builds
# the editor, but it reaches the store's server, the user's settings file and the browser only in the
# plug-ins (ARTFREQ_UPDATE_CHECK_ONLINE, below): the tests and the tools give it fakes or nothing.
file(GLOB ARTFREQ_UPDATE_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/update/*.cpp")
list(APPEND ARTFREQ_PLUGIN_SOURCES ${ARTFREQ_UPDATE_SOURCES})

# ---------------------------------------------------------------------------
# The plug-ins: one code base, registered twice, because hosts decide from a VST3's category
# where it may go (Ableton Live, FL Studio and Cubase offer instruments only on MIDI /
# instrument tracks and effects only on audio tracks, buses and the master):
#
#   ArtFreq     an instrument: it makes the sound whose spectrogram is the drawing.
#   ArtFreq FX  an audio effect: it carves the drawing into the audio coming in (or plays it
#               on top). It also takes MIDI, for the hosts that send MIDI to effects.
#
# The same processor and editor (PluginProcessor.h: a Variant flag); each target only adds
# its own createPluginFilter (src/plugin/).
#
# Formats: VST3 everywhere, and on macOS an Audio Unit (version 2) as well, for Logic Pro,
# GarageBand and MainStage, which load no VST3. An Audio Unit's type decides where Logic
# offers it, as a VST3's category does elsewhere: the instrument is a music device ('aumu',
# an instrument track's instrument slot), the effect a plain effect ('aufx', an insert on
# audio tracks, buses and the output). JUCE's default for an effect that takes MIDI would be
# a music effect ('aumf'), which Logic lists only as a "MIDI-controlled effect" in an
# instrument slot; a plain effect gets no MIDI from the host, so in Logic ArtFreq FX starts
# with the transport (Trigger: Transport, the default).
# ---------------------------------------------------------------------------
set(ARTFREQ_PLUGIN_FORMATS VST3)
if(APPLE)
    list(APPEND ARTFREQ_PLUGIN_FORMATS AU)
endif()

function(artfreq_add_plugin target)
    cmake_parse_arguments(ARG "" "PRODUCT_NAME;PLUGIN_CODE;BUNDLE_ID;DESCRIPTION;IS_SYNTH;ENTRY;AU_MAIN_TYPE" "VST3_CATEGORIES" ${ARGN})

    juce_add_plugin(${target}
        VERSION                     ${PROJECT_VERSION}
        COMPANY_NAME                "AnyMeans"
        COMPANY_COPYRIGHT           "AnyMeans"
        BUNDLE_ID                   "${ARG_BUNDLE_ID}"
        PLUGIN_MANUFACTURER_CODE    Anym
        PLUGIN_CODE                 ${ARG_PLUGIN_CODE}
        FORMATS                     ${ARTFREQ_PLUGIN_FORMATS}
        PRODUCT_NAME                "${ARG_PRODUCT_NAME}"
        DESCRIPTION                 "${ARG_DESCRIPTION}"
        IS_SYNTH                    ${ARG_IS_SYNTH}
        NEEDS_MIDI_INPUT            TRUE
        NEEDS_MIDI_OUTPUT           FALSE
        IS_MIDI_EFFECT              FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS TRUE
        VST3_CATEGORIES             ${ARG_VST3_CATEGORIES}
        AU_MAIN_TYPE                ${ARG_AU_MAIN_TYPE}
        COPY_PLUGIN_AFTER_BUILD     ${ARTFREQ_COPY_PLUGIN_AFTER_BUILD})

    target_sources(${target} PRIVATE
        ${ARG_ENTRY}
        ${ARTFREQ_PLUGIN_SOURCES}
        ${ARTFREQ_CORE_SOURCES}
        ${ARTFREQ_DSP_SOURCES}
        ${ARTFREQ_UI_SOURCES})

    target_include_directories(${target} PRIVATE src)
    target_compile_definitions(${target} PUBLIC ${ARTFREQ_COMMON_DEFINITIONS} JUCE_MODAL_LOOPS_PERMITTED=0
                                                ARTFREQ_UPDATE_CHECK_ONLINE=1)

    target_link_libraries(${target}
        PRIVATE
            ArtFreqAssets
            ${ARTFREQ_JUCE_MODULES}
        PUBLIC
            ArtFreqBuildFlags)
endfunction()

artfreq_add_plugin(ArtFreq
    PRODUCT_NAME    "ArtFreq"
    PLUGIN_CODE     FqAr
    BUNDLE_ID       "com.anymeans.artfreq"
    DESCRIPTION     "Draw text, images and brush strokes into the spectrogram"
    IS_SYNTH        TRUE
    VST3_CATEGORIES Instrument Generator
    AU_MAIN_TYPE    kAudioUnitType_MusicDevice
    ENTRY           ${CMAKE_CURRENT_SOURCE_DIR}/src/plugin/ArtFreqEntry.cpp)

artfreq_add_plugin(ArtFreqFX
    PRODUCT_NAME    "ArtFreq FX"
    PLUGIN_CODE     FqFx
    BUNDLE_ID       "com.anymeans.artfreqfx"
    DESCRIPTION     "Carve text, images and brush strokes into the spectrogram of a song"
    IS_SYNTH        FALSE
    VST3_CATEGORIES Fx Filter
    AU_MAIN_TYPE    kAudioUnitType_Effect
    ENTRY           ${CMAKE_CURRENT_SOURCE_DIR}/src/plugin/ArtFreqFXEntry.cpp)

# Definitions the plug-in wrapper normally provides, for the console apps that compile the
# processor and editor without it (they make either variant themselves).
set(ARTFREQ_STANDALONE_DEFINITIONS
    JucePlugin_Name="ArtFreq"
    JucePlugin_IsSynth=1
    JucePlugin_WantsMidiInput=1
    JucePlugin_ProducesMidiOutput=0
    JucePlugin_IsMidiEffect=0
    JucePlugin_EditorRequiresKeyboardFocus=1
    JucePlugin_VersionString="${PROJECT_VERSION}")

# ---------------------------------------------------------------------------
# Tests: the drawing, the plan, the engine, the processor (no host).
# ---------------------------------------------------------------------------
if(ARTFREQ_BUILD_TESTS)
    file(GLOB ARTFREQ_TEST_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp")

    juce_add_console_app(ArtFreqTests PRODUCT_NAME "ArtFreqTests")
    target_sources(ArtFreqTests PRIVATE
        ${ARTFREQ_TEST_SOURCES}
        ${ARTFREQ_PLUGIN_SOURCES}
        ${ARTFREQ_CORE_SOURCES}
        ${ARTFREQ_DSP_SOURCES}
        ${ARTFREQ_UI_SOURCES})
    target_include_directories(ArtFreqTests PRIVATE src tests)
    target_compile_definitions(ArtFreqTests PRIVATE
        ${ARTFREQ_COMMON_DEFINITIONS}
        ${ARTFREQ_STANDALONE_DEFINITIONS}
        JUCE_MODAL_LOOPS_PERMITTED=1
        ARTFREQ_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/data")
    target_link_libraries(ArtFreqTests
        PRIVATE
            ArtFreqAssets
            ${ARTFREQ_JUCE_MODULES}
        PUBLIC
            ArtFreqBuildFlags)

    enable_testing()
    add_test(NAME ArtFreqTests COMMAND ArtFreqTests)
endif()

# ---------------------------------------------------------------------------
# UI snapshot tool: renders the editor to PNG files without a host.
# ---------------------------------------------------------------------------
if(ARTFREQ_BUILD_TOOLS)
    juce_add_console_app(ArtFreqSnapshot PRODUCT_NAME "ArtFreqSnapshot")
    target_sources(ArtFreqSnapshot PRIVATE
        tools/Snapshot.cpp
        ${ARTFREQ_PLUGIN_SOURCES}
        ${ARTFREQ_CORE_SOURCES}
        ${ARTFREQ_DSP_SOURCES}
        ${ARTFREQ_UI_SOURCES})
    # tests/ for LicenseTestSupport.h: the tool runs every instance activated against a fake
    # server, and renders the activation screen through it.
    target_include_directories(ArtFreqSnapshot PRIVATE src tests)
    # The tool pumps the message loop by hand, which the plug-in itself never does.
    target_compile_definitions(ArtFreqSnapshot PRIVATE
        ${ARTFREQ_COMMON_DEFINITIONS}
        ${ARTFREQ_STANDALONE_DEFINITIONS}
        JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(ArtFreqSnapshot
        PRIVATE
            ArtFreqAssets
            ${ARTFREQ_JUCE_MODULES}
        PUBLIC
            ArtFreqBuildFlags)

    # The lows lab: renders test drawings through the real plan and engine, analyses the sound
    # like a spectrogram would and measures how the 30 Hz - 2 kHz part of it looks (PNGs and
    # metrics), so different ways of drawing the lows can be compared by numbers.
    juce_add_console_app(ArtFreqLab PRODUCT_NAME "ArtFreqLab")
    target_sources(ArtFreqLab PRIVATE
        tools/LowsLab.cpp
        ${ARTFREQ_PLUGIN_SOURCES}
        ${ARTFREQ_CORE_SOURCES}
        ${ARTFREQ_DSP_SOURCES}
        ${ARTFREQ_UI_SOURCES})
    target_include_directories(ArtFreqLab PRIVATE src)
    target_compile_definitions(ArtFreqLab PRIVATE
        ${ARTFREQ_COMMON_DEFINITIONS}
        ${ARTFREQ_STANDALONE_DEFINITIONS}
        JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(ArtFreqLab
        PRIVATE
            ArtFreqAssets
            ${ARTFREQ_JUCE_MODULES}
        PUBLIC
            ArtFreqBuildFlags)

    # The truth lab: plays the screenshots' states (ArtFreqSnapshot with ARTFREQ_SNAPSHOT_STATES=1)
    # through the activated processor and puts what an analyser shows of the real output beside
    # each screenshot's canvas, with numbers per band; also renders real-output images for the
    # website (tools/TruthLab.cpp).
    juce_add_console_app(ArtFreqTruthLab PRODUCT_NAME "ArtFreqTruthLab")
    target_sources(ArtFreqTruthLab PRIVATE
        tools/TruthLab.cpp
        tools/TruthScenarios.cpp
        ${ARTFREQ_PLUGIN_SOURCES}
        ${ARTFREQ_CORE_SOURCES}
        ${ARTFREQ_DSP_SOURCES}
        ${ARTFREQ_UI_SOURCES})
    target_include_directories(ArtFreqTruthLab PRIVATE src tests)
    target_compile_definitions(ArtFreqTruthLab PRIVATE
        ${ARTFREQ_COMMON_DEFINITIONS}
        ${ARTFREQ_STANDALONE_DEFINITIONS}
        JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(ArtFreqTruthLab
        PRIVATE
            ArtFreqAssets
            ${ARTFREQ_JUCE_MODULES}
        PUBLIC
            ArtFreqBuildFlags)

    # The carving lab: plays songs through a spectral carving engine with ArtFreq drawings and
    # measures what an analyser shows (tools/CarveLab.cpp). Needs no processor or editor.
    juce_add_console_app(ArtFreqCarveLab PRODUCT_NAME "ArtFreqCarveLab")
    target_sources(ArtFreqCarveLab PRIVATE
        tools/CarveLab.cpp
        ${ARTFREQ_CORE_SOURCES}
        ${ARTFREQ_DSP_SOURCES})
    target_include_directories(ArtFreqCarveLab PRIVATE src)
    target_compile_definitions(ArtFreqCarveLab PRIVATE
        ${ARTFREQ_COMMON_DEFINITIONS}
        JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(ArtFreqCarveLab
        PRIVATE
            ArtFreqAssets
            ${ARTFREQ_JUCE_MODULES}
        PUBLIC
            ArtFreqBuildFlags)

    # The demo reel: films the real editor while the real processor plays (the instrument, and
    # ArtFreq FX carving a synthetic song), offline and frame by frame, and encodes the short
    # clips for the website with ffmpeg (tools/DemoReel.cpp, docs/marketing/README.md). Built
    # only when asked for (--target ArtFreqDemoReel): it needs ffmpeg, and CI has no use for it.
    juce_add_console_app(ArtFreqDemoReel PRODUCT_NAME "ArtFreqDemoReel")
    set_target_properties(ArtFreqDemoReel PROPERTIES EXCLUDE_FROM_ALL TRUE)
    target_sources(ArtFreqDemoReel PRIVATE
        tools/DemoReel.cpp
        ${ARTFREQ_PLUGIN_SOURCES}
        ${ARTFREQ_CORE_SOURCES}
        ${ARTFREQ_DSP_SOURCES}
        ${ARTFREQ_UI_SOURCES})
    # tests/ for LicenseTestSupport.h: every instance is activated against a fake server, so the
    # licence screen never shows and nothing reaches the real one.
    target_include_directories(ArtFreqDemoReel PRIVATE src tests)
    target_compile_definitions(ArtFreqDemoReel PRIVATE
        ${ARTFREQ_COMMON_DEFINITIONS}
        ${ARTFREQ_STANDALONE_DEFINITIONS}
        JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(ArtFreqDemoReel
        PRIVATE
            ArtFreqAssets
            ${ARTFREQ_JUCE_MODULES}
        PUBLIC
            ArtFreqBuildFlags)

    # The sheet lab: side-by-side pictures of what the drawing code makes (a text with emoji in
    # several art fonts, a picture in its modes), for a person to judge (tools/SheetLab.cpp).
    # Built only when asked for (--target ArtFreqSheetLab).
    juce_add_console_app(ArtFreqSheetLab PRODUCT_NAME "ArtFreqSheetLab")
    set_target_properties(ArtFreqSheetLab PROPERTIES EXCLUDE_FROM_ALL TRUE)
    target_sources(ArtFreqSheetLab PRIVATE
        tools/SheetLab.cpp
        ${ARTFREQ_CORE_SOURCES})
    target_include_directories(ArtFreqSheetLab PRIVATE src)
    target_compile_definitions(ArtFreqSheetLab PRIVATE
        ${ARTFREQ_COMMON_DEFINITIONS}
        JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(ArtFreqSheetLab
        PRIVATE
            ArtFreqAssets
            juce::juce_gui_basics
        PUBLIC
            ArtFreqBuildFlags)

    # The emblem lab: renders the emblem (src/ui/Emblem.h) and the header lockup to PNG files.
    juce_add_console_app(ArtFreqEmblemLab PRODUCT_NAME "ArtFreqEmblemLab")
    target_sources(ArtFreqEmblemLab PRIVATE
        tools/EmblemLab.cpp
        src/ui/Emblem.cpp
        src/core/Fonts.cpp)
    target_include_directories(ArtFreqEmblemLab PRIVATE src)
    target_compile_definitions(ArtFreqEmblemLab PRIVATE
        ${ARTFREQ_COMMON_DEFINITIONS}
        JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(ArtFreqEmblemLab
        PRIVATE
            ArtFreqAssets
            juce::juce_gui_basics
        PUBLIC
            ArtFreqBuildFlags)

    # The AnyMeans logo lab: renders the company mark (src/brand/AnyMeansMark.h) for review and
    # exports the brand files in docs/brand (PNG and SVG). Not part of the plug-ins.
    juce_add_console_app(AnyMeansLogoLab PRODUCT_NAME "AnyMeansLogoLab")
    target_sources(AnyMeansLogoLab PRIVATE
        tools/AnyMeansLogoLab.cpp
        src/brand/AnyMeansMark.cpp
        src/ui/Emblem.cpp
        src/core/Fonts.cpp)
    target_include_directories(AnyMeansLogoLab PRIVATE src)
    target_compile_definitions(AnyMeansLogoLab PRIVATE
        ${ARTFREQ_COMMON_DEFINITIONS}
        JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(AnyMeansLogoLab
        PRIVATE
            ArtFreqAssets
            juce::juce_gui_basics
        PUBLIC
            ArtFreqBuildFlags)
endif()
