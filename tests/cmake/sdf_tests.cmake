foreach(stem IN ITEMS sdf_table sdf_gate sdf_display sdf_hygiene sdf_vocabulary sdf_defaults sdf_namespace sdf_refusal sdf_repeat
        sdf_name sdf_plugin sdf_sensor sdf_extension sdf_anchor sdf_link sdf_value sdf_pose sdf_shape sdf_geometry sdf_mesh sdf_mesh_layer
        sdf_surface sdf_material sdf_claims)
    add_executable(${stem}_test ${CMAKE_CURRENT_SOURCE_DIR}/unit/${stem}_test.cpp)
    target_link_libraries(${stem}_test
        PRIVATE meios::core meios::model meios::io meios::sdf Catch2::Catch2WithMain)
    meios_enable_coverage(${stem}_test)
    meios_warnings(${stem}_test)
    catch_discover_tests(${stem}_test TEST_PREFIX "${stem}.")
endforeach()

# The table is a compiled core-private symbol reached through a module-private header.
target_include_directories(sdf_table_test PRIVATE ${meios_SOURCE_DIR}/lib/meios-core/src)

# Their fixtures are shared with the xacro and URDF tests and include their headers.
foreach(stem IN ITEMS sdf_display sdf_claims)
    target_link_libraries(${stem}_test PRIVATE meios::xacro meios::urdf)
endforeach()

# Hold both readers to one judgment of a prefixed name, and to one of a mesh reference.
foreach(stem IN ITEMS sdf_namespace sdf_mesh sdf_mesh_layer)
    target_link_libraries(${stem}_test PRIVATE meios::xacro meios::urdf)
endforeach()
