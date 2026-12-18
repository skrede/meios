cmake_minimum_required(VERSION 3.28)

# CXX because the module wiring declares libraries; every probe here is an INTERFACE module, so
# nothing is compiled and no case pays for a toolchain beyond its detection.
project(meios_cmake_module_export LANGUAGES CXX)

include(GNUInstallDirs)

# Included rather than copied, unlike the sibling fixture that plants an orphan: nothing here
# mutates the wiring, so the file under test is the file the build uses and no copy can drift.
include("${FX_MODULES_FILE}")

if(FX_WITHOUT_REASON STREQUAL "empty")
    meios_add_module(probe TYPE INTERFACE NOT_EXPORTABLE "")
elseif(FX_WITHOUT_REASON STREQUAL "absent")
    meios_add_module(probe TYPE INTERFACE NOT_EXPORTABLE)
endif()

# A module stating why the export cannot carry it, declared under either value of the install
# toggle: the toggle alone decides whether the declaration is an error.
if(DEFINED FX_UNEXPORTABLE_INSTALL)
    set(MEIOS_INSTALL ${FX_UNEXPORTABLE_INSTALL})
    meios_add_module(unexportable TYPE INTERFACE NOT_EXPORTABLE "the probe states a reason")
endif()
