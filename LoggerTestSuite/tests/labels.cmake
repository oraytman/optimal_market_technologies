# CTest loads this after GoogleTest discovery. New tests default to regression.
set(known_defects
  LoggerTest.LastErrorSurvivesCallerBufferReuse
  LoggerTest.LastErrorSurvivesCallerMutation
  LoggerTest.RemovesAllExpiredMessagesAfterBurst
  LoggerTest.CountExpiresDuringIdlePeriod
  LoggerTest.ExactOneSecondBoundary
  LoggerTest.InvalidLevelRejected
  LoggerTest.OpenFailureIsReported
  LoggerTest.RollingCountIgnoresWallClockAdjustment)
foreach(case_name IN LISTS logger_tests_TESTS)
  list(FIND known_defects "${case_name}" index)
  if(index EQUAL -1)
    set_tests_properties("${case_name}" PROPERTIES LABELS "unit;regression")
  else()
    set_tests_properties("${case_name}" PROPERTIES LABELS "unit;defects")
  endif()
endforeach()
