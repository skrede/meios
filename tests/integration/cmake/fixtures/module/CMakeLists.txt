cmake_minimum_required(VERSION 3.28)

# NONE is deliberate: acquisition, containment, claims and refusal all complete before generation
# and need no toolchain, which removes the whole compiler-passthrough surface and keeps a case well
# under a second. The one path that reaches an installed package instead enables the language that
# package's own targets carry.
if(FX_FIND_PACKAGE)
    project(meios_cmake_fixture LANGUAGES CXX)
else()
    project(meios_cmake_fixture NONE)
endif()

# Two ways in, and which one a case takes is what that case asserts: the module path reaches the
# working tree's modules, while find_package reaches the copies an install prefix carries and
# refuses a component the installed export does not.
if(FX_FIND_PACKAGE)
    string(REPLACE "," ";" _required "${FX_COMPONENTS}")
    string(REPLACE "," ";" _optional "${FX_OPTIONAL_COMPONENTS}")
    set(_components "")
    if(_required)
        list(APPEND _components COMPONENTS ${_required})
    endif()
    if(_optional)
        list(APPEND _components OPTIONAL_COMPONENTS ${_optional})
    endif()
    # CMake keeps a builtin reachable under its underscore name when a function overrides it, which is
    # the one place a QUIET search's silence can be observed from inside the configure.
    if(FX_QUIET)
        list(PREPEND _components QUIET)
        function(message)
            if("${ARGV}" MATCHES "meios: marking .* not found")
                set_property(GLOBAL PROPERTY FX_MARKED_ALOUD TRUE)
            endif()
            _message(${ARGV})
        endfunction()
    endif()
    find_package(meios CONFIG REQUIRED ${_components})
    get_property(_marked_aloud GLOBAL PROPERTY FX_MARKED_ALOUD)
    if(_marked_aloud)
        message(FATAL_ERROR "meios-fixture: a QUIET search printed a component marking")
    endif()
    # find_package sets meios_FOUND to 1, where the config spells its components TRUE or FALSE.
    if(FX_COMPONENTS OR FX_OPTIONAL_COMPONENTS)
        set(_found "meios-fixture: found meios=FALSE")
        if(meios_FOUND)
            set(_found "meios-fixture: found meios=TRUE")
        endif()
        foreach(_component IN LISTS _required _optional)
            string(APPEND _found " ${_component}=${meios_${_component}_FOUND}")
        endforeach()
        message(STATUS "${_found}")
    endif()
else()
    include(MeiosDeclareResource)
endif()

# Generation resolves a component's link interface only for a target that links it, so a case that
# names the component gets a consumer that must resolve it. A case that builds the consumer runs it
# too, and its failure fails that build.
if(FX_LINK_COMPONENT)
    if(NOT FX_LINK_SOURCE)
        set(FX_LINK_SOURCE component_consumer.cpp)
    endif()
    string(REPLACE "," ";meios::" _linked "meios::${FX_LINK_COMPONENT}")
    add_executable(fx_component_consumer ${FX_LINK_SOURCE})
    target_link_libraries(fx_component_consumer PRIVATE ${_linked})
    add_custom_command(TARGET fx_component_consumer POST_BUILD COMMAND fx_component_consumer)
endif()

set(_args NAME "${FX_NAME}")
foreach(_keyword IN ITEMS URL HASH GIT_REPOSITORY GIT_TAG SOURCE_DIR SUBDIR)
    if(FX_${_keyword})
        list(APPEND _args ${_keyword} "${FX_${_keyword}}")
    endif()
endforeach()
if(FX_SPARSE_PATHS)
    list(APPEND _args SPARSE_PATHS ${FX_SPARSE_PATHS})
endif()
if(FX_STRIP_TOP_LEVEL)
    list(APPEND _args STRIP_TOP_LEVEL)
endif()

meios_declare_resource(${_args} OUT_DIR _tree)

# ',' separates a multi-entry assertion because ';' is already spoken for: it is what separates the
# elements the case hands the driver through a single -D.
string(REPLACE "," ";" _require_dirs   "${FX_REQUIRE_DIR}")
string(REPLACE "," ";" _require_files  "${FX_REQUIRE_FILE}")
string(REPLACE "," ";" _require_absent "${FX_REQUIRE_ABSENT}")

foreach(_rel IN LISTS _require_dirs)
    if(NOT IS_DIRECTORY "${_tree}/${_rel}")
        message(FATAL_ERROR "meios-fixture: '${_rel}' is not a directory under ${_tree}")
    endif()
endforeach()
foreach(_rel IN LISTS _require_files)
    if(NOT EXISTS "${_tree}/${_rel}" OR IS_DIRECTORY "${_tree}/${_rel}")
        message(FATAL_ERROR "meios-fixture: '${_rel}' is not a file under ${_tree}")
    endif()
endforeach()
foreach(_rel IN LISTS _require_absent)
    if(EXISTS "${_tree}/${_rel}")
        message(FATAL_ERROR "meios-fixture: '${_rel}' is present under ${_tree} and should not be")
    endif()
endforeach()
if(FX_MARK)
    file(WRITE "${_tree}/${FX_MARK}" "")
endif()
