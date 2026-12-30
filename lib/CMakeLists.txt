include(GNUInstallDirs)

# Acquisition first, and the module pattern after it: a fetched dependency that declines to install
# turns the install off, and the module helper reads that decision as it registers each target.
include(${CMAKE_CURRENT_LIST_DIR}/dependencies.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/modules.cmake)

# core: the compiled engine. pugixml is linked PRIVATE and is reachable only from
# lib/meios-core/src, so it never appears in meios::core's public requirements.
# Every module's compiled body lands under meios-core/src, so the source list is a
# recursive glob: a new .cpp joins the archive with no CMake edit.
file(GLOB_RECURSE meios_core_sources CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/meios-core/src/*.cpp)
meios_add_module(core
    TYPE STATIC
    EXPORT_NAME core
    ALIASES meios::core
    SOURCES ${meios_core_sources}
    LINK_PRIVATE pugixml::pugixml)
set_target_properties(meios_core PROPERTIES VERSION ${PROJECT_VERSION})

configure_file(
    ${PROJECT_SOURCE_DIR}/cmake/version.h.in
    ${CMAKE_CURRENT_BINARY_DIR}/meios-core/include/meios/version.h
    @ONLY)
target_include_directories(meios_core PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/meios-core/include>)
if(MEIOS_INSTALL)
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/meios-core/include/meios/version.h
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/meios)
endif()

# As a static archive, meios::core's PRIVATE pugixml survives in the exported
# interface as $<LINK_ONLY:pugixml::pugixml>, so the installed package config must
# resolve pugixml. Record that it must; the config template gates on this.
set(MEIOS_CORE_PUGIXML_INSTALLED TRUE PARENT_SCOPE)

meios_add_module(model TYPE INTERFACE ALIASES meios::model)
meios_add_module(completion TYPE INTERFACE ALIASES meios::completion
    LINK_PUBLIC meios::core meios::model)

# The header modules re-export the diagnostic seam, which lives only in the
# header-only meios::model; PUBLIC-linking it is a header-visibility edge that adds
# no compiled-archive dependency, so the single pugixml PRIVATE edge is preserved.
meios_add_module(xacro TYPE INTERFACE ALIASES meios::xacro LINK_PUBLIC meios::core meios::model)
meios_add_module(io TYPE INTERFACE ALIASES meios::io LINK_PUBLIC meios::core meios::model)
meios_add_module(urdf TYPE INTERFACE ALIASES meios::urdf
    LINK_PUBLIC meios::core meios::model meios::io meios::xacro)
meios_add_module(sdf TYPE INTERFACE ALIASES meios::sdf
    LINK_PUBLIC meios::core meios::model meios::io)
meios_add_module(bundle TYPE INTERFACE ALIASES meios::bundle
    LINK_PUBLIC meios::core meios::model meios::io)

# The INTERFACE modules PUBLIC-link core, so their include roots do not flow back
# to the core archive; compiled bodies under meios-core/src reach the module and
# diagnostic headers only through these PRIVATE roots (header visibility, no link).
# meios-yaml is here for the same reason and on the same terms as the rest: a core body that
# includes the load options header reads the factory's declaration through it. Header
# visibility only — no core translation unit constructs the options, so nothing in the archive
# references the factory and the core keeps a zero link edge to the module.
target_include_directories(meios_core PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/meios-xacro/include
    ${CMAKE_CURRENT_SOURCE_DIR}/meios-io/include
    ${CMAKE_CURRENT_SOURCE_DIR}/meios-sdf/include
    ${CMAKE_CURRENT_SOURCE_DIR}/meios-yaml/include
    ${CMAKE_CURRENT_SOURCE_DIR}/meios-model/include
    ${CMAKE_CURRENT_SOURCE_DIR}/meios-urdf/include
    ${CMAKE_CURRENT_SOURCE_DIR}/meios-bundle/include
    ${CMAKE_CURRENT_SOURCE_DIR}/meios-completion/include)

if(MEIOS_SCAN_OBJ_SUPPORT)
    meios_add_enrichment(scan-obj LINK_PUBLIC meios::bundle meios::io)
endif()
if(MEIOS_SCAN_STL_SUPPORT)
    meios_add_enrichment(scan-stl LINK_PUBLIC meios::bundle meios::io)
endif()
if(MEIOS_SCAN_COLLADA_SUPPORT)
    meios_add_enrichment(scan-collada
        LINK_PUBLIC meios::bundle meios::io
        LINK_PRIVATE pugixml::pugixml)
endif()
if(MEIOS_SCAN_GLTF_SUPPORT)
    meios_add_enrichment(scan-gltf
        LINK_PUBLIC meios::bundle meios::io
        LINK_PRIVATE nlohmann_json::nlohmann_json)
    if(TARGET meios_scan-gltf)
        set(MEIOS_SCAN_GLTF_INSTALLED TRUE PARENT_SCOPE)
    endif()
endif()
if(MEIOS_YAML_SUPPORT)
    meios_add_enrichment(yaml
        LINK_PUBLIC meios::xacro
        LINK_PRIVATE yaml-cpp::yaml-cpp)
    if(TARGET meios_yaml)
        set(MEIOS_YAML_INSTALLED TRUE PARENT_SCOPE)
    endif()
endif()
if(MEIOS_ROS_PACKAGE_SUPPORT)
    meios_add_enrichment(ros-package LINK_PUBLIC meios::io)
endif()
if(MEIOS_ARCHIVE_ZIP_SUPPORT)
    meios_add_enrichment(archive-zip
        LINK_PUBLIC meios::bundle meios::io
        LINK_PRIVATE miniz::miniz)
    if(TARGET meios_archive-zip)
        set(MEIOS_ARCHIVE_ZIP_INSTALLED TRUE PARENT_SCOPE)
    endif()
endif()
if(MEIOS_SOURCE_ZIP_SUPPORT)
    meios_add_enrichment(source-zip
        LINK_PUBLIC meios::io
        LINK_PRIVATE miniz::miniz)
    # It judges a package name by the core's own private rule, which is not installed API.
    if(TARGET meios_source-zip)
        target_include_directories(meios_source-zip PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/meios-core/src)
        set(MEIOS_SOURCE_ZIP_INSTALLED TRUE PARENT_SCOPE)
    endif()
endif()

# eval-python drives a found (never fetched) interpreter, searched for in dependencies.cmake; if
# Python3's embed component is absent the target is skipped rather than failing the configure.
if(MEIOS_EVAL_PYTHON_SUPPORT)
    if(Python3_FOUND)
        meios_add_enrichment(eval-python
            LINK_PUBLIC meios::xacro
            LINK_PRIVATE meios::io $<BUILD_INTERFACE:pybind11::embed> Python3::Python)
        # The evaluator words its refusals with the core's own private text helpers, which are not
        # installed API, so it reads them through the core's source root the way the CLI does.
        if(TARGET meios_eval-python)
            target_include_directories(meios_eval-python PRIVATE
                ${CMAKE_CURRENT_SOURCE_DIR}/meios-core/src)
            set(MEIOS_EVAL_PYTHON_INSTALLED TRUE PARENT_SCOPE)
            set(MEIOS_PYTHON_VERSION "${Python3_VERSION_MAJOR}.${Python3_VERSION_MINOR}"
                PARENT_SCOPE)
        endif()
    else()
        message(STATUS
            "meios: Python3 3.11 or later with Development.Embed not found; skipping meios::eval-python.")
    endif()
    # The enrichment helper also returns silently when the module's source glob comes
    # back empty, which a found interpreter says nothing about; a required build has to
    # check the target rather than the discovery result. This asks whether the target
    # exists, never whether it installs: the module is built and linkable in-tree
    # whether or not this tree installs anything, and those are two different absences.
    if(MEIOS_REQUIRE_EVAL_PYTHON AND NOT TARGET meios_eval-python)
        message(FATAL_ERROR
            "meios: MEIOS_REQUIRE_EVAL_PYTHON is ON but meios::eval-python did not materialize.")
    endif()
endif()

# Every consumer that can construct urdf_load_options already links meios::urdf, because the header
# declaring it and the module supplying it are the same one; carrying the edge here is what puts
# the auxiliary-format archive on that consumer's link line and its include root on the path,
# with no CMake change of the consumer's own. Unconditional linking would fail to generate when
# the option is off and the target does not exist.
if(TARGET meios_yaml)
    target_link_libraries(meios_urdf INTERFACE meios::yaml)
    set(MEIOS_HAS_YAML TRUE)
endif()

# The same fact, recorded for the consumer's preprocessor rather than its link line, and
# configured here rather than beside version.h because it is not known until the block above has
# run. A target_compile_definitions would not reach a consumer of the installed package.
configure_file(
    ${PROJECT_SOURCE_DIR}/cmake/config.h.in
    ${CMAKE_CURRENT_BINARY_DIR}/meios-core/include/meios/config.h
    @ONLY)
if(MEIOS_INSTALL)
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/meios-core/include/meios/config.h
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/meios)
endif()
