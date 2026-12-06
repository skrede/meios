cmake_minimum_required(VERSION 3.28)

# A path is carried as one list item, so the characters a CMake list splits on, groups by or escapes
# with are parked on control characters git never prints unquoted, and put back where it is named.
string(ASCII 1 meios_semicolon)
string(ASCII 2 meios_open_bracket)
string(ASCII 3 meios_close_bracket)
string(ASCII 4 meios_backslash)

function(meios_tracked_listing text_var)
    if(NOT GIT_EXECUTABLE)
        message(STATUS "SKIP: no git was found to list the tracked paths")
        return()
    endif()
    execute_process(COMMAND ${GIT_EXECUTABLE} -c core.quotepath=off ls-files
        WORKING_DIRECTORY ${MEIOS_SOURCE_DIR}
        OUTPUT_VARIABLE listing
        RESULT_VARIABLE rc
        ERROR_VARIABLE err)
    if(NOT rc EQUAL 0)
        string(STRIP "${err}" err)
        message(STATUS "SKIP: git could not list the tracked paths of ${MEIOS_SOURCE_DIR}: ${rc} ${err}")
        return()
    endif()
    set(${text_var} "${listing}" PARENT_SCOPE)
endfunction()

function(meios_paths_of text_var paths_var)
    set(listing "${${text_var}}")
    string(REPLACE ";" "${meios_semicolon}" listing "${listing}")
    string(REPLACE "[" "${meios_open_bracket}" listing "${listing}")
    string(REPLACE "]" "${meios_close_bracket}" listing "${listing}")
    string(REPLACE "\\" "${meios_backslash}" listing "${listing}")
    string(REPLACE "\r\n" "\n" listing "${listing}")
    string(REPLACE "\n" ";" paths "${listing}")
    list(REMOVE_ITEM paths "")
    set(${paths_var} "${paths}" PARENT_SCOPE)
endfunction()

# A Windows checkout can create neither a device name nor a name ending in a dot or a space.
# Every element is judged, not only the last: a directory with such a name cannot be checked out either.
# A backslash separates elements on Windows, so it is judged as one. CMake matches bytes, so each
# two-byte superscript digit is an alternative of its own, never a member of a bracket class.
function(meios_reserved path reserved_var)
    set(reserved FALSE)
    string(TOLOWER "${path}" lowered)
    string(REPLACE "${meios_backslash}" "/" lowered "${lowered}")
    string(REPLACE "/" ";" elements "${lowered}")
    foreach(element IN LISTS elements)
        string(REGEX REPLACE "\\..*$" "" stem "${element}")
        if(element MATCHES "[. ]$")
            set(reserved TRUE)
        elseif(stem MATCHES "^(con|prn|aux|nul|conin\\$|conout\\$|(com|lpt)([0-9]|¹|²|³))$")
            set(reserved TRUE)
        endif()
    endforeach()
    set(${reserved_var} ${reserved} PARENT_SCOPE)
endfunction()

function(meios_report_reserved path)
    string(REPLACE "${meios_semicolon}" ";" path "${path}")
    string(REPLACE "${meios_open_bracket}" "[" path "${path}")
    string(REPLACE "${meios_close_bracket}" "]" path "${path}")
    string(REPLACE "${meios_backslash}" "\\" path "${path}")
    message(STATUS "reserved name: ${path}")
endfunction()

if(DEFINED MEIOS_RESERVED_PATHS_FILE)
    file(READ "${MEIOS_RESERVED_PATHS_FILE}" listing)
else()
    meios_tracked_listing(listing)
    if(NOT DEFINED listing)
        return()
    endif()
endif()

meios_paths_of(listing paths)
list(LENGTH paths total)
if(total EQUAL 0)
    message(STATUS "SKIP: the list of paths to check is empty")
    return()
endif()

set(count 0)
foreach(path IN LISTS paths)
    # git quotes a path holding a control character, a quote or a backslash; no escape forms a stem.
    if(path MATCHES "^\"(.*)\"$")
        set(path "${CMAKE_MATCH_1}")
    endif()
    meios_reserved("${path}" reserved)
    if(reserved)
        meios_report_reserved("${path}")
        math(EXPR count "${count} + 1")
    endif()
endforeach()

message(STATUS "reserved names: ${count} of ${total} paths")
if(count GREATER 0)
    message(FATAL_ERROR "a Windows checkout cannot create the paths listed above; rename each one")
endif()
