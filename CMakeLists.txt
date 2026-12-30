cmake_minimum_required(VERSION 3.20)
project(auth_api VERSION 1.0 LANGUAGES C CXX)  # C: needed by find_package(Threads)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(AUTH_API_BUILD_TESTS "Build the GoogleTest test suite" ON)

# ---------------------------------------------------------------------------
# Dependencies (downloaded at configure time, pinned by version + SHA-256)
# ---------------------------------------------------------------------------
include(FetchContent)
if(POLICY CMP0135)
  cmake_policy(SET CMP0135 NEW)
endif()

find_package(Threads REQUIRED)

# OpenSSL comes from the system: sudo apt install libssl-dev
find_package(OpenSSL 3.0 REQUIRED)

# Calls to Supabase are HTTPS, so cpp-httplib must be built with OpenSSL. This
# makes its CMake target define CPPHTTPLIB_OPENSSL_SUPPORT and link OpenSSL.
set(HTTPLIB_REQUIRE_OPENSSL ON CACHE BOOL "" FORCE)
set(HTTPLIB_USE_ZLIB_IF_AVAILABLE OFF CACHE BOOL "" FORCE)
set(HTTPLIB_USE_BROTLI_IF_AVAILABLE OFF CACHE BOOL "" FORCE)
set(HTTPLIB_USE_ZSTD_IF_AVAILABLE OFF CACHE BOOL "" FORCE)
set(HTTPLIB_INSTALL OFF CACHE BOOL "" FORCE)

FetchContent_Declare(httplib
  URL      https://github.com/yhirose/cpp-httplib/archive/refs/tags/v0.68.0.tar.gz
  URL_HASH SHA256=637eb1e976c613b035bfa36f158bb4710eb48127da6947c20cda24c19d43f4d8)
FetchContent_Declare(json
  URL      https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
  URL_HASH SHA256=d6c65aca6b1ed68e7a182f4757257b107ae403032760ed6ef121c9d55e81757d)
FetchContent_MakeAvailable(httplib json)

# ---------------------------------------------------------------------------
# Targets
# ---------------------------------------------------------------------------
add_library(auth_core STATIC
  src/api.cpp
  src/auth_middleware.cpp
  src/bearer.cpp
  src/config.cpp
  src/supabase_auth_client.cpp)
target_include_directories(auth_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(auth_core
  PUBLIC httplib::httplib nlohmann_json::nlohmann_json Threads::Threads)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(auth_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(auth_api src/main.cpp)
target_link_libraries(auth_api PRIVATE auth_core)

if(AUTH_API_BUILD_TESTS)
  FetchContent_Declare(googletest
    URL      https://github.com/google/googletest/archive/refs/tags/v1.17.0.tar.gz
    URL_HASH SHA256=65fab701d9829d38cb77c14acdc431d2108bfdbf8979e40eb8ae567edf10b27c)
  set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
  set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(googletest)

  enable_testing()
  include(GoogleTest)
  add_executable(auth_api_tests
    tests/api_tests.cpp
    tests/bearer_tests.cpp
    tests/config_tests.cpp
    tests/supabase_auth_client_tests.cpp)
  target_link_libraries(auth_api_tests PRIVATE auth_core GTest::gtest_main)
  gtest_discover_tests(auth_api_tests DISCOVERY_TIMEOUT 30)
endif()
