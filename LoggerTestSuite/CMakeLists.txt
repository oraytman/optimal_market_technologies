cmake_minimum_required(VERSION 3.21...3.30)
project(LoggerTestSuite LANGUAGES CXX)
enable_testing()
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(GTest CONFIG QUIET)
if(NOT TARGET GTest::gmock_main)
  include(FetchContent)
  set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
  set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(googletest URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.zip)
  FetchContent_MakeAvailable(googletest)
endif()

option(LOGGER_USE_NEW "Test src/logger-new.cpp instead of the original" OFF)
if(LOGGER_USE_NEW)
  message(STATUS "Testing src/logger-new.cpp")
  add_compile_definitions(LOGGER_USE_NEW LOGGER_NO_DEMO_MAIN)
else()
  message(STATUS "Testing src/logger.cpp")
  # Only the test copy redirects the clock and excludes the example entry point.
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS src/logger.cpp)
  file(READ src/logger.cpp source)
  if(WIN32)
    string(REPLACE "#include <sys/time.h>" "#include <winsock2.h>" source "${source}")
  endif()
  string(REPLACE "gettimeofday(&now, NULL);" "readTestClock(now);" source "${source}")
  string(FIND "${source}" "int main()" demo_start)
  if(NOT demo_start EQUAL -1)
    string(SUBSTRING "${source}" 0 ${demo_start} source)
  endif()
  file(CONFIGURE OUTPUT logger_test_impl.hpp CONTENT "@source@" @ONLY)
endif()
add_executable(logger_tests tests/logger_test.cpp)
target_include_directories(logger_tests PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_compile_definitions(logger_tests PRIVATE NOMINMAX _CRT_SECURE_NO_WARNINGS)
target_link_libraries(logger_tests PRIVATE GTest::gmock_main)
include(GoogleTest)
gtest_discover_tests(logger_tests PROPERTIES LABELS unit DISCOVERY_MODE PRE_TEST)

set_property(DIRECTORY APPEND PROPERTY TEST_INCLUDE_FILES "${CMAKE_CURRENT_SOURCE_DIR}/tests/labels.cmake")
option(LOGGER_BUILD_SANITIZERS "Build and register Logger sanitizer harnesses" ON)
if(LOGGER_BUILD_SANITIZERS)
  include(LoggerSanitizers.cmake)
endif()

string(TOLOWER "${CMAKE_SYSTEM_NAME}" platform)
if(APPLE)
  set(platform macos)
endif()
if(LOGGER_USE_NEW)
  string(APPEND platform "-new")
endif()
set(report_dir "${CMAKE_CURRENT_SOURCE_DIR}/results")
function(logger_run target suffix)
  add_custom_target(${target}
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${report_dir}"
    COMMAND "${CMAKE_CTEST_COMMAND}" --test-dir "${CMAKE_CURRENT_BINARY_DIR}"
            "$<$<BOOL:$<CONFIG>>:-C>" "$<CONFIG>" ${ARGN}
            --no-tests=error --output-on-failure
            --output-log "${report_dir}/${platform}${suffix}.log"
            --output-junit "${report_dir}/${platform}${suffix}.xml"
    DEPENDS logger_tests
    COMMAND_EXPAND_LISTS USES_TERMINAL VERBATIM)
endfunction()
logger_run(run_logger_tests "")
logger_run(run_logger_regression "-regression" -L "^regression$")
logger_run(run_logger_defects "-defects" -L "^defects$")
if(LOGGER_BUILD_SANITIZERS)
  logger_run(run_logger_sanitizers "-sanitizers" -L "^harness$")
  add_dependencies(run_logger_tests logger_harnesses)
  add_dependencies(run_logger_sanitizers logger_harnesses)
endif()

# Use the generator's clean rules to preserve reports and dependency sources.
add_custom_target(cles)
if(CMAKE_CONFIGURATION_TYPES)
  foreach(config IN LISTS CMAKE_CONFIGURATION_TYPES)
    add_custom_command(TARGET cles POST_BUILD
      COMMAND "${CMAKE_COMMAND}" --build "${CMAKE_BINARY_DIR}" --config "${config}" --parallel 1 --target clean VERBATIM)
  endforeach()
else()
  add_custom_command(TARGET cles POST_BUILD
    COMMAND "${CMAKE_COMMAND}" --build "${CMAKE_BINARY_DIR}" --parallel 1 --target clean VERBATIM)
endif()
add_custom_target(clean_all_binaries DEPENDS cles)

