cmake_minimum_required(VERSION 3.22)
project(Starloft VERSION 0.1.0)
set(CMAKE_CXX_STANDARD 17)
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)
juce_add_plugin(Starloft PRODUCT_NAME "Starloft" COMPANY_NAME "Starloft Audio"
  PLUGIN_MANUFACTURER_CODE Strl PLUGIN_CODE Sarp FORMATS VST3 Standalone
  IS_SYNTH TRUE NEEDS_MIDI_INPUT TRUE VST3_CATEGORIES Instrument Synth)
target_sources(Starloft PRIVATE Source/Plugin.cpp)
target_compile_definitions(Starloft PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(Starloft PRIVATE juce::juce_audio_utils PUBLIC juce::juce_recommended_config_flags)
