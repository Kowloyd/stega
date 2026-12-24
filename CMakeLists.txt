cmake_minimum_required (VERSION 3.22)
set (CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Oldest supported macOS")
set (CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Universal binary")      # ignored outside macOS
project (STREGA_TRIPLE VERSION 1.0.0 LANGUAGES C CXX)

# The product name lives here only. Change it before publishing: see the note on names in README.md
set (STREGA_PRODUCT_NAME "STREGA TRIPLE" CACHE STRING "Name shown in the DAW")
set (STREGA_COMPANY      "Strega Triple Project" CACHE STRING "Manufacturer shown in the DAW")
option (STREGA_BUILD_TESTS "Build the engine and plugin tests" ON)
option (STREGA_INSTALL_AFTER_BUILD "Copy the plugin to the user's plugin folder after building" OFF)
set (STREGA_JUCE_PATH "" CACHE PATH "Local JUCE 8 checkout (empty: download it)")

set (CMAKE_CXX_STANDARD 20)
set (CMAKE_CXX_STANDARD_REQUIRED ON)
set (CMAKE_CXX_EXTENSIONS OFF)
if (NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set (CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()
if (MSVC)
    set (CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")       # no Visual C++ runtime needed on the user's machine
endif()

# ------------------------------------------------------------------ engine: plain C++20, no JUCE
add_library (strega_engine STATIC
    Source/Parameters/Parameters.cpp
    Source/DSP/Engine.cpp
    Source/Presets/FactoryPresets.cpp
    Source/Presets/PatternMaker.cpp
    Source/Presets/Randomizer.cpp)
target_include_directories (strega_engine PUBLIC Source)
set_target_properties (strega_engine PROPERTIES POSITION_INDEPENDENT_CODE ON CXX_VISIBILITY_PRESET hidden)
if (NOT MSVC)
    target_compile_options (strega_engine PRIVATE -Wall -Wextra $<$<CONFIG:Release>:-O3>)
endif()

# ------------------------------------------------------------------ JUCE
if (STREGA_JUCE_PATH)
    add_subdirectory (${STREGA_JUCE_PATH} JUCE EXCLUDE_FROM_ALL)
else()
    include (FetchContent)
    FetchContent_Declare (JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.9 GIT_SHALLOW ON)
    FetchContent_MakeAvailable (JUCE)
endif()

set (STREGA_FORMATS VST3 Standalone)
if (APPLE)
    list (APPEND STREGA_FORMATS AU)
endif()

juce_add_plugin (StregaTriple
    PRODUCT_NAME "${STREGA_PRODUCT_NAME}"
    COMPANY_NAME "${STREGA_COMPANY}"
    BUNDLE_ID "com.stregatripleproject.stregatriple"
    PLUGIN_MANUFACTURER_CODE Strp
    PLUGIN_CODE Stt1
    FORMATS ${STREGA_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    COPY_PLUGIN_AFTER_BUILD ${STREGA_INSTALL_AFTER_BUILD})

juce_add_binary_data (StregaAssets SOURCES Assets/FiraSans-Regular.ttf Assets/FiraSans-Medium.ttf Assets/FiraSans-SemiBold.ttf)
set_target_properties (StregaAssets PROPERTIES POSITION_INDEPENDENT_CODE ON)

set (STREGA_PLUGIN_SOURCES
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Presets/PatchIO.cpp
    Source/Presets/PresetManager.cpp
    Source/GUI/Theme.cpp
    Source/GUI/Widgets.cpp
    Source/GUI/HeaderBar.cpp
    Source/GUI/ToneEnginePanel.cpp
    Source/GUI/TimeExperimentPanel.cpp
    Source/GUI/AgitationPanel.cpp
    Source/GUI/ModulationPanel.cpp
    Source/GUI/EffectsPanel.cpp
    Source/GUI/ArpeggiatorPanel.cpp
    Source/GUI/SequencerPanel.cpp
    Source/GUI/RandomizePanel.cpp
    Source/GUI/KeyboardPanel.cpp
    Source/GUI/PresetBrowser.cpp)
target_sources (StregaTriple PRIVATE ${STREGA_PLUGIN_SOURCES})

target_compile_definitions (StregaTriple PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_REPORT_APP_USAGE=0 JUCE_DISPLAY_SPLASH_SCREEN=0)

if (UNIX AND NOT APPLE)                                # Linux: use what the machine has, build without the rest
    include (CheckIncludeFileCXX)
    foreach (item "alsa/asoundlib.h:JUCE_ALSA" "X11/extensions/Xrandr.h:JUCE_USE_XRANDR" "X11/extensions/Xinerama.h:JUCE_USE_XINERAMA" "X11/Xcursor/Xcursor.h:JUCE_USE_XCURSOR")
        string (REPLACE ":" ";" pair ${item})
        list (GET pair 0 header)
        list (GET pair 1 flag)
        check_include_file_cxx (${header} HAVE_${flag})
        if (NOT HAVE_${flag})
            add_compile_definitions (${flag}=0)
            target_compile_definitions (StregaTriple PUBLIC ${flag}=0)
        endif()
    endforeach()
endif()

target_link_libraries (StregaTriple
    PRIVATE strega_engine StregaAssets juce::juce_audio_utils juce::juce_audio_processors juce::juce_gui_basics
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)

# ------------------------------------------------------------------ tests and tools
if (STREGA_BUILD_TESTS)
    enable_testing()
    find_package (Threads REQUIRED)

    add_executable (EngineTests Tests/EngineTests.cpp)
    target_link_libraries (EngineTests PRIVATE strega_engine)
    add_test (NAME engine COMMAND EngineTests)

    add_executable (PresetLab Tools/PresetLab.cpp)
    target_link_libraries (PresetLab PRIVATE strega_engine Threads::Threads)
    add_executable (RenderDemo Tools/RenderDemo.cpp)
    target_link_libraries (RenderDemo PRIVATE strega_engine)

    # the plugin's own classes: state, presets, randomizer, editor
    juce_add_console_app (PluginTests PRODUCT_NAME "PluginTests")
    target_sources (PluginTests PRIVATE Tests/PluginTests.cpp ${STREGA_PLUGIN_SOURCES})
    target_include_directories (PluginTests PRIVATE Source)
    target_compile_definitions (PluginTests PRIVATE JucePlugin_Name="${STREGA_PRODUCT_NAME}" JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries (PluginTests PRIVATE strega_engine StregaAssets juce::juce_audio_utils juce::juce_recommended_config_flags)
    add_test (NAME plugin COMMAND PluginTests)

    # a small host that loads the finished .vst3 from disk, exactly like a DAW does
    juce_add_console_app (HostTest PRODUCT_NAME "HostTest")
    target_sources (HostTest PRIVATE Tests/HostTest.cpp)
    target_compile_definitions (HostTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1 $<$<PLATFORM_ID:Darwin>:JUCE_PLUGINHOST_AU=1>)
    target_link_libraries (HostTest PRIVATE juce::juce_audio_processors juce::juce_recommended_config_flags)
    add_dependencies (HostTest StregaTriple_VST3)
    add_test (NAME vst3_in_host COMMAND HostTest "$<GENEX_EVAL:$<TARGET_PROPERTY:StregaTriple_VST3,JUCE_PLUGIN_ARTEFACT_FILE>>")
endif()
