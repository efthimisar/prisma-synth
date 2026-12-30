cmake_minimum_required(VERSION 3.22)
project(PrismaSynth VERSION 0.1.0)
set(CMAKE_CXX_STANDARD 17)
if(APPLE)
  set(CMAKE_OSX_DEPLOYMENT_TARGET 11.0 CACHE STRING "" FORCE)
endif()
if(DEFINED JUCE_DIR_LOCAL)
  add_subdirectory(${JUCE_DIR_LOCAL} JUCE)
else()
  include(FetchContent)
  FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(juce)
endif()

# Η μηχανή ήχου
file(GLOB ENGINE engine/lemus/*.cpp)
add_library(sh101 STATIC ${ENGINE})
target_include_directories(sh101 PUBLIC engine Source)
set_target_properties(sh101 PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_compile_options(sh101 PRIVATE -O3 -fno-math-errno)

juce_add_plugin(PrismaSynth
  PRODUCT_NAME "Prisma Synth"
  COMPANY_NAME "Prisma Audio"
  BUNDLE_ID com.prismaaudio.prismasynth
  PLUGIN_MANUFACTURER_CODE PrsA
  PLUGIN_CODE PrSy
  FORMATS VST3
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  VST3_CATEGORIES Instrument Synth
  COPY_PLUGIN_AFTER_BUILD FALSE)
juce_add_binary_data(PrismaSynthData SOURCES Art/Carlito-Bold.ttf)
target_sources(PrismaSynth PRIVATE Source/Plugin.cpp)
target_compile_definitions(PrismaSynth PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(PrismaSynth PRIVATE PrismaSynthData juce::juce_audio_utils sh101
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)

option(PRISMA_TESTS "Πρόγραμμα δοκιμών" OFF)
if(PRISMA_TESTS)
  juce_add_console_app(prisma_test)
  target_sources(prisma_test PRIVATE tests/host_test.cpp)
  target_compile_definitions(prisma_test PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
  target_link_libraries(prisma_test PRIVATE PrismaSynthData juce::juce_audio_utils sh101 juce::juce_recommended_config_flags)
  add_executable(engine_test tests/engine_test.cpp)
  target_link_libraries(engine_test PRIVATE sh101)
  target_compile_options(engine_test PRIVATE -O3 -fno-math-errno)
  juce_add_console_app(make_art)
  target_sources(make_art PRIVATE tools/make_art.cpp)
  target_compile_definitions(make_art PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
  target_link_libraries(make_art PRIVATE PrismaSynthData juce::juce_audio_utils sh101 juce::juce_recommended_config_flags)
  if(DEFINED FLOW_DIR)
    juce_add_console_app(prisma_vst3_test)
    target_sources(prisma_vst3_test PRIVATE tests/vst3_test.cpp)
    target_include_directories(prisma_vst3_test PRIVATE ${FLOW_DIR}/Source)
    target_compile_definitions(prisma_vst3_test PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(prisma_vst3_test PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
  endif()
endif()

# Οι σελίδες του S88 μέσα στο ίδιο το plugin, από όπου τις διαβάζει το Flow
add_custom_target(PrismaSynth_S88 ALL
  COMMAND ${CMAKE_COMMAND} -DBIN=$<TARGET_FILE_DIR:PrismaSynth_VST3> -DSRC=${CMAKE_SOURCE_DIR} -P ${CMAKE_SOURCE_DIR}/tools/pack_s88.cmake)
add_dependencies(PrismaSynth_S88 PrismaSynth_VST3)
