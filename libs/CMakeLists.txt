add_subdirectory(tuning-library EXCLUDE_FROM_ALL)
# add_subdirectory(vst3sdk)
juce_add_module(surgesynthteam_tuningui)

add_library(simde INTERFACE)
target_include_directories(simde INTERFACE "${CMAKE_SOURCE_DIR}/libs/simde-master")

include(FetchContent)
set(SST_BASIC_BLOCKS_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(SST_BASIC_BLOCKS_SIMD_OMIT_NATIVE_ALIASES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
    sst-basic-blocks
    GIT_REPOSITORY https://github.com/surge-synthesizer/sst-basic-blocks.git
    GIT_TAG 50cedabd79b863e530e1906da2826946f1039c15
)
FetchContent_MakeAvailable(sst-basic-blocks)
target_link_libraries(sst-basic-blocks INTERFACE simde)

add_subdirectory(sst-waveshapers EXCLUDE_FROM_ALL)
target_compile_features(sst-waveshapers INTERFACE cxx_std_20)
target_link_libraries(sst-waveshapers INTERFACE simde)
