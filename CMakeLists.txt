cmake_minimum_required(VERSION 3.22)
project(OmniForge VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>") # no extra runtime install needed

include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(OmniForge
  COMPANY_NAME "OmniForge" PRODUCT_NAME "OmniForge"
  PLUGIN_MANUFACTURER_CODE Omni PLUGIN_CODE OmFg
  IS_SYNTH TRUE NEEDS_MIDI_INPUT TRUE VST3_CATEGORIES Instrument Synth
  COPY_PLUGIN_AFTER_BUILD FALSE FORMATS VST3)

target_sources(OmniForge PRIVATE Source/Plugin.cpp)
target_compile_definitions(OmniForge PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0
  JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0) # last three only matter on Linux
target_link_libraries(OmniForge PRIVATE juce::juce_audio_formats juce::juce_audio_processors juce::juce_gui_extra
  PUBLIC juce::juce_recommended_config_flags)
