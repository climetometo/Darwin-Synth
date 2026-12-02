cmake_minimum_required(VERSION 3.22)
project(DarwinSynth VERSION 0.9.0 LANGUAGES C CXX)

option(DARWIN_BUILD_AUDIO_APPS "Build the JUCE renderer, VST3 and Standalone" ON)
set(DARWIN_JUCE_SOURCE_DIR "" CACHE PATH "Existing JUCE source directory for offline builds")
set(DARWIN_JUCE_ARCHIVE "" CACHE FILEPATH "Verified JUCE ZIP for offline builds")

add_library(darwin_core STATIC Source/Core/Patch.cpp Source/Core/Synth.cpp
    Source/Core/Genome.cpp Source/Core/Audition.cpp Source/Core/Evolution.cpp Source/Core/Session.cpp)
target_include_directories(darwin_core PUBLIC Source/Core)
target_compile_features(darwin_core PUBLIC cxx_std_17)
set_target_properties(darwin_core PROPERTIES CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
if(MSVC)
    target_compile_options(darwin_core PRIVATE /W4 /permissive- /utf-8)
else()
    target_compile_options(darwin_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(DARWIN_BUILD_AUDIO_APPS)
    if(DARWIN_JUCE_SOURCE_DIR)
        add_subdirectory("${DARWIN_JUCE_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/juce")
    else()
        include(FetchContent)
        if(POLICY CMP0135)
            cmake_policy(SET CMP0135 NEW)
        endif()
        if(DARWIN_JUCE_ARCHIVE)
            if(NOT EXISTS "${DARWIN_JUCE_ARCHIVE}")
                message(FATAL_ERROR "DARWIN_JUCE_ARCHIVE does not exist")
            endif()
            set(darwin_juce_url "${DARWIN_JUCE_ARCHIVE}")
        elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/juce-8.0.17-security.zip")
            set(darwin_juce_url "${CMAKE_CURRENT_SOURCE_DIR}/third_party/juce-8.0.17-security.zip")
        else()
            set(darwin_juce_url "https://codeload.github.com/juce-framework/JUCE/zip/refs/tags/8.0.17-security")
        endif()
        FetchContent_Declare(JUCE
            URL "${darwin_juce_url}"
            URL_HASH SHA256=2b41665e622bf84503002056c0315295eb0ba3be5075ce0791b09e5d86dd2aaa)
        FetchContent_MakeAvailable(JUCE)
    endif()

    juce_add_console_app(DarwinRender PRODUCT_NAME "Darwin Render")
    target_sources(DarwinRender PRIVATE Source/Render/Main.cpp)
    target_link_libraries(DarwinRender PRIVATE darwin_core juce::juce_audio_formats)
    target_compile_definitions(DarwinRender PRIVATE JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0 JUCE_USE_FLAC=0 JUCE_USE_OGGVORBIS=0)

    juce_add_plugin(DarwinSynth
        BUNDLE_ID org.darwinsynth.instrument
        COMPANY_NAME "Darwin Synth"
        PLUGIN_MANUFACTURER_CODE Drwn
        PLUGIN_CODE Dsyn
        FORMATS VST3 Standalone
        PRODUCT_NAME "Darwin Synth"
        IS_SYNTH TRUE
        NEEDS_MIDI_INPUT TRUE
        VST3_CATEGORIES Instrument Synth
        COPY_PLUGIN_AFTER_BUILD FALSE)
    target_sources(DarwinSynth PRIVATE Source/Plugin/Plugin.cpp)
    target_link_libraries(DarwinSynth PRIVATE darwin_core juce::juce_audio_utils)
    target_compile_definitions(DarwinSynth PUBLIC JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0 JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_USE_FLAC=0 JUCE_USE_OGGVORBIS=0)
    if(MSVC)
        target_compile_options(DarwinRender PRIVATE /utf-8)
        target_compile_options(DarwinSynth PUBLIC /utf-8)
        if(CMAKE_GENERATOR MATCHES "^Visual Studio")
            target_compile_options(DarwinRender PRIVATE /MP4)
            target_compile_options(DarwinSynth PRIVATE /MP4)
        endif()
    endif()
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(DarwinTests Tests/SynthTests.cpp)
    target_link_libraries(DarwinTests PRIVATE darwin_core)
    foreach(test IN ITEMS signal midi stability realtime stress)
        add_test(NAME darwin.${test} COMMAND DarwinTests ${test})
    endforeach()
    add_executable(DarwinGenomeTests Tests/GenomeTests.cpp)
    target_link_libraries(DarwinGenomeTests PRIVATE darwin_core)
    foreach(test IN ITEMS schema evolution quality session preview diversity)
        add_test(NAME darwin.genome.${test} COMMAND DarwinGenomeTests ${test})
    endforeach()
    if(TARGET DarwinSynth)
        add_executable(DarwinHostTests Tests/HostTests.cpp)
        target_link_libraries(DarwinHostTests PRIVATE DarwinSynth darwin_core)
        target_include_directories(DarwinHostTests PRIVATE "$<TARGET_PROPERTY:DarwinSynth,INCLUDE_DIRECTORIES>")
        target_compile_definitions(DarwinHostTests PRIVATE "$<TARGET_PROPERTY:DarwinSynth,COMPILE_DEFINITIONS>")
        add_test(NAME darwin.host COMMAND DarwinHostTests)
        add_test(NAME darwin.project COMMAND DarwinHostTests project)
        add_test(NAME darwin.editor COMMAND DarwinHostTests editor)
    endif()
    if(TARGET DarwinRender)
        add_test(NAME darwin.genome.json COMMAND DarwinRender --self-test-genome)
        add_test(NAME darwin.wav COMMAND DarwinRender --self-test "${CMAKE_CURRENT_BINARY_DIR}/wav-test")
    endif()
endif()
