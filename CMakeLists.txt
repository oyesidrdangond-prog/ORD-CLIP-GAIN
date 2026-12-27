cmake_minimum_required(VERSION 3.22)
project(ORD_CLIP_GAIN VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")   # sin redistribuibles

if(MSVC)
  add_compile_options(/utf-8)   # los textos con acentos del código están en UTF-8
endif()

option(ORD_BUILD_TESTS "Compilar las pruebas" ON)
set(JUCE_PATH "" CACHE PATH "Copia local de JUCE (si está vacío se descarga)")
if(JUCE_PATH)
  add_subdirectory(${JUCE_PATH} JUCE)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE GIT_TAG 8.0.4 GIT_SHALLOW ON)
  FetchContent_MakeAvailable(JUCE)
endif()

set(ORD_FORMATS VST3)
if(WIN32)
  list(APPEND ORD_FORMATS Standalone)
endif()

juce_add_plugin(OrdClipGain
  PRODUCT_NAME "ORD CLIP GAIN"
  COMPANY_NAME "ORD"
  PLUGIN_MANUFACTURER_CODE Ordp
  PLUGIN_CODE Ocg1
  FORMATS ${ORD_FORMATS}
  VST3_CATEGORIES Fx Tools
  IS_SYNTH FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS FALSE
  COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(OrdAssets SOURCES
  Assets/logo.png Assets/logo_footer.png
  Assets/Montserrat-Medium.ttf Assets/Montserrat-Bold.ttf Assets/Montserrat-Italic.ttf)
set_target_properties(OrdAssets PROPERTIES POSITION_INDEPENDENT_CODE TRUE)

target_sources(OrdClipGain PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_compile_definitions(OrdClipGain PUBLIC
  JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
if(UNIX AND NOT APPLE)   # solo para compilar en Linux sin esas extensiones de X11
  target_compile_definitions(OrdClipGain PUBLIC JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0)
endif()
target_link_libraries(OrdClipGain
  PRIVATE OrdAssets juce::juce_audio_processors juce::juce_audio_formats juce::juce_gui_basics
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

if(ORD_BUILD_TESTS)
  enable_testing()
  target_compile_definitions(OrdClipGain PUBLIC JUCE_MODAL_LOOPS_PERMITTED=1)
  add_executable(CoreTests Tests/CoreTests.cpp)
  add_test(NAME motor COMMAND CoreTests)

  add_executable(PluginTests Tests/PluginTests.cpp)
  target_link_libraries(PluginTests PRIVATE OrdClipGain)
  target_include_directories(PluginTests PRIVATE $<TARGET_PROPERTY:OrdClipGain,INCLUDE_DIRECTORIES>)
  target_compile_definitions(PluginTests PRIVATE $<TARGET_PROPERTY:OrdClipGain,COMPILE_DEFINITIONS>)
  add_test(NAME plugin COMMAND PluginTests)
endif()
