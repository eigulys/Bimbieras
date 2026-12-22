cmake_minimum_required(VERSION 3.22)
project(Bimbieras VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT MSVC)
    message(FATAL_ERROR "Bimbieras requires the Visual Studio (MSVC) toolset — the FL Studio SDK is MSVC-only.")
endif()

# --- JUCE: GUI only (GPLv3), no plugin wrapper ---
set(JUCE_LOCAL_PATH "" CACHE PATH "Optional local JUCE source tree (skips FetchContent)")
if(JUCE_LOCAL_PATH)
    add_subdirectory("${JUCE_LOCAL_PATH}" "${CMAKE_BINARY_DIR}/JUCE")
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        7.0.12
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# --- FL SDK compiled directly into the DLL (ModulatorX model) ---
set(FL_SDK_SOURCES
    SDK/fp_plugclass.cpp
    SDK/fp_cplug.cpp
    SDK/fp_extra.cpp
    SDK/fp_pathmanager.cpp)

set(BIMBIERAS_SOURCES
    Source/Bridge/BimbierasPlugin.cpp
    Source/Engine/Curve.cpp
    Source/Engine/Engine.cpp
    Source/Engine/MorphSurface.cpp
    Source/State/Persistence.cpp
    Source/UI/PluginEditor.cpp
    Source/UI/MacroPanel.cpp
    Source/UI/AssignmentPanel.cpp
    Source/UI/SnapshotPanel.cpp
    Source/UI/MorphPanel.cpp
    Source/UI/OutPanel.cpp
    Source/UI/CurveEditor.cpp
    Source/UI/CurvePresets.cpp
    Source/UI/ValueBox.cpp
    Source/UI/NotesPanel.cpp)

add_library(Bimbieras SHARED ${FL_SDK_SOURCES} ${BIMBIERAS_SOURCES})
target_include_directories(Bimbieras PRIVATE SDK Source)
target_compile_definitions(Bimbieras PRIVATE
    JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1
    JUCE_STANDALONE_APPLICATION=0
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _CRT_SECURE_NO_WARNINGS)
target_link_libraries(Bimbieras PRIVATE
    juce::juce_gui_basics
    juce::juce_data_structures)
# UTF-8 source charset: without /utf-8 MSVC reads the sources as the system ANSI
# code page (cp1257), mojibake'ing non-ASCII UI glyphs (em-dash, arrow) in FL.
target_compile_options(Bimbieras PRIVATE /utf-8)
set_target_properties(Bimbieras PROPERTIES
    PREFIX ""
    OUTPUT_NAME "Bimbieras_x64"
    SUFFIX ".dll")

include(cmake/Deploy.cmake)

# --- Unit tests: engine + serialization, no FL Studio, no GUI ---
add_executable(BimbierasTests
    Tests/EngineTests.cpp
    Source/Engine/Curve.cpp
    Source/Engine/Engine.cpp
    Source/Engine/MorphSurface.cpp
    Source/State/Persistence.cpp
    Source/UI/CurvePresets.cpp)
target_include_directories(BimbierasTests PRIVATE SDK Source)
target_compile_definitions(BimbierasTests PRIVATE
    JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1
    JUCE_STANDALONE_APPLICATION=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _CRT_SECURE_NO_WARNINGS)
target_link_libraries(BimbierasTests PRIVATE juce::juce_data_structures)
target_compile_options(BimbierasTests PRIVATE /utf-8)

enable_testing()
add_test(NAME EngineTests COMMAND BimbierasTests)

# --- Dev-only offscreen UI preview (no FL Studio): PNG snapshots of the editor ---
add_executable(BimbierasPreview
    Tests/UiPreview.cpp
    ${FL_SDK_SOURCES}
    ${BIMBIERAS_SOURCES})
target_include_directories(BimbierasPreview PRIVATE SDK Source)
target_compile_definitions(BimbierasPreview PRIVATE
    JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1
    JUCE_STANDALONE_APPLICATION=1
    JUCE_MODAL_LOOPS_PERMITTED=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _CRT_SECURE_NO_WARNINGS)
target_link_libraries(BimbierasPreview PRIVATE
    juce::juce_gui_basics
    juce::juce_data_structures)
target_compile_options(BimbierasPreview PRIVATE /utf-8)