# The zip reader and the zip writer are separate components behind separate options, and both link
# the same fetched dependency. So each of the four ways to build them is installed and judged by a
# project outside the build: what is there is found, and what is not is refused.
#
# Every pattern here spells its inter-word spaces as a whitespace character class for the reason
# given at the head of cases-refusal.cmake.

# miniz is told to install itself, or a fetched one turns meios's own install off. The sources this
# build already has are handed on, so a case clones them only where there are none.
set(_archive_export_build "-DFX_MEIOS_SOURCE_DIR=${meios_SOURCE_DIR}" -DFX_PARENT_INSTALL=ON
                          -DPUGIXML_INSTALL=ON -DINSTALL_PROJECT=ON
                          -DMEIOS_ROS_PACKAGE_SUPPORT=OFF -DMEIOS_YAML_SUPPORT=OFF)
if(miniz_SOURCE_DIR AND EXISTS "${miniz_SOURCE_DIR}/miniz.h")
    list(APPEND _archive_export_build "-DFETCHCONTENT_SOURCE_DIR_MINIZ=${miniz_SOURCE_DIR}")
endif()

function(_archive_export_library name out)
    set(${out}
        "${CMAKE_INSTALL_LIBDIR}/${CMAKE_STATIC_LIBRARY_PREFIX}${name}${CMAKE_STATIC_LIBRARY_SUFFIX}"
        PARENT_SCOPE)
endfunction()

_archive_export_library(miniz _archive_export_miniz)
_archive_export_library(meios_source-zip _archive_export_reader)
_archive_export_library(meios_archive-zip _archive_export_writer)
string(APPEND _archive_export_miniz ",${CMAKE_INSTALL_INCLUDEDIR}/miniz")
string(APPEND _archive_export_miniz ",${CMAKE_INSTALL_LIBDIR}/cmake/miniz")
string(APPEND _archive_export_reader ",${CMAKE_INSTALL_INCLUDEDIR}/meios/source_zip/zip_source.h")
string(APPEND _archive_export_writer ",${CMAKE_INSTALL_INCLUDEDIR}/meios/archive/zip_writer.h")
set(_archive_export_targets "${CMAKE_INSTALL_LIBDIR}/cmake/meios/meiosTargets.cmake")

set(_archive_export_request -DFX_FIND_PACKAGE=ON -DFX_NAME=demo
                            -DFX_SOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/origin/clean)
set(_archive_export_refusal "meios_FOUND[ \t\r\n]+to[ \t\r\n]+FALSE")
set(_archive_export_opened ".*zip-consumer:[ \t\r\n]+opened=TRUE")

# The whole link interface is spelled out, so the case fails if the reader comes to ask a consumer
# for the bundle module or for anything else.
string(CONCAT _archive_export_interface "meios::source-zip PROPERTIES[^)]*"
    "INTERFACE_LINK_LIBRARIES .meios::io..?[$]<LINK_ONLY:miniz::miniz>.[\r\n]")
string(JOIN "[ \t\r\n]+" _archive_export_found meios-fixture: found meios=TRUE source-zip=TRUE
    "archive-zip=FALSE${_archive_export_opened}")
meios_cmake_case(cmake_install_exports_zip_reader
    FIXTURE subproject
    DRIVER  meios_subproject_case.cmake
    EXTRA   ${_archive_export_build} -DMEIOS_SOURCE_ZIP_SUPPORT=ON
    BUILD_TARGET meios_source-zip
    INSTALL ON
    TIMEOUT 1800
    REQUIRE_INSTALLED ${_archive_export_reader}
    REQUIRE_PREFIX_ABSENT ${_archive_export_writer}
    REQUIRE_CONTAINS "${_archive_export_targets},${_archive_export_interface}"
    REQUIRE_PREFIX_LACKS "${_archive_export_targets},meios-core/src"
    CONSUMER module
    CONSUMER_EXTRA ${_archive_export_request} -DFX_COMPONENTS=source-zip
                   -DFX_OPTIONAL_COMPONENTS=archive-zip -DFX_LINK_COMPONENT=source-zip
                   -DFX_LINK_SOURCE=zip_component_consumer.cpp
    CONSUMER_BUILD ON
    MATCHES "${_archive_export_found}")

