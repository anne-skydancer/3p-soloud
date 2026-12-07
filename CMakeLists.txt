cmake_minimum_required(VERSION 3.24)
project(soloud_package VERSION 1.0 LANGUAGES C CXX)

include(FetchContent)
include(CTest)
find_package(Git REQUIRED)

set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreadedDLL")
FetchContent_Declare(soloud_source
    GIT_REPOSITORY https://github.com/jarikomppa/soloud.git
    GIT_TAG e82fd32c1f62183922f08c14c814a02b58db1873
    GIT_PROGRESS TRUE
    PATCH_COMMAND "${CMAKE_COMMAND}" "-DGIT_EXECUTABLE=${GIT_EXECUTABLE}"
        "-DSOURCE_DIR=<SOURCE_DIR>"
        "-DPATCH_FILE=${CMAKE_CURRENT_SOURCE_DIR}/patches/miniaudio-bounded-mix.patch"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/ApplyPatch.cmake"
        COMMAND "${CMAKE_COMMAND}" "-DGIT_EXECUTABLE=${GIT_EXECUTABLE}"
        "-DSOURCE_DIR=<SOURCE_DIR>"
        "-DPATCH_FILE=${CMAKE_CURRENT_SOURCE_DIR}/patches/miniaudio-device-selection.patch"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/ApplyPatch.cmake"
        COMMAND "${CMAKE_COMMAND}" "-DGIT_EXECUTABLE=${GIT_EXECUTABLE}"
        "-DSOURCE_DIR=<SOURCE_DIR>"
        "-DPATCH_FILE=${CMAKE_CURRENT_SOURCE_DIR}/patches/soloud-lfe-layouts.patch"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/ApplyPatch.cmake"
        COMMAND "${CMAKE_COMMAND}" "-DGIT_EXECUTABLE=${GIT_EXECUTABLE}"
        "-DSOURCE_DIR=<SOURCE_DIR>"
        "-DPATCH_FILE=${CMAKE_CURRENT_SOURCE_DIR}/patches/miniaudio-position-routing.patch"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/ApplyPatch.cmake"
        # Vulkanstorm change (3p-soloud r7): the speaker layout accessor (soloud_speaker_layout.h).
        COMMAND "${CMAKE_COMMAND}" "-DGIT_EXECUTABLE=${GIT_EXECUTABLE}"
        "-DSOURCE_DIR=<SOURCE_DIR>"
        "-DPATCH_FILE=${CMAKE_CURRENT_SOURCE_DIR}/patches/miniaudio-speaker-layout.patch"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/ApplyPatch.cmake"
)
FetchContent_MakeAvailable(soloud_source)

file(GLOB soloud_core CONFIGURE_DEPENDS "${soloud_source_SOURCE_DIR}/src/core/*.cpp")
add_library(soloud STATIC
    ${soloud_core}
    "${soloud_source_SOURCE_DIR}/src/audiosource/wav/dr_impl.cpp"
    "${soloud_source_SOURCE_DIR}/src/audiosource/wav/soloud_wav.cpp"
    "${soloud_source_SOURCE_DIR}/src/audiosource/wav/soloud_wavstream.cpp"
    "${soloud_source_SOURCE_DIR}/src/audiosource/wav/stb_vorbis.c"
    "${soloud_source_SOURCE_DIR}/src/backend/miniaudio/soloud_miniaudio.cpp"
    "${soloud_source_SOURCE_DIR}/src/backend/nosound/soloud_nosound.cpp"
    "${soloud_source_SOURCE_DIR}/src/backend/null/soloud_null.cpp"
)
set_target_properties(soloud PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_compile_features(soloud PUBLIC cxx_std_11)
target_compile_definitions(soloud PRIVATE WITH_MINIAUDIO=1 WITH_NOSOUND=1 WITH_NULL=1)
target_include_directories(soloud PUBLIC
    "${soloud_source_SOURCE_DIR}/include"
    "${soloud_source_SOURCE_DIR}/src/backend/miniaudio"
)
if(UNIX)
    find_package(Threads REQUIRED)
    target_link_libraries(soloud PUBLIC Threads::Threads ${CMAKE_DL_LIBS})
endif()

install(TARGETS soloud ARCHIVE DESTINATION lib/release)
install(DIRECTORY "${soloud_source_SOURCE_DIR}/include/" DESTINATION include/soloud
    FILES_MATCHING PATTERN "*.h")
install(FILES "${soloud_source_SOURCE_DIR}/src/backend/miniaudio/miniaudio.h"
    DESTINATION include/soloud)
# Vulkanstorm change (3p-soloud r6): dr_mp3.h, so the viewer can decode MP3 with the same
# DR_MP3_FLOAT_OUTPUT and DR_MP3_NO_STDIO settings the library is compiled with (dr_impl.cpp).
install(FILES "${soloud_source_SOURCE_DIR}/src/audiosource/wav/dr_mp3.h"
    DESTINATION include/soloud)
install(FILES "${soloud_source_SOURCE_DIR}/LICENSE" DESTINATION LICENSES RENAME soloud.txt)
install(FILES "${soloud_source_SOURCE_DIR}/src/backend/miniaudio/miniaudio.h"
    DESTINATION LICENSES RENAME soloud-miniaudio.txt)
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/VERSION.txt" DESTINATION .)

if(BUILD_TESTING)
    foreach(test_name callback layout mix speaker_layout)
        add_executable(soloud_${test_name}_test tests/${test_name}.cpp)
        target_link_libraries(soloud_${test_name}_test PRIVATE soloud)
        target_include_directories(soloud_${test_name}_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tests")
    endforeach()
    add_test(NAME soloud_callback_bounds COMMAND soloud_callback_test)
    add_test(NAME soloud_speaker_layout COMMAND soloud_layout_test)
    add_test(NAME soloud_mix_lfe COMMAND soloud_mix_test)
    # Vulkanstorm change (3p-soloud r7): the speaker layout accessor test.
    add_test(NAME soloud_layout_accessor COMMAND soloud_speaker_layout_test)
endif()
