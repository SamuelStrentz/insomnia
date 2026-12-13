cmake_minimum_required (VERSION 3.22)

project (Insomnia VERSION 1.5.0 LANGUAGES C CXX)

set (CMAKE_CXX_STANDARD 20)
set (CMAKE_CXX_STANDARD_REQUIRED ON)

# Runtime statique sous Windows (pas de DLL Visual C++ à distribuer)
if (MSVC)
    set (CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

#==============================================================================
# Dépendances : Tracktion Engine (+ JUCE en sous-module), téléchargés au 1er configure
#==============================================================================
include (FetchContent)

set (TE_ADD_EXAMPLES OFF CACHE BOOL "" FORCE)

FetchContent_Declare (tracktion
    GIT_REPOSITORY https://github.com/Tracktion/tracktion_engine.git
    GIT_TAG        a0d03c5d7f2c6c24c7c25f6e8ead39e7cccf2d99 # version figée
    GIT_SUBMODULES modules/juce
    GIT_PROGRESS   TRUE)

FetchContent_MakeAvailable (tracktion)

#==============================================================================
# Application
#==============================================================================
juce_add_gui_app (Insomnia
    PRODUCT_NAME                 "Insomnia"
    COMPANY_NAME                 "Insomnia"
    BUNDLE_ID                    "fr.insomnia.daw"
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT   "Enregistrement audio"
    ICON_BIG                     "${CMAKE_CURRENT_SOURCE_DIR}/assets/icon.png"
    NEEDS_CURL                   FALSE
    NEEDS_WEB_BROWSER            FALSE)

juce_generate_juce_header (Insomnia)

target_sources (Insomnia PRIVATE
    src/Main.cpp
    src/MainComponent.cpp
    src/Analysis.cpp
    src/ArrangeView.cpp
    src/TrackHeader.cpp
    src/TransportBar.cpp
    src/MixerView.cpp
    src/MidiEditor.cpp
    src/JumpList.cpp
    src/PitchTracker.cpp)

target_include_directories (Insomnia PRIVATE src)

target_compile_definitions (Insomnia PRIVATE
    JUCE_PLUGINHOST_VST3=1
    $<$<PLATFORM_ID:Windows>:JUCE_ASIO=1>       # pilotes ASIO (SDK inclus dans JUCE 9)
    $<$<PLATFORM_ID:Darwin>:JUCE_PLUGINHOST_AU=1>
    JUCE_MODAL_LOOPS_PERMITTED=1
    JUCE_STRICT_REFCOUNTEDPOINTER=1
    JUCE_USE_MP3AUDIOFORMAT=1      # lecture des MP3 (brevets expirés)
    JUCE_USE_CURL=0
    JUCE_WEB_BROWSER=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:Insomnia,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:Insomnia,JUCE_VERSION>"
    TRACKTION_ENABLE_TIMESTRETCH_SOUNDTOUCH=1)

target_link_libraries (Insomnia PRIVATE
    tracktion::tracktion_core
    tracktion::tracktion_engine
    tracktion::tracktion_graph
    juce::juce_audio_devices
    juce::juce_audio_processors
    juce::juce_audio_utils
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags)

if (CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_libraries (Insomnia PRIVATE "-latomic")
endif()

if (MSVC)
    target_compile_options (Insomnia PRIVATE /bigobj /MP /utf-8)   # sources en UTF-8
endif()
