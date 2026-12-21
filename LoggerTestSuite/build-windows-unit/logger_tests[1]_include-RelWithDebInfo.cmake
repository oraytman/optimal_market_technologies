if(EXISTS "C:/Sandbox/optimal_market_technologies/LoggerTestSuite/build-windows-unit/RelWithDebInfo/logger_tests.exe")
  if(NOT EXISTS "C:/Sandbox/optimal_market_technologies/LoggerTestSuite/build-windows-unit/logger_tests[1]_tests-RelWithDebInfo.cmake" OR
     NOT "C:/Sandbox/optimal_market_technologies/LoggerTestSuite/build-windows-unit/logger_tests[1]_tests-RelWithDebInfo.cmake" IS_NEWER_THAN "C:/Sandbox/optimal_market_technologies/LoggerTestSuite/build-windows-unit/RelWithDebInfo/logger_tests.exe" OR
     NOT "C:/Sandbox/optimal_market_technologies/LoggerTestSuite/build-windows-unit/logger_tests[1]_tests-RelWithDebInfo.cmake" IS_NEWER_THAN "${CMAKE_CURRENT_LIST_FILE}")
    include("C:/Program Files/Microsoft Visual Studio/18/Community/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/share/cmake-4.3/Modules/GoogleTestAddTests.cmake")
    gtest_discover_tests_impl(
      TEST_EXECUTABLE [==[C:/Sandbox/optimal_market_technologies/LoggerTestSuite/build-windows-unit/RelWithDebInfo/logger_tests.exe]==]
      TEST_EXECUTOR [==[]==]
      TEST_WORKING_DIR [==[C:/Sandbox/optimal_market_technologies/LoggerTestSuite/build-windows-unit]==]
      TEST_EXTRA_ARGS [==[]==]
      TEST_PROPERTIES [==[LABELS;unit]==]
      TEST_PREFIX [==[]==]
      TEST_SUFFIX [==[]==]
      TEST_FILTER [==[]==]
      NO_PRETTY_TYPES [==[FALSE]==]
      NO_PRETTY_VALUES [==[FALSE]==]
      TEST_LIST [==[logger_tests_TESTS]==]
      CTEST_FILE [==[C:/Sandbox/optimal_market_technologies/LoggerTestSuite/build-windows-unit/logger_tests[1]_tests-RelWithDebInfo.cmake]==]
      TEST_DISCOVERY_TIMEOUT [==[5]==]
      TEST_DISCOVERY_EXTRA_ARGS [==[]==]
      TEST_XML_OUTPUT_DIR [==[]==]
    )
  endif()
  include("C:/Sandbox/optimal_market_technologies/LoggerTestSuite/build-windows-unit/logger_tests[1]_tests-RelWithDebInfo.cmake")
else()
  add_test(logger_tests_NOT_BUILT logger_tests_NOT_BUILT)
endif()
