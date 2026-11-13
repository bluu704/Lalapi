cmake_minimum_required(VERSION 3.22)
project(MintleafSuite VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

option(MINT_BUILD_TESTS "Build offline render / screenshot tools (desktop Linux only)" OFF)

# ---- JUCE 7.0.12 (supports MSVC and MinGW). Uses ./deps/JUCE if present, otherwise downloads it.
set(JUCE_LOCAL "${CMAKE_CURRENT_SOURCE_DIR}/deps/JUCE")
if(EXISTS "${JUCE_LOCAL}/CMakeLists.txt")
    add_subdirectory("${JUCE_LOCAL}" JUCE EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 7.0.12 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_binary_data(MintFonts SOURCES assets/Carlito-Regular.ttf assets/Carlito-Bold.ttf)
juce_add_binary_data(VoiceDict NAMESPACE VoiceData HEADER_NAME VoiceData.h SOURCES assets/cmudict.txt.gz)
set_target_properties(VoiceDict PROPERTIES POSITION_INDEPENDENT_CODE ON)
set_target_properties(MintFonts PROPERTIES POSITION_INDEPENDENT_CODE ON)

set(MINT_COMMON_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/common/ui/MintUI.cpp)

# ---- ASIO (Windows standalone driver choice). Point MINT_ASIO_SDK at the Steinberg ASIO SDK folder
# (the one containing common/iasiodrv.h). Without it the apps still offer Windows Audio / DirectSound.
set(MINT_ASIO_SDK "${CMAKE_CURRENT_SOURCE_DIR}/deps/asiosdk" CACHE PATH "Steinberg ASIO SDK root")
if(WIN32 AND EXISTS "${MINT_ASIO_SDK}/common/iasiodrv.h")
    set(MINT_HAVE_ASIO ON)
    message(STATUS "ASIO SDK found: ${MINT_ASIO_SDK}")
else()
    set(MINT_HAVE_ASIO OFF)
endif()

function(mint_add_plugin target)
    cmake_parse_arguments(P "SYNTH" "NAME;CODE;DESC" "SOURCES;DEFS" ${ARGN})
    if(P_SYNTH)
        set(cats "Instrument")
    else()
        set(cats "Fx")
    endif()
    juce_add_plugin(${target}
        COMPANY_NAME "Mintleaf Audio"
        COMPANY_WEBSITE "https://example.invalid/mintleaf"
        BUNDLE_ID "com.mintleafaudio.${target}"
        PLUGIN_MANUFACTURER_CODE Mntl
        PLUGIN_CODE ${P_CODE}
        FORMATS VST3 Standalone
        PRODUCT_NAME "${P_NAME}"
        DESCRIPTION "${P_DESC}"
        IS_SYNTH ${P_SYNTH}
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS TRUE
        VST3_CATEGORIES ${cats}
        VST3_AUTO_MANIFEST FALSE
        COPY_PLUGIN_AFTER_BUILD FALSE)
    target_sources(${target} PRIVATE ${P_SOURCES} ${MINT_COMMON_SOURCES})
    target_include_directories(${target} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    if(MINT_HAVE_ASIO)
        target_include_directories(${target} PRIVATE "${MINT_ASIO_SDK}/common")
        target_compile_definitions(${target} PUBLIC JUCE_ASIO=1)
    endif()
    target_compile_definitions(${target} PUBLIC
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_USE_FLAC=0 JUCE_USE_OGGVORBIS=0
        ${P_DEFS})
    target_link_libraries(${target}
        PRIVATE MintFonts juce::juce_audio_utils juce::juce_dsp
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
    if(MSVC)
        target_compile_options(${target} PRIVATE /fp:fast /bigobj)
    else()
        target_compile_options(${target} PRIVATE -O3 -fno-math-errno -Wno-shadow -Wno-sign-conversion -Wno-float-conversion
            -Wno-implicit-float-conversion -Wno-conversion -Wno-unused-parameter)
    endif()
    if(MINGW)
        target_compile_options(${target} PRIVATE -Wa,-mbig-obj)
    endif()
endfunction()

mint_add_plugin(LalapiVoice SYNTH NAME "LALAPI Voice" CODE Llpv DESC "Cute singing voice synthesizer"
    SOURCES voice/VoicePlugin.cpp voice/VoiceEditor.cpp DEFS MINT_GUITAR=0)
target_link_libraries(LalapiVoice PRIVATE VoiceDict)
mint_add_plugin(LalapiGuitar NAME "LALAPI Guitar" CODE Llpg DESC "Guitar to singing voice"
    SOURCES voice/VoicePlugin.cpp voice/VoiceEditor.cpp DEFS MINT_GUITAR=1)
target_link_libraries(LalapiGuitar PRIVATE VoiceDict)

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/utau/UtauPlugin.cpp")
    mint_add_plugin(UtaStomp NAME "UTA Stomp" CODE Utas DESC "UTAU voicebank guitar pedal"
        SOURCES utau/UtauPlugin.cpp utau/UtauEditor.cpp)
    target_link_libraries(UtaStomp PRIVATE VoiceDict)
endif()
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/piano/PianoPlugin.cpp")
    mint_add_plugin(NocturnePiano SYNTH NAME "Nocturne Piano" CODE Nctp DESC "Modelled piano collection"
        SOURCES piano/PianoPlugin.cpp piano/PianoEditor.cpp piano/PianoEngine.cpp)
    juce_add_binary_data(PianoSamples NAMESPACE PianoData HEADER_NAME PianoData.h SOURCES assets/KeysSamples.bin)
    set_target_properties(PianoSamples PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_link_libraries(NocturnePiano PRIVATE PianoSamples)
    if(NOT MSVC)
        set_source_files_properties(piano/PianoEngine.cpp PROPERTIES COMPILE_OPTIONS "-ffast-math")
    endif()
endif()

if(MINT_BUILD_TESTS)
    add_subdirectory(tests)
endif()
