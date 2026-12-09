# Applies one patch to the JUCE checkout FetchContent made (run as its PATCH_COMMAND, in that
# checkout): cmake -DPATCH=<file> -P ApplyJucePatch.cmake. A patch already applied (the step run
# again on a later configure) is left as it is.
find_package(Git REQUIRED)

execute_process(COMMAND "${GIT_EXECUTABLE}" apply --reverse --check --whitespace=nowarn "${PATCH}"
                RESULT_VARIABLE alreadyApplied OUTPUT_QUIET ERROR_QUIET)

if(alreadyApplied EQUAL 0)
    message(STATUS "JUCE patch already applied: ${PATCH}")
    return()
endif()

execute_process(COMMAND "${GIT_EXECUTABLE}" apply --whitespace=nowarn "${PATCH}" RESULT_VARIABLE result)

if(NOT result EQUAL 0)
    message(FATAL_ERROR "Could not apply ${PATCH} to JUCE (a JUCE version other than the one pinned?)")
endif()

message(STATUS "JUCE patch applied: ${PATCH}")
