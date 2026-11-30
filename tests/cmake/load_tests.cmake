foreach(stem IN ITEMS load_error silent_default overload_resolution load_failure_propagation
        load_policy_refusal load_report load_arg_domain xacro_include_served load_include_options
        load_linked_install load_package_link load_layer_package load_linked_mesh load_linked_root load_beside_root load_parent_element load_package_anchor
        load_find_spelling load_served_layer load_package_name load_relative_root_reads)
    set(load_test_src ${CMAKE_CURRENT_SOURCE_DIR}/unit/${stem}_test.cpp)
    if(EXISTS ${load_test_src})
        add_executable(${stem}_test ${load_test_src})
        target_link_libraries(${stem}_test
            PRIVATE meios::core meios::model meios::io meios::xacro meios::urdf
                Catch2::Catch2WithMain)
        target_compile_definitions(${stem}_test PRIVATE
            MEIOS_URDF_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/urdf")
        if(stem STREQUAL "load_arg_domain" OR stem STREQUAL "load_include_options")
            target_compile_definitions(${stem}_test PRIVATE
                MEIOS_XACRO_PROBE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/xacro/probes")
        endif()
        if(stem STREQUAL "load_linked_root")
            target_link_libraries(${stem}_test PRIVATE meios::bundle)
        endif()
        meios_enable_coverage(${stem}_test)
        meios_warnings(${stem}_test)
        catch_discover_tests(${stem}_test TEST_PREFIX "${stem}.")
    endif()
endforeach()

# One stem and one test prefix, compiled from two sources.
if(TARGET load_include_options_test)
    target_sources(load_include_options_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/unit/load_include_options_links_test.cpp)
endif()
if(TARGET load_beside_root_test)
    target_sources(load_beside_root_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/unit/load_beside_root_include_test.cpp)
    target_sources(load_beside_root_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/unit/load_beside_root_linked_test.cpp)
endif()
if(TARGET load_package_link_test)
    target_sources(load_package_link_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/unit/load_package_link_uri_test.cpp)
    target_sources(load_package_link_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/unit/load_package_link_layers_test.cpp)
    target_sources(load_package_link_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/unit/load_package_link_find_test.cpp)
endif()
if(TARGET load_parent_element_test)
    target_sources(load_parent_element_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/unit/load_parent_element_package_test.cpp)
endif()
if(TARGET load_served_layer_test)
    target_sources(load_served_layer_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/unit/load_served_layer_miss_test.cpp)
    target_sources(load_served_layer_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/unit/load_served_layer_overlay_test.cpp)
endif()
if(TARGET silent_default_test)
    target_sources(silent_default_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/unit/silent_default_relative_test.cpp)
endif()

foreach(stem IN ITEMS bundle_writer bundle_writer_pkg bundle_scanner bundle_checked_assets bundle_closure)
    set(bundle_test_src ${CMAKE_CURRENT_SOURCE_DIR}/unit/${stem}_test.cpp)
    if(EXISTS ${bundle_test_src})
        add_executable(${stem}_test ${bundle_test_src})
        target_link_libraries(${stem}_test
            PRIVATE meios::core meios::model meios::io meios::urdf meios::bundle
                Catch2::Catch2WithMain)
        target_compile_definitions(${stem}_test PRIVATE
            MEIOS_URDF_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/urdf")
        meios_enable_coverage(${stem}_test)
        meios_warnings(${stem}_test)
        catch_discover_tests(${stem}_test TEST_PREFIX "${stem}.")
    endif()
endforeach()
if(TARGET bundle_writer_test)
    target_sources(bundle_writer_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/unit/bundle_writer_escape_test.cpp)
endif()
if(TARGET bundle_writer_pkg_test)
    target_sources(bundle_writer_pkg_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/unit/bundle_writer_pkg_robot_test.cpp)
endif()
if(TARGET bundle_scanner_test)
    target_sources(bundle_scanner_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/unit/bundle_scanner_closure_test.cpp)
endif()

foreach(stem IN ITEMS urdf_load_sources)
    set(load_sources_src ${CMAKE_CURRENT_SOURCE_DIR}/integration/${stem}_test.cpp)
    if(EXISTS ${load_sources_src})
        add_executable(${stem}_test ${load_sources_src})
        target_link_libraries(${stem}_test
            PRIVATE meios::core meios::model meios::io meios::xacro meios::urdf
                Catch2::Catch2WithMain)
        target_compile_definitions(${stem}_test PRIVATE
            MEIOS_URDF_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/urdf")
        meios_enable_coverage(${stem}_test)
        meios_warnings(${stem}_test)
        catch_discover_tests(${stem}_test)
    endif()
endforeach()
