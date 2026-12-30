if(MEIOS_BUILD_PROPERTY_TESTS)
    set(xacro_eval_prop_src ${CMAKE_CURRENT_SOURCE_DIR}/property/xacro_eval_prop.cpp)
    if(EXISTS ${xacro_eval_prop_src})
        add_executable(xacro_eval_prop ${xacro_eval_prop_src})
        target_link_libraries(xacro_eval_prop
            PRIVATE meios::core meios::model meios::xacro
                rapidcheck rapidcheck_catch Catch2::Catch2WithMain)
        meios_enable_coverage(xacro_eval_prop)
        meios_warnings(xacro_eval_prop)
        catch_discover_tests(xacro_eval_prop)
    endif()

    set(wide_integer_prop_src ${CMAKE_CURRENT_SOURCE_DIR}/property/wide_integer_prop.cpp)
    if(EXISTS ${wide_integer_prop_src})
        add_executable(wide_integer_prop ${wide_integer_prop_src})
        target_link_libraries(wide_integer_prop
            PRIVATE meios::core meios::model meios::xacro
                rapidcheck rapidcheck_catch Catch2::Catch2WithMain)
        meios_enable_coverage(wide_integer_prop)
        meios_warnings(wide_integer_prop)
        catch_discover_tests(wide_integer_prop TEST_PREFIX "wide_integer_prop.")
    endif()

    set(xacro_policy_prop_src ${CMAKE_CURRENT_SOURCE_DIR}/property/xacro_policy_prop.cpp)
    if(EXISTS ${xacro_policy_prop_src})
        add_executable(xacro_policy_prop ${xacro_policy_prop_src})
        target_link_libraries(xacro_policy_prop
            PRIVATE meios::core meios::model meios::io meios::xacro
                rapidcheck rapidcheck_catch Catch2::Catch2WithMain)
        meios_enable_coverage(xacro_policy_prop)
        meios_warnings(xacro_policy_prop)
        catch_discover_tests(xacro_policy_prop TEST_PREFIX "xacro_policy_prop.")
    endif()

    set(entry_name_prop_src ${CMAKE_CURRENT_SOURCE_DIR}/property/entry_name_prop.cpp)
    if(EXISTS ${entry_name_prop_src})
        add_executable(entry_name_prop ${entry_name_prop_src})
        target_link_libraries(entry_name_prop
            PRIVATE meios::core meios::model meios::io
                rapidcheck rapidcheck_catch Catch2::Catch2WithMain)
        meios_enable_coverage(entry_name_prop)
        meios_warnings(entry_name_prop)
        catch_discover_tests(entry_name_prop TEST_PREFIX "entry_name.property.")
    endif()

    set(native_form_prop_src ${CMAKE_CURRENT_SOURCE_DIR}/property/native_form_prop.cpp)
    if(EXISTS ${native_form_prop_src})
        add_executable(native_form_prop ${native_form_prop_src})
        target_sources(native_form_prop PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/property/native_split_prop.cpp)
        target_sources(native_form_prop PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/property/native_format_prop.cpp)
        target_sources(native_form_prop PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/property/native_slice_prop.cpp)
        target_link_libraries(native_form_prop
            PRIVATE meios::core meios::model meios::xacro
                rapidcheck rapidcheck_catch Catch2::Catch2WithMain)
        meios_enable_coverage(native_form_prop)
        meios_warnings(native_form_prop)
        catch_discover_tests(native_form_prop)
    endif()

    set(urdf_prop_src ${CMAKE_CURRENT_SOURCE_DIR}/property/urdf_prop.cpp)
    if(EXISTS ${urdf_prop_src})
        add_executable(urdf_prop ${urdf_prop_src})
        target_link_libraries(urdf_prop
            PRIVATE meios::core meios::model meios::io meios::xacro meios::urdf
                rapidcheck rapidcheck_catch Catch2::Catch2WithMain)
        meios_enable_coverage(urdf_prop)
        meios_warnings(urdf_prop)
        catch_discover_tests(urdf_prop)
    endif()

    set(urdf_roundtrip_src ${CMAKE_CURRENT_SOURCE_DIR}/property/urdf_roundtrip_prop.cpp)
    if(EXISTS ${urdf_roundtrip_src})
        add_executable(urdf_roundtrip ${urdf_roundtrip_src})
        target_link_libraries(urdf_roundtrip
            PRIVATE meios::core meios::model meios::io meios::xacro meios::urdf
                meios::bundle rapidcheck rapidcheck_catch Catch2::Catch2WithMain)
        meios_enable_coverage(urdf_roundtrip)
        meios_warnings(urdf_roundtrip)
        catch_discover_tests(urdf_roundtrip)
    endif()

    set(topology_prop_src ${CMAKE_CURRENT_SOURCE_DIR}/property/topology_prop.cpp)
    if(EXISTS ${topology_prop_src})
        add_executable(topology_prop ${topology_prop_src})
        target_link_libraries(topology_prop
            PRIVATE meios::core meios::model
                rapidcheck rapidcheck_catch Catch2::Catch2WithMain)
        meios_enable_coverage(topology_prop)
        meios_warnings(topology_prop)
        catch_discover_tests(topology_prop TEST_PREFIX "topology_prop.")
    endif()

    set(xml_namespace_prop_src ${CMAKE_CURRENT_SOURCE_DIR}/property/xml_namespace_prop.cpp)
    if(EXISTS ${xml_namespace_prop_src})
        add_executable(xml_namespace_prop ${xml_namespace_prop_src})
        target_sources(xml_namespace_prop PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/property/xml_namespace_content_prop.cpp)
        target_sources(xml_namespace_prop PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/property/xml_namespace_render_prop.cpp)
        target_link_libraries(xml_namespace_prop
            PRIVATE meios::core meios::model meios::io meios::xacro meios::urdf
                rapidcheck rapidcheck_catch Catch2::Catch2WithMain)
        meios_enable_coverage(xml_namespace_prop)
        meios_warnings(xml_namespace_prop)
        catch_discover_tests(xml_namespace_prop TEST_PREFIX "xml_namespace_prop.")
    endif()

    set(sdf_rigid_pose_prop_src ${CMAKE_CURRENT_SOURCE_DIR}/property/sdf_rigid_pose_prop.cpp)
    if(EXISTS ${sdf_rigid_pose_prop_src})
        add_executable(sdf_rigid_pose_prop ${sdf_rigid_pose_prop_src})
        target_include_directories(sdf_rigid_pose_prop PRIVATE ${meios_SOURCE_DIR}/lib/meios-core/src)
        target_link_libraries(sdf_rigid_pose_prop
            PRIVATE meios::core meios::model meios::sdf
                rapidcheck rapidcheck_catch Catch2::Catch2WithMain)
        meios_enable_coverage(sdf_rigid_pose_prop)
        meios_warnings(sdf_rigid_pose_prop)
        catch_discover_tests(sdf_rigid_pose_prop TEST_PREFIX "sdf_rigid_pose_prop.")
    endif()

    set(sdf_frame_prop_src ${CMAKE_CURRENT_SOURCE_DIR}/property/sdf_frame_prop.cpp)
    if(EXISTS ${sdf_frame_prop_src})
        add_executable(sdf_frame_prop ${sdf_frame_prop_src})
        target_link_libraries(sdf_frame_prop
            PRIVATE meios::core meios::model meios::io meios::sdf
                rapidcheck rapidcheck_catch Catch2::Catch2WithMain)
        meios_enable_coverage(sdf_frame_prop)
        meios_warnings(sdf_frame_prop)
        catch_discover_tests(sdf_frame_prop TEST_PREFIX "sdf_frame_prop.")
    endif()

    set(sdf_loop_prop_src ${CMAKE_CURRENT_SOURCE_DIR}/property/sdf_loop_prop.cpp)
    if(EXISTS ${sdf_loop_prop_src})
        add_executable(sdf_loop_prop ${sdf_loop_prop_src})
        target_sources(sdf_loop_prop PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/property/sdf_loop_cut_prop.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/property/sdf_loop_use_prop.cpp)
        target_compile_definitions(sdf_loop_prop PRIVATE MEIOS_SDF_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/sdf")
        target_link_libraries(sdf_loop_prop
            PRIVATE meios::core meios::model meios::io meios::sdf
                rapidcheck rapidcheck_catch Catch2::Catch2WithMain)
        meios_enable_coverage(sdf_loop_prop)
        meios_warnings(sdf_loop_prop)
        catch_discover_tests(sdf_loop_prop TEST_PREFIX "sdf_loop_prop.")
    endif()
endif()
