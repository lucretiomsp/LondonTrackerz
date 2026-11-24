cmake_minimum_required(VERSION 3.22)

project(LondonTracker VERSION 0.1.0)

# Location of the Tracktion Engine checkout (contains modules/juce as well)
set(TRACKTION_ENGINE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../tracktion_engine"
    CACHE PATH "Path to the tracktion_engine repository")
get_filename_component(TRACKTION_ENGINE_DIR "${TRACKTION_ENGINE_DIR}" ABSOLUTE)

if (NOT EXISTS "${TRACKTION_ENGINE_DIR}/modules/tracktion_engine")
    message(FATAL_ERROR "tracktion_engine not found at ${TRACKTION_ENGINE_DIR} - set -DTRACKTION_ENGINE_DIR=...")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if (APPLE AND NOT CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "" FORCE)
endif()

add_subdirectory("${TRACKTION_ENGINE_DIR}/modules/juce" ./juce)
add_subdirectory("${TRACKTION_ENGINE_DIR}/modules" ./tracktion)

juce_add_gui_app(LondonTracker
    PRODUCT_NAME "LondonTracker"
    COMPANY_NAME "SoftComputing"
    BUNDLE_ID "com.softcomputing.londontracker"
    MICROPHONE_PERMISSION_ENABLED TRUE
    NEEDS_CURL FALSE
    NEEDS_WEB_BROWSER FALSE)

juce_generate_juce_header(LondonTracker)

target_sources(LondonTracker PRIVATE
    Source/Main.cpp
    Source/TrackerEngine.cpp
    Source/TrackerSequencerPlugin.cpp
    Source/SlicerSamplerPlugin.cpp
    Source/SliceEditor.cpp
    Source/PatternEditor.cpp
    Source/MainComponent.cpp)

target_include_directories(LondonTracker PRIVATE Source)

target_compile_definitions(LondonTracker PRIVATE
    JUCE_PLUGINHOST_AU=1
    JUCE_PLUGINHOST_VST3=1
    JUCE_MODAL_LOOPS_PERMITTED=1
    JUCE_STRICT_REFCOUNTEDPOINTER=1
    JUCE_USE_CURL=0
    JUCE_WEB_BROWSER=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(LondonTracker PRIVATE
    tracktion::tracktion_core
    tracktion::tracktion_engine
    tracktion::tracktion_graph
    juce::juce_audio_devices
    juce::juce_audio_processors
    juce::juce_audio_utils
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags)

if (APPLE)
    target_compile_options(LondonTracker PRIVATE "-fno-aligned-allocation")
endif()
