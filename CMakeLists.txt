cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
if(APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
  set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
endif()
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()
project(SilverLining VERSION 0.4.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Sound engine: no framework needed.
add_library(silverlining_dsp STATIC src/dsp/Engine.cpp)
set_target_properties(silverlining_dsp PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(silverlining_dsp PUBLIC src/dsp)
add_executable(sltest tools/sltest.cpp)
target_link_libraries(sltest PRIVATE silverlining_dsp)

# JUCE 9.0.7, checked out into ./JUCE (not committed).
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
  add_subdirectory(JUCE)
  set(SL_FORMATS VST3)
  if(APPLE)
    list(APPEND SL_FORMATS AU)
  endif()
  juce_add_plugin(SilverLining
    PRODUCT_NAME "Silver Lining"
    COMPANY_NAME "Dāvis"
    BUNDLE_ID "com.davis.silverlining"
    PLUGIN_MANUFACTURER_CODE Dvis
    PLUGIN_CODE SvLn
    FORMATS ${SL_FORMATS}
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Mastering
    COPY_PLUGIN_AFTER_BUILD FALSE)
  juce_add_binary_data(silverlining_assets HEADER_NAME SilverLiningAssets.h NAMESPACE SilverLiningAssets
    SOURCES assets/font/Unbounded.ttf assets/font/OFL.txt)
  set_target_properties(silverlining_assets PROPERTIES POSITION_INDEPENDENT_CODE ON)
  target_sources(SilverLining PRIVATE src/plugin/Plugin.cpp)
  target_compile_definitions(SilverLining PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
  target_link_libraries(SilverLining
    PRIVATE silverlining_dsp silverlining_assets juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

  # Loads the built plugin like a DAW and checks latency, bypass and session save/restore.
  juce_add_console_app(hosttest)
  target_sources(hosttest PRIVATE tools/hosttest.cpp tools/capture$<IF:$<PLATFORM_ID:Darwin>,.mm,.cpp>)
  target_compile_definitions(hosttest PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_PLUGINHOST_VST3=1 JUCE_PLUGINHOST_AU=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
  target_link_libraries(hosttest PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
  set_target_properties(hosttest PROPERTIES EXCLUDE_FROM_ALL TRUE OSX_ARCHITECTURES "${CMAKE_HOST_SYSTEM_PROCESSOR}")

  juce_add_console_app(uitest)
  target_sources(uitest PRIVATE tools/uitest.cpp)
  target_compile_definitions(uitest PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
  target_link_libraries(uitest PRIVATE silverlining_dsp silverlining_assets juce::juce_audio_utils juce::juce_recommended_config_flags)
  set_target_properties(uitest PROPERTIES EXCLUDE_FROM_ALL TRUE OSX_ARCHITECTURES "${CMAKE_HOST_SYSTEM_PROCESSOR}")
else()
  message(STATUS "JUCE folder not found: building only the engine and its tests")
endif()
