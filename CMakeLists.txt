cmake_minimum_required(VERSION 3.22)
project(MicroMaqam VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
endif()

option(MICROMAQAM_MTS_ESP "Activer la sortie MTS-ESP (bibliothèque ODDSound, licence 0BSD)" ON)
set(MICROMAQAM_FORMATS "VST3;AU" CACHE STRING "Formats de plugin (VST3, AU, LV2...)")
option(MICROMAQAM_TESTS "Compiler les tests du moteur" ON)

include(FetchContent)

# --- JUCE : -DJUCE_DIR=/chemin/vers/JUCE pour une copie locale, sinon téléchargement automatique ---
if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE EXCLUDE_FROM_ALL)
else()
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

# --- MTS-ESP (seulement les fichiers « Master ») ---
if(MICROMAQAM_MTS_ESP)
    if(MTS_ESP_DIR)
        set(mtsesp_SOURCE_DIR ${MTS_ESP_DIR})
    else()
        FetchContent_Declare(mtsesp
            GIT_REPOSITORY https://github.com/ODDSound/MTS-ESP.git
            GIT_TAG f214739b8832e7f297cb9970d0c0efbf783f1462)
        FetchContent_MakeAvailable(mtsesp)   # pas de CMakeLists à la racine : simple téléchargement
    endif()
endif()

# Deux variantes construites à partir du même code :
#  - MicroMaqam            : effet MIDI pur (Reaper, Bitwig, Logic MIDI FX, Gig Performer...)
#  - MicroMaqam Instrument : se présente comme un instrument à sortie MIDI (Ableton Live, wrappers Pro Tools...)
function(micromaqam_add_variant target product code bundle is_instrument)
    if(is_instrument)
        set(synth TRUE)
        set(midifx FALSE)
        set(cats Instrument Tools)
        set(autype kAudioUnitType_MusicDevice)
    else()
        set(synth FALSE)
        set(midifx TRUE)
        set(cats Fx Tools)
        set(autype kAudioUnitType_MIDIProcessor)
    endif()

    juce_add_plugin(${target}
        PRODUCT_NAME "${product}"
        COMPANY_NAME "MicroMaqam"
        BUNDLE_ID "${bundle}"
        PLUGIN_MANUFACTURER_CODE Mmqm
        PLUGIN_CODE ${code}
        FORMATS ${MICROMAQAM_FORMATS}
        IS_SYNTH ${synth}
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT TRUE
        IS_MIDI_EFFECT ${midifx}
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        COPY_PLUGIN_AFTER_BUILD FALSE
        VST3_CATEGORIES ${cats}
        AU_MAIN_TYPE ${autype}
        DESCRIPTION "Microtonal scale MIDI processor (maqam, makam, raga, EDO, Scala)")

    target_sources(${target} PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp)
    target_include_directories(${target} PRIVATE Source)

    target_compile_definitions(${target} PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        MICROMAQAM_INSTRUMENT=$<BOOL:${is_instrument}>)

    if(MICROMAQAM_MTS_ESP)
        target_sources(${target} PRIVATE ${mtsesp_SOURCE_DIR}/Master/libMTSMaster.cpp)
        target_include_directories(${target} PRIVATE ${mtsesp_SOURCE_DIR}/Master)
        target_compile_definitions(${target} PUBLIC MICROMAQAM_MTS_ESP=1)
        if(UNIX AND NOT APPLE)
            target_link_libraries(${target} PRIVATE ${CMAKE_DL_LIBS})
        endif()
    else()
        target_compile_definitions(${target} PUBLIC MICROMAQAM_MTS_ESP=0)
    endif()

    if(MSVC)
        target_compile_options(${target} PRIVATE /utf-8)
    endif()

    target_link_libraries(${target}
        PRIVATE
            juce::juce_audio_processors
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)
endfunction()

micromaqam_add_variant(MicroMaqam           "MicroMaqam"            Mmq1 "com.micromaqam.plugin"     FALSE)
micromaqam_add_variant(MicroMaqamInstrument "MicroMaqam Instrument" Mmq2 "com.micromaqam.instrument" TRUE)

if(MICROMAQAM_TESTS)
    add_executable(core_tests tests/core_tests.cpp)
    target_include_directories(core_tests PRIVATE Source)
    if(MSVC)
        target_compile_options(core_tests PRIVATE /utf-8)
    endif()
    enable_testing()
    add_test(NAME core_tests COMMAND core_tests)
endif()
