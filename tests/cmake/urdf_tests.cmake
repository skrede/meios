# Work that grows with the square of the links takes longer than this.
set(urdf_topology_properties PROPERTIES TIMEOUT 120)

foreach(stem IN ITEMS urdf_walk urdf_material urdf_topology urdf_mesh urdf_strict)
    set(urdf_test_src ${CMAKE_CURRENT_SOURCE_DIR}/unit/${stem}_test.cpp)
    if(EXISTS ${urdf_test_src})
        add_executable(${stem}_test ${urdf_test_src})
        target_link_libraries(${stem}_test
            PRIVATE meios::core meios::model meios::io meios::xacro meios::urdf
                Catch2::Catch2WithMain)
        target_compile_definitions(${stem}_test PRIVATE
            MEIOS_URDF_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/urdf")
        meios_enable_coverage(${stem}_test)
        meios_warnings(${stem}_test)
        catch_discover_tests(${stem}_test TEST_PREFIX "${stem}." ${${stem}_properties})
    endif()
endforeach()

# This stem alone drives a record read off a document back out through the bundle writer.
if(TARGET urdf_walk_test)
    target_link_libraries(urdf_walk_test PRIVATE meios::bundle)
    target_sources(urdf_walk_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/unit/urdf_walk_version_test.cpp)
endif()

# One stem and one test prefix, compiled from several sources.
if(TARGET urdf_topology_test)
    target_sources(urdf_topology_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/unit/urdf_topology_forest_test.cpp)
    target_sources(urdf_topology_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/unit/urdf_topology_scale_test.cpp)
endif()
if(TARGET urdf_mesh_test)
    target_sources(urdf_mesh_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/unit/urdf_mesh_refusal_test.cpp)
endif()

# These stems carry TEST_PREFIX so ctest -R can select them by stem; the urdf stems above
# register their cases under prose names and predate that convention.
foreach(stem IN ITEMS urdf_vocabulary urdf_identity urdf_fields urdf_joint_rules urdf_axis
        urdf_inertia load_into urdf_forbidden_reference urdf_extension)
    set(prefixed_test_src ${CMAKE_CURRENT_SOURCE_DIR}/unit/${stem}_test.cpp)
    if(EXISTS ${prefixed_test_src})
        add_executable(${stem}_test ${prefixed_test_src})
        target_link_libraries(${stem}_test
            PRIVATE meios::core meios::model meios::io meios::xacro meios::urdf
                Catch2::Catch2WithMain)
        target_compile_definitions(${stem}_test PRIVATE
            MEIOS_URDF_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/urdf")
        meios_enable_coverage(${stem}_test)
        meios_warnings(${stem}_test)
        catch_discover_tests(${stem}_test TEST_PREFIX "${stem}.")
    endif()
endforeach()

if(TARGET urdf_fields_test)
    target_sources(urdf_fields_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/unit/urdf_unfilled_fields_test.cpp)
endif()
if(TARGET urdf_extension_test)
    target_sources(urdf_extension_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/unit/urdf_extension_owner_test.cpp)
    target_sources(urdf_extension_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/unit/urdf_extension_xacro_test.cpp)
    target_sources(urdf_extension_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/unit/urdf_extension_attribute_test.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/unit/urdf_extension_scope_test.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/unit/urdf_extension_ignored_test.cpp)
    target_link_libraries(urdf_extension_test PRIVATE meios::bundle)
endif()
if(TARGET load_into_test)
    target_sources(load_into_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/unit/load_into_stack_test.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/unit/load_into_undelivered_test.cpp)
endif()
# A ROS layer is a separate module, so the case pushing one is compiled only in a tree that builds it.
if(TARGET load_into_test AND TARGET meios_ros-package)
    target_link_libraries(load_into_test PRIVATE meios::ros-package)
    target_compile_definitions(load_into_test PRIVATE MEIOS_TEST_HAS_ROS_PACKAGE=1)
endif()

# The inertia predicate is a compiled core-private symbol reached through the module-private
# header, so this stem alone reaches into meios-core/src and links the XML library that
# header takes its node handles from.
if(TARGET urdf_inertia_test)
    target_include_directories(urdf_inertia_test PRIVATE
        ${meios_SOURCE_DIR}/lib/meios-core/src
        ${meios_SOURCE_DIR}/lib/meios-core/src/meios/urdf)
    target_link_libraries(urdf_inertia_test PRIVATE pugixml::pugixml)
endif()

# The profile stems are driven by a table of rules, whose documents lie in the fixture directory.
foreach(stem IN ITEMS urdf_profile profile_drift profile_permissive)
    set(profile_test_src ${CMAKE_CURRENT_SOURCE_DIR}/unit/${stem}_test.cpp)
    if(EXISTS ${profile_test_src})
        add_executable(${stem}_test ${profile_test_src})
        target_link_libraries(${stem}_test
            PRIVATE meios::core meios::model meios::io meios::xacro meios::urdf
                Catch2::Catch2WithMain)
        target_compile_definitions(${stem}_test PRIVATE
            MEIOS_URDF_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/urdf"
            MEIOS_PROFILE_CASES="${CMAKE_CURRENT_SOURCE_DIR}/golden/urdf/profile.cases")
        meios_enable_coverage(${stem}_test)
        meios_warnings(${stem}_test)
        # Catch2 registers a case under its prose name, so the stem is only selectable
        # by regex once it prefixes them.
        catch_discover_tests(${stem}_test TEST_PREFIX "${stem}.")
    endif()
endforeach()

# This stem alone reads the published page; the runner opens the rule table only.
if(TARGET profile_drift_test)
    target_compile_definitions(profile_drift_test PRIVATE
        MEIOS_PROFILE_PAGE="${meios_SOURCE_DIR}/docs/urdf-profile.md")
endif()

# The uri stems are driven by tests/golden/urdf/uri.cases, so they take the same pair of
# directories the profile stems take.
foreach(stem IN ITEMS uri_cases uri_drift)
    set(uri_test_src ${CMAKE_CURRENT_SOURCE_DIR}/unit/${stem}_test.cpp)
    if(EXISTS ${uri_test_src})
        add_executable(${stem}_test ${uri_test_src})
        target_link_libraries(${stem}_test
            PRIVATE meios::core meios::model meios::io meios::xacro meios::urdf
                Catch2::Catch2WithMain)
        target_compile_definitions(${stem}_test PRIVATE
            MEIOS_URDF_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/urdf"
            MEIOS_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/golden")
        meios_enable_coverage(${stem}_test)
        meios_warnings(${stem}_test)
        catch_discover_tests(${stem}_test TEST_PREFIX "${stem}.")
    endif()
endforeach()

# This stem alone reads the published uri document, exactly as the profile drift stem reads
# the profile one.
if(TARGET uri_drift_test)
    target_compile_definitions(uri_drift_test PRIVATE
        MEIOS_DOCS_DIR="${meios_SOURCE_DIR}/docs")
endif()

# The uri classifier is a compiled core-private symbol reached through a module-private
# header, so this stem alone reaches into meios-core/src.
if(TARGET uri_cases_test)
    target_include_directories(uri_cases_test PRIVATE
        ${meios_SOURCE_DIR}/lib/meios-core/src)
endif()

if(TARGET uri_cases_test)
    target_sources(uri_cases_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/unit/uri_cases_classify_test.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/unit/uri_cases_containment_test.cpp)
endif()

# The frame reference is data a consumer diffs against rather than a fixture the library
# reads, so this stem needs the golden directory and links no meios target at all.
set(frames_test_src ${CMAKE_CURRENT_SOURCE_DIR}/unit/urdf_frames_test.cpp)
if(EXISTS ${frames_test_src})
    add_executable(urdf_frames_test ${frames_test_src})
    target_link_libraries(urdf_frames_test PRIVATE Catch2::Catch2WithMain)
    target_compile_definitions(urdf_frames_test PRIVATE
        MEIOS_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/golden")
    meios_enable_coverage(urdf_frames_test)
    meios_warnings(urdf_frames_test)
    catch_discover_tests(urdf_frames_test TEST_PREFIX "urdf_frames.")
endif()
