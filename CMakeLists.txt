cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
if(APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
  set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
endif()
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()
project(SilverLining VERSION 0.1.0 LANGUAGES C CXX)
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
  target_sources(SilverLining PRIVATE src/plugin/Plugin.cpp)
  target_compile_definitions(SilverLining PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
  target_link_libraries(SilverLining
    PRIVATE silverlining_dsp juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
else()
  message(STATUS "JUCE folder not found: building only the engine and its tests")
endif()
