# The CLI stems reach the tool surface only through the meios_cli support lib,
# which carries CLI11 PRIVATE. The TARGET guard keeps a MEIOS_BUILD_TOOLS=OFF
# configure green even once these sources land.
if(TARGET meios_cli)
    foreach(stem IN ITEMS cli_verbs cli_arguments cli_info cli_package_path cli_validate cli_tree cli_complete cli_table_drift
            cli_eval_backend cli_exit_rule cli_golden cli_sdf cli_output_text cmake_eval_vocabulary)
        set(cli_test_src ${CMAKE_CURRENT_SOURCE_DIR}/unit/${stem}_test.cpp)
        if(EXISTS ${cli_test_src})
            add_executable(${stem}_test ${cli_test_src})
            target_link_libraries(${stem}_test
                PRIVATE meios_cli meios::urdf meios::bundle meios::completion
                    Catch2::Catch2WithMain)
            target_compile_definitions(${stem}_test PRIVATE
                MEIOS_URDF_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/urdf"
                MEIOS_SDF_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/sdf"
                MEIOS_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/golden")
            meios_enable_coverage(${stem}_test)
            meios_warnings(${stem}_test)
            catch_discover_tests(${stem}_test)
        endif()
    endforeach()

    if(TARGET cli_verbs_test)
        target_sources(cli_verbs_test PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/unit/cli_verbs_closure_test.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/unit/cli_verbs_describe_test.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/unit/cli_verbs_resolve_test.cpp)
    endif()

    if(TARGET cli_exit_rule_test)
        target_sources(cli_exit_rule_test PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/unit/cli_exit_frontend_test.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/unit/cli_exit_emit_test.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/unit/cli_exit_report_test.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/unit/cli_exit_write_test.cpp)
    endif()

    if(TARGET cli_sdf_test)
        target_sources(cli_sdf_test PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/unit/cli_sdf_deps_test.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/unit/cli_sdf_info_test.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/unit/cli_sdf_loop_test.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/unit/cli_sdf_refusal_test.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/unit/cli_sdf_validate_test.cpp)
    endif()

    if(TARGET cli_tree_test)
        target_sources(cli_tree_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/unit/cli_tree_depth_test.cpp)
    endif()

    if(TARGET cli_package_path_test)
        target_sources(cli_package_path_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/unit/cli_package_path_mesh_test.cpp)
    endif()

    # This stem alone reads the installed CMake modules and drives the built binary; the
    # other CLI stems have no use for either and would gain a coupling to a directory they
    # never open.
    if(TARGET cmake_eval_vocabulary_test)
        target_compile_definitions(cmake_eval_vocabulary_test PRIVATE
            MEIOS_CMAKE_MODULE_DIR="${meios_SOURCE_DIR}/cmake")
        if(TARGET meios)
            target_compile_definitions(cmake_eval_vocabulary_test PRIVATE
                MEIOS_CLI_BINARY="$<TARGET_FILE:meios>")
        endif()
    endif()
endif()