# The config file a build writes is read where it lies, since it asks for miniz before it comes to the
# targets, so nothing is compiled. pugixml is given, so that the refusal is of the older miniz alone.
set(_archive_export_stubs "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/stub-packages")
set(_archive_export_work "${CMAKE_CURRENT_BINARY_DIR}/work/cmake_install_older_miniz_refused")
meios_cmake_case(cmake_install_older_miniz_refused
    FIXTURE subproject
    DRIVER  meios_subproject_case.cmake
    EXTRA   ${_archive_export_build} -DMEIOS_SOURCE_ZIP_SUPPORT=ON
    TIMEOUT 900
    CONSUMER module
    CONSUMER_EXTRA ${_archive_export_request} -DFX_COMPONENTS=source-zip
                   "-Dmeios_DIR=${_archive_export_work}/tree/meios-build"
                   "-Dpugixml_ROOT=${_archive_export_stubs}" "-Dminiz_ROOT=${_archive_export_stubs}"
    REFUSES "version[ \t\r\n]+.3[.]1[.]2.*miniz-config[.]cmake,[ \t\r\n]+version:[ \t\r\n]+3[.]1[.]1")

# The control requires the writer, so the refusal is of the reader and not of this prefix.
meios_cmake_case(cmake_install_exports_zip_writer
    FIXTURE subproject
    DRIVER  meios_subproject_case.cmake
    EXTRA   ${_archive_export_build} -DMEIOS_ARCHIVE_ZIP_SUPPORT=ON
    BUILD_TARGET meios_archive-zip
    INSTALL ON
    TIMEOUT 1800
    REQUIRE_INSTALLED ${_archive_export_writer}
    REQUIRE_PREFIX_ABSENT ${_archive_export_reader}
    REQUIRE_CONTAINS "${_archive_export_targets},meios::archive-zip"
    REQUIRE_PREFIX_LACKS "${_archive_export_targets},meios::source-zip"
    CONSUMER module
    CONSUMER_EXTRA ${_archive_export_request} -DFX_COMPONENTS=source-zip
    CONSUMER_CONTROL ${_archive_export_request} -DFX_COMPONENTS=archive-zip
                     -DFX_LINK_COMPONENT=archive-zip
    REFUSES "${_archive_export_refusal}")

# Neither module's target builds the other, so this case builds everything.
set(_archive_export_every all)
if(CMAKE_GENERATOR MATCHES "Visual Studio|Xcode")
    set(_archive_export_every ALL_BUILD)
endif()
string(JOIN "[ \t\r\n]+" _archive_export_found meios-fixture: found meios=TRUE source-zip=TRUE
    "archive-zip=TRUE${_archive_export_opened}")
meios_cmake_case(cmake_install_exports_zip_both
    FIXTURE subproject
    DRIVER  meios_subproject_case.cmake
    EXTRA   ${_archive_export_build} -DMEIOS_SOURCE_ZIP_SUPPORT=ON -DMEIOS_ARCHIVE_ZIP_SUPPORT=ON
    BUILD_TARGET ${_archive_export_every}
    INSTALL ON
    TIMEOUT 1800
    REQUIRE_INSTALLED ${_archive_export_reader},${_archive_export_writer}
    REQUIRE_CONTAINS "${_archive_export_targets},meios::archive-zip.*${_archive_export_interface}"
    CONSUMER module
    CONSUMER_EXTRA ${_archive_export_request} -DFX_COMPONENTS=source-zip,archive-zip
                   -DFX_LINK_COMPONENT=source-zip,archive-zip
                   -DFX_LINK_SOURCE=zip_component_consumer.cpp
    CONSUMER_BUILD ON
    MATCHES "${_archive_export_found}")

meios_cmake_case(cmake_install_zip_reader_absent
    FIXTURE subproject
    DRIVER  meios_subproject_case.cmake
    EXTRA   ${_archive_export_build}
    BUILD_TARGET meios_core
    INSTALL ON
    TIMEOUT 1800
    REQUIRE_PREFIX_ABSENT ${_archive_export_reader},${_archive_export_writer},${_archive_export_miniz}
    REQUIRE_PREFIX_LACKS "${_archive_export_targets},miniz"
    CONSUMER module
    CONSUMER_EXTRA ${_archive_export_request} -DFX_COMPONENTS=source-zip
    CONSUMER_CONTROL ${_archive_export_request}
    REFUSES "${_archive_export_refusal}")
