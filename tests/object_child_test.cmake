if(NOT DEFINED APP OR NOT EXISTS "${APP}")
  message(FATAL_ERROR "Application missing")
endif()
execute_process(COMMAND "${APP}" --internal-object-capture invalid
  RESULT_VARIABLE result TIMEOUT 8 OUTPUT_QUIET ERROR_QUIET)
if(NOT "${result}" STREQUAL "2")
  message(FATAL_ERROR "Invalid object helper invocation returned ${result}, expected 2")
endif()
execute_process(COMMAND "${APP}" --internal-object-capture
  RESULT_VARIABLE result TIMEOUT 8 OUTPUT_QUIET ERROR_QUIET)
if(NOT "${result}" STREQUAL "2")
  message(FATAL_ERROR "Missing object helper staging argument returned ${result}, expected 2")
endif()
message(STATUS "Invalid helper requests fail before any object capture")
