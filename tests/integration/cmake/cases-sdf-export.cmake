# The SDF reader is installed, found by its component name and run by a project outside the build.
#
# Every pattern here spells its inter-word spaces as a whitespace character class for the reason
# given at the head of cases-refusal.cmake.

# pugixml is told to install itself, so the prefix is complete on a host that has none.
set(_sdf_export_build "-DFX_MEIOS_SOURCE_DIR=${meios_SOURCE_DIR}" -DFX_PARENT_INSTALL=ON
                      -DPUGIXML_INSTALL=ON
                      -DMEIOS_ROS_PACKAGE_SUPPORT=OFF -DMEIOS_YAML_SUPPORT=OFF)

set(_sdf_export_headers "${CMAKE_INSTALL_INCLUDEDIR}/meios/sdf.h")
foreach(_sdf_export_name IN ITEMS sdf_reader sdf_context plugin_policy load load_into sdf_load_options)
    string(APPEND _sdf_export_headers
        ",${CMAKE_INSTALL_INCLUDEDIR}/meios/sdf/${_sdf_export_name}.h")
endforeach()
set(_sdf_export_targets "${CMAKE_INSTALL_LIBDIR}/cmake/meios/meiosTargets.cmake")

# Both link interfaces are spelled out to their closing quote, so the case fails if the component
# comes to ask a consumer for anything more, or the archive behind it for more than pugixml.
string(CONCAT _sdf_export_interface
    "meios::core[ \t]+PROPERTIES[^)]*"
    "INTERFACE_LINK_LIBRARIES[ \t]+..?[$]<LINK_ONLY:pugixml::pugixml>.[\r\n]"
    ".*meios::sdf[ \t]+PROPERTIES[^)]*"
    "INTERFACE_LINK_LIBRARIES[ \t]+.meios::core.meios::model.meios::io.[\r\n]")

string(JOIN "[ \t\r\n]+" _sdf_export_found meios-fixture: found meios=TRUE
    "sdf=TRUE.*sdf-consumer:" link=base "mass=2[.]5.*sdf-consumer:" "finished=TRUE.*sdf-consumer:"
    refused=cannot_open)
meios_cmake_case(cmake_install_exports_sdf
    FIXTURE subproject
    DRIVER  meios_subproject_case.cmake
    EXTRA   ${_sdf_export_build}
    BUILD_TARGET meios_core
    INSTALL ON
    TIMEOUT 1800
    REQUIRE_INSTALLED ${_sdf_export_headers}
    REQUIRE_CONTAINS "${_sdf_export_targets},${_sdf_export_interface}"
    REQUIRE_PREFIX_LACKS "${_sdf_export_targets},meios-core/src"
    CONSUMER module
    CONSUMER_EXTRA -DFX_FIND_PACKAGE=ON -DFX_NAME=demo
                   -DFX_SOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/origin/clean
                   -DFX_COMPONENTS=sdf -DFX_LINK_COMPONENT=sdf
                   -DFX_LINK_SOURCE=sdf_component_consumer.cpp
    CONSUMER_BUILD ON
    MATCHES "${_sdf_export_found}")
