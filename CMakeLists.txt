# DIGGATONI - the plugin (VST3; AU on the Mac, LV2 on Linux) and the standalone app, with JUCE 8.
#   cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release
# JUCE comes from GitHub (or -DDG_JUCE_DIR=/path/to/JUCE).
cmake_minimum_required(VERSION 3.22)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
    endif()
endif()
# Windows: build the MSVC runtime into the plugin (no MSVCP140.dll needed). Must be set before project(),
# and MSVC is not known yet there, so check WIN32. Otherwise hosts with an older runtime DLL fail to scan it.
if(WIN32)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# the version: the one in VERSION (the release's, the downloads', the one the DAW shows)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" DG_VERSION)
string(STRIP "${DG_VERSION}" DG_VERSION)
project(DG VERSION ${DG_VERSION} LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(DG_JUCE_DIR "" CACHE PATH "a JUCE checkout (empty: from GitHub)")
if(DG_JUCE_DIR)
    add_subdirectory(${DG_JUCE_DIR} juce)
else()
    include(FetchContent)
    FetchContent_Declare(juce
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.15
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(juce)
endif()

# DG_LOCAL_TEST: the VST3 alone, without ALSA, JACK or the X extensions (a build machine without them)
set(DG_FORMATS VST3 Standalone)
if(DG_LOCAL_TEST)
    set(DG_FORMATS VST3)
endif()
if(APPLE)
    list(APPEND DG_FORMATS AU)
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT DG_LOCAL_TEST)
    list(APPEND DG_FORMATS LV2)
endif()
juce_add_plugin(Diggatoni
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/res/icon.png"
    PRODUCT_NAME "DIGGATONI"
    PLUGIN_NAME "DIGGATONI"
    COMPANY_NAME "swtdr34mz"
    BUNDLE_ID "com.swtdr34mz.diggatoni"
    LV2URI "https://github.com/swtdr34mz-afk/DIGGATONI"
    PLUGIN_MANUFACTURER_CODE Swtd
    PLUGIN_CODE DgTn
    FORMATS ${DG_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    MICROPHONE_PERMISSION_ENABLED FALSE
    BLUETOOTH_PERMISSION_ENABLED TRUE
    BLUETOOTH_PERMISSION_TEXT "DIGGATONI uses Bluetooth to connect Bluetooth MIDI keyboards and controllers.")

juce_add_binary_data(DiggatoniData SOURCES
    fonts/FiraSans-SemiBold.ttf
    fonts/FiraSans-Bold.ttf
    res/swtdr34mz-tag.png
    res/logo.png
    res/drop_sticker.png)

set(DG_SOURCES
    src/PluginProcessor.cpp
    src/PluginEditor.cpp
    src/ui/Panel.cpp src/ui/Sound.cpp src/ui/Seq.cpp
    src/ui/Render.cpp
    src/ui/Art.cpp
    dsp/Engine.cpp
    dsp/Voice.cpp
    dsp/rift/Fascia.cpp
    dsp/rift/Silt.cpp
    dsp/rift/Ligature.cpp
    dsp/rift/Organ.cpp
    dsp/rift/Contour.cpp
    dsp/rift/Spall.cpp
    dsp/rift/Strata.cpp
    dsp/rift/Junction.cpp
    dsp/Params.cpp)
target_sources(Diggatoni PRIVATE ${DG_SOURCES})
target_include_directories(Diggatoni PRIVATE dsp src)

target_compile_definitions(Diggatoni PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)
if(DG_LOCAL_TEST)
    target_compile_definitions(Diggatoni PUBLIC JUCE_ALSA=0 JUCE_JACK=0 JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0
        JUCE_USE_XCURSOR=0 JUCE_USE_XSHM=0)
endif()

target_link_libraries(Diggatoni PRIVATE
    DiggatoniData
    juce::juce_audio_utils
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)

# a picture of the editor, without a window (tools/snapshot.cpp): -DDG_SNAPSHOT=ON
option(DG_SNAPSHOT "build DiggatoniShot, the editor's picture" OFF)
if(DG_SNAPSHOT)
    juce_add_console_app(DiggatoniShot PRODUCT_NAME "DiggatoniShot")
    target_sources(DiggatoniShot PRIVATE tools/snapshot.cpp ${DG_SOURCES})
    target_include_directories(DiggatoniShot PRIVATE dsp src)
    target_compile_definitions(DiggatoniShot PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1
        JucePlugin_Build_Standalone=0 JUCE_ALSA=0 JUCE_JACK=0 JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0)
    target_link_libraries(DiggatoniShot PRIVATE DiggatoniData juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()

# RIFT's engines follow its float32 contract operation for operation: no fused multiply-adds
set_source_files_properties(dsp/rift/Fascia.cpp dsp/rift/Silt.cpp dsp/rift/Ligature.cpp dsp/rift/Organ.cpp dsp/rift/Contour.cpp dsp/rift/Spall.cpp dsp/rift/Strata.cpp dsp/rift/Junction.cpp PROPERTIES COMPILE_OPTIONS "$<IF:$<CXX_COMPILER_ID:MSVC>,/fp:precise,-ffp-contract=off>")
