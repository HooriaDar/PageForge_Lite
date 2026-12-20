cmake_minimum_required(VERSION 3.16)
project(PageForgeLite LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

option(PAGEFORGE_ASAN "Build with AddressSanitizer" OFF)
option(PAGEFORGE_BUILD_TESTS "Build the GoogleTest unit tests" OFF)

if(PAGEFORGE_ASAN)
  if(MSVC)
    add_compile_options(/fsanitize=address /Zi)
  else()
    add_compile_options(-fsanitize=address -fno-omit-frame-pointer -g)
    add_link_options(-fsanitize=address)
  endif()
endif()

# all the simulator code, shared by sim, index_sim and the tests
add_library(pageforge STATIC
  src/trace.cpp
  src/lru.cpp
  src/clock.cpp
  src/lru2.cpp
  src/arc.cpp
  src/policy_factory.cpp
  src/buffer_pool.cpp
  src/ops.cpp
  src/hash_index.cpp
  src/btree_index.cpp
)
target_include_directories(pageforge PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
if(MSVC)
  target_compile_options(pageforge PRIVATE /W4 /EHsc)
else()
  target_compile_options(pageforge PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(sim src/sim_main.cpp)
target_link_libraries(sim PRIVATE pageforge)

add_executable(index_sim src/index_main.cpp)
target_link_libraries(index_sim PRIVATE pageforge)

if(PAGEFORGE_BUILD_TESTS)
  enable_testing()
  find_package(GTest QUIET)
  if(NOT GTest_FOUND)
    # GoogleTest is not installed, download it
    if(POLICY CMP0135)
      cmake_policy(SET CMP0135 NEW)
    endif()
    include(FetchContent)
    FetchContent_Declare(googletest
      URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.zip)
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)
  endif()

  add_executable(pageforge_tests
    tests/test_policies.cpp
    tests/test_indexes.cpp
  )
  target_link_libraries(pageforge_tests PRIVATE pageforge GTest::gtest_main)
  target_compile_definitions(pageforge_tests PRIVATE
    PAGEFORGE_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
  include(GoogleTest)
  gtest_discover_tests(pageforge_tests)
endif()
