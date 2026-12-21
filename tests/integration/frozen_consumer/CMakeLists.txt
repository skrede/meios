cmake_minimum_required(VERSION 3.28)
project(meios_frozen_consumer LANGUAGES CXX)

set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT MEIOS_FROZEN_SOURCE_DIR)
    message(FATAL_ERROR "Set MEIOS_FROZEN_SOURCE_DIR to the meios source tree this consumer builds against.")
endif()

set(MEIOS_CMAKE_FETCH_DEPS ON)
set(MEIOS_YAML_SUPPORT OFF)
set(MEIOS_ROS_PACKAGE_SUPPORT OFF)

# SYSTEM, as an imported package's headers already are: meios's own headers are not this consumer's to lint, and
# capturing_log_sink.h does not build under -Wextra -Werror when included as a project header.
include(FetchContent)
FetchContent_Declare(meios SOURCE_DIR "${MEIOS_FROZEN_SOURCE_DIR}" SYSTEM)
FetchContent_MakeAvailable(meios)

configure_file(frozen_robot.urdf ${CMAKE_CURRENT_BINARY_DIR}/frozen_robot.urdf COPYONLY)

# The strict flags go on this project's targets alone, so they hold the consumer's code and never meios's build.
add_executable(frozen_sink frozen_sink.cpp frozen_ordinals.cpp)
add_library(frozen_switches OBJECT EXCLUDE_FROM_ALL frozen_switches.cpp)
add_library(frozen_switches_announced OBJECT EXCLUDE_FROM_ALL frozen_switches.cpp)
foreach(target frozen_sink frozen_switches frozen_switches_announced)
    target_link_libraries(${target} PRIVATE meios::urdf meios::bundle)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Werror)
endforeach()

target_compile_definitions(frozen_sink PRIVATE MEIOS_FROZEN_FIXTURE="${CMAKE_CURRENT_BINARY_DIR}/frozen_robot.urdf")
target_compile_definitions(frozen_switches_announced PRIVATE
    MEIOS_FROZEN_ANNOUNCED_JOINT_KINDS="${CMAKE_CURRENT_SOURCE_DIR}/announced_joint_kinds.inc"
    MEIOS_FROZEN_ANNOUNCED_CODES="${CMAKE_CURRENT_SOURCE_DIR}/announced_codes.inc"
    MEIOS_FROZEN_ANNOUNCED_EMIT_STATUSES="${CMAKE_CURRENT_SOURCE_DIR}/announced_emit_statuses.inc")
