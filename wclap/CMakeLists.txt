# Griddy as a WCLAP, see circuit-forge/cmake/circuit-forge.cmake for the two configurations. It needs no submodules.
cmake_minimum_required(VERSION 3.25)
project(griddy-wclap VERSION 1.0.39 LANGUAGES C CXX ASM)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CIRCUIT_FORGE "${CMAKE_CURRENT_LIST_DIR}/../../circuit-forge" CACHE PATH "circuit-forge checkout")

set(CIRCUIT_FORGE_JUCE_DEFINITIONS
    JucePlugin_Name="Griddy" JucePlugin_Desc="Griddy" JucePlugin_Manufacturer="Generous Corp"
    JucePlugin_VersionString="${PROJECT_VERSION}" JucePlugin_IsSynth=0 JucePlugin_WantsMidiInput=1
    JucePlugin_ProducesMidiOutput=1 JucePlugin_IsMidiEffect=1 JucePlugin_EditorRequiresKeyboardFocus=1)
include("${CIRCUIT_FORGE}/cmake/circuit-forge-juce.cmake")

set(ROOT "${CMAKE_CURRENT_LIST_DIR}/..")
set(SRC "${ROOT}/Source")
set(BUNDLE "${CMAKE_BINARY_DIR}/griddy.wclap")

add_library(griddy_processor OBJECT "${SRC}/PluginProcessor.cpp" "${SRC}/Grids/GridsEngine.cpp")
target_include_directories(griddy_processor PUBLIC "${CMAKE_CURRENT_LIST_DIR}" "${CMAKE_CURRENT_LIST_DIR}/visage"
    "${CMAKE_CURRENT_BINARY_DIR}/generated" "${SRC}")
target_compile_definitions(griddy_processor PUBLIC GRIDDY_JUCE_GRAPHICS=1
    ENABLE_VELOCITY_SYSTEM=1 ENABLE_EUCLIDEAN_MODE=1 ENABLE_PATTERN_CHAIN=1 ENABLE_MODULATION_MATRIX=1
    $<$<NOT:$<STREQUAL:${CIRCUIT_FORGE_VARIANT},editor>>:GRIDDY_HEADLESS=1>)
target_compile_options(griddy_processor PRIVATE -w)
target_link_libraries(griddy_processor PUBLIC circuit_forge_juce)

if(CIRCUIT_FORGE_VARIANT STREQUAL "editor")
    circuit_forge_binary_data(WEB_FONTS WebFonts "${CIRCUIT_FORGE}/.toolchains/fonts/DejaVuSans.ttf"
        "${ROOT}/external/visage/visage_graphics/fonts/Lato-Regular.ttf")
    circuit_forge_binary_data(RESOURCES BinaryData "${ROOT}/griddy-licenses.html")
    add_executable(griddy_editor editor.cpp visage/visage.cpp "${SRC}/PluginEditor.cpp" "${SRC}/Visage/JuceVisageBridge.cpp"
        ${WEB_FONTS} ${RESOURCES})
    target_compile_options(griddy_editor PRIVATE -w)
    target_link_libraries(griddy_editor PRIVATE griddy_processor)
    circuit_forge_editor(griddy_editor BUNDLE "${BUNDLE}" PAGE "${CMAKE_CURRENT_LIST_DIR}/index.html")
else()
    add_executable(griddy_module module.cpp "${CIRCUIT_FORGE}/modules/wclap_juce/plugin.cpp")
    target_link_libraries(griddy_module PRIVATE griddy_processor)
    circuit_forge_module(griddy_module BUNDLE "${BUNDLE}")
    add_custom_command(TARGET griddy_module POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy "${ROOT}/LICENSE" "${BUNDLE}/LICENSE" VERBATIM)
endif()
