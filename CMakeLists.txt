cmake_minimum_required(VERSION 3.16)
project(bit_protocol_parser CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# ---------------------------------------------------------------------------
# Example executable
# ---------------------------------------------------------------------------
add_executable(bms_frame_example examples/bms_frame_example.cpp)
target_include_directories(bms_frame_example PRIVATE include)

if(MSVC)
  target_compile_options(bms_frame_example PRIVATE /W4)
else()
  target_compile_options(bms_frame_example PRIVATE -Wall -Wextra)
endif()

# ---------------------------------------------------------------------------
# Tests (Google Test, fetched automatically)
# ---------------------------------------------------------------------------
option(BUILD_TESTS "Build unit tests" ON)

if(BUILD_TESTS)
  include(FetchContent)
  FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG        v1.15.2
  )
  set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(googletest)

  enable_testing()

  add_executable(bit_codec_tests tests/test_bit_codec.cpp)
  target_include_directories(bit_codec_tests PRIVATE include)
  target_link_libraries(bit_codec_tests PRIVATE gtest_main)

  include(GoogleTest)
  gtest_discover_tests(bit_codec_tests)
endif()
