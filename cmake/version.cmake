# The game's version is 0.X. X goes up by itself with every commit that changes the game, so
# nobody has to raise it, and two people who push at the same time can't take the same one:
# it is counted from the history, starting after release 0.1.1. A commit that only touches
# notes, tests or tools does not count. android/app/build.gradle reads the next line as well.
set(VERSION_COUNT rev-list --count --no-merges --full-history d778290d5a07aae36dee253b060cb8cac2943221..HEAD -- src android packaging assets :!*.md)

# For tests: a version of your own, and another place to look for updates.
set(GAME_VERSION "" CACHE STRING "Instead of the counted version, for tests")
set(UPDATE_SOURCE "" CACHE STRING "Looks for updates at this address, for tests")

set(VERSION "${GAME_VERSION}")
find_program(GIT_PROGRAM git)
if(NOT VERSION AND GIT_PROGRAM)
    execute_process(COMMAND ${GIT_PROGRAM} ${VERSION_COUNT} WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
        OUTPUT_VARIABLE _count OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_VARIABLE _why RESULT_VARIABLE _failed)
    if(NOT _failed AND _count MATCHES "^[0-9]+$")
        math(EXPR _count "${_count} + 1")
        set(VERSION 0.${_count})
    endif()
    # Counts again after a commit, a pull or a switch to another branch.
    execute_process(COMMAND ${GIT_PROGRAM} rev-parse --path-format=absolute --git-path logs/HEAD WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
        OUTPUT_VARIABLE _log OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    if(_log AND EXISTS "${_log}")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_log}")
    endif()
endif()
if(VERSION)
    message(STATUS "Murderous Minarets ${VERSION}")
else()
    message(WARNING "Without the whole git history there is no version number. The game won't show one, nor look for updates, and can't be packed for a release. ${_why}")
endif()
