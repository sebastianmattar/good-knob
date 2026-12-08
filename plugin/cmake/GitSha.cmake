# Writes GOODKNOB_GIT_SHA (short commit SHA, "-dirty" with uncommitted changes to tracked
# files, "unknown" outside git) into OUT; rewrites it only when it changes, so an unchanged
# SHA rebuilds nothing. Run on every build by the GoodKnobGitSha target.
execute_process(COMMAND git rev-parse --short=7 HEAD WORKING_DIRECTORY "${SRC}"
                OUTPUT_VARIABLE sha OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET RESULT_VARIABLE r)
if(NOT r EQUAL 0 OR sha STREQUAL "")
    set(sha "unknown")
else()
    execute_process(COMMAND git status --porcelain --untracked-files=no WORKING_DIRECTORY "${SRC}"
                    OUTPUT_VARIABLE dirty OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    if(NOT dirty STREQUAL "")
        string(APPEND sha "-dirty")
    endif()
endif()
set(content "#pragma once\n#define GOODKNOB_GIT_SHA \"${sha}\"\n")
set(old "")
if(EXISTS "${OUT}")
    file(READ "${OUT}" old)
endif()
if(NOT old STREQUAL content)
    file(WRITE "${OUT}" "${content}")
endif()
