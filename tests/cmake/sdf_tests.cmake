# Work that grows with the square of a chain of frames or of joints takes longer than this.
set(sdf_frame_chain_properties PROPERTIES TIMEOUT 120)
set(sdf_joint_graph_properties PROPERTIES TIMEOUT 120)
set(sdf_loop_properties PROPERTIES TIMEOUT 120)
set(sdf_loop_mark_properties PROPERTIES TIMEOUT 120)
set(sdf_load_properties PROPERTIES TIMEOUT 120)

foreach(stem IN ITEMS sdf_table sdf_gate sdf_display sdf_hygiene sdf_vocabulary sdf_defaults sdf_namespace sdf_refusal sdf_repeat
        sdf_name sdf_plugin sdf_sensor sdf_extension sdf_anchor sdf_link sdf_value sdf_pieces sdf_instruction sdf_pose sdf_origin sdf_rigid_pose sdf_frame_record sdf_floating_root sdf_floating_root_sink
        sdf_relative_pose sdf_frame sdf_frame_fault sdf_frame_chain sdf_joint sdf_joint_content sdf_joint_graph sdf_axis sdf_limit sdf_dynamics sdf_mimic sdf_mimic_fault sdf_re_express sdf_world sdf_shape sdf_geometry sdf_mesh sdf_mesh_layer sdf_surface sdf_material sdf_claims sdf_profile
        sdf_load sdf_load_refusal sdf_load_into sdf_load_served sdf_bb8 sdf_four_bar sdf_loop sdf_loop_mark sdf_loop_sink load_encoding)
    add_executable(${stem}_test ${CMAKE_CURRENT_SOURCE_DIR}/unit/${stem}_test.cpp)
    target_link_libraries(${stem}_test
        PRIVATE meios::core meios::model meios::io meios::sdf Catch2::Catch2WithMain)
    meios_enable_coverage(${stem}_test)
    meios_warnings(${stem}_test)
    catch_discover_tests(${stem}_test TEST_PREFIX "${stem}." ${${stem}_properties})
endforeach()

# The table and the pose math are compiled core-private symbols reached through module-private headers.
foreach(stem IN ITEMS sdf_table sdf_instruction sdf_rigid_pose sdf_joint_content)
    target_include_directories(${stem}_test PRIVATE ${meios_SOURCE_DIR}/lib/meios-core/src)
endforeach()

target_compile_definitions(sdf_rigid_pose_test PRIVATE MEIOS_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/golden")

# Their fixtures are shared with the xacro and URDF tests and include their headers.
foreach(stem IN ITEMS sdf_display sdf_claims sdf_load_into)
    target_link_libraries(${stem}_test PRIVATE meios::xacro meios::urdf)
endforeach()

# Hold both readers to one judgment of a prefixed name, of a mesh reference, and of a document that cannot be read.
foreach(stem IN ITEMS sdf_namespace sdf_mesh sdf_mesh_layer sdf_load sdf_load_refusal sdf_load_served sdf_bb8 load_encoding)
    target_link_libraries(${stem}_test PRIVATE meios::xacro meios::urdf)
endforeach()

target_link_libraries(sdf_loop_sink_test PRIVATE meios::xacro meios::urdf meios::bundle)

set(sdf_profile_cases "${CMAKE_CURRENT_SOURCE_DIR}/golden/sdf/profile.cases")
foreach(stem IN ITEMS sdf_profile sdf_instruction sdf_load sdf_bb8 sdf_four_bar sdf_loop_mark sdf_loop_sink)
    target_compile_definitions(${stem}_test PRIVATE
        MEIOS_PROFILE_CASES="${sdf_profile_cases}"
        MEIOS_SDF_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/sdf")
endforeach()

# One source holds each format's page to its own table.
add_executable(sdf_profile_drift_test ${CMAKE_CURRENT_SOURCE_DIR}/unit/profile_drift_test.cpp)
target_link_libraries(sdf_profile_drift_test PRIVATE meios::model Catch2::Catch2WithMain)
target_compile_definitions(sdf_profile_drift_test PRIVATE
    MEIOS_PROFILE_CASES="${sdf_profile_cases}"
    MEIOS_PROFILE_PAGE="${meios_SOURCE_DIR}/docs/sdf-profile.md")
meios_enable_coverage(sdf_profile_drift_test)
meios_warnings(sdf_profile_drift_test)
catch_discover_tests(sdf_profile_drift_test TEST_PREFIX "sdf_profile_drift.")

# Prints the records of one document for the comparison with libsdformat, which no test starts.
add_executable(sdf_record_dump ${CMAKE_CURRENT_SOURCE_DIR}/tools/sdf_oracle/record_dump.cpp)
target_link_libraries(sdf_record_dump PRIVATE meios::sdf)
meios_warnings(sdf_record_dump)
