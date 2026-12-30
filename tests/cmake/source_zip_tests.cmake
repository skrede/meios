# The archives are written with miniz itself, so a stem links it beside the source it tests.
if(TARGET meios_source-zip)
    set(zip_source_aspects load exact lifetime stack damage lenient lenient_load lenient_report glob hostile accepted
                           folding limits folders bytes layout manifest tree xacro display display_records display_success
                           display_direct display_remembered flatten flatten_extension flatten_relative equivalence
                           refused_package unread bundle_steps display_unopened overlap sdf)
    if(TARGET meios_archive-zip)
        list(APPEND zip_source_aspects bundle)
    endif()
    foreach(aspect IN LISTS zip_source_aspects)
        set(zip_source_src ${CMAKE_CURRENT_SOURCE_DIR}/unit/zip_source_${aspect}_test.cpp)
        if(EXISTS ${zip_source_src})
            add_executable(zip_source_${aspect}_test ${zip_source_src})
            target_link_libraries(zip_source_${aspect}_test
                PRIVATE meios::core meios::model meios::io meios::xacro meios::urdf meios::bundle meios::source-zip
                    miniz::miniz Catch2::Catch2WithMain)
            target_compile_definitions(zip_source_${aspect}_test PRIVATE
                MEIOS_ZIP_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/zip")
            if(TARGET meios_archive-zip)
                target_link_libraries(zip_source_${aspect}_test PRIVATE meios::archive-zip)
                target_compile_definitions(zip_source_${aspect}_test PRIVATE MEIOS_TEST_ARCHIVE_ZIP)
            endif()
            meios_enable_coverage(zip_source_${aspect}_test)
            meios_warnings(zip_source_${aspect}_test)
            if(aspect STREQUAL "unread")
                target_include_directories(zip_source_unread_test PRIVATE ${meios_SOURCE_DIR}/lib/meios-source-zip/src)
            elseif(aspect STREQUAL "sdf")
                target_link_libraries(zip_source_sdf_test PRIVATE meios::sdf)
                target_compile_definitions(zip_source_sdf_test PRIVATE
                    MEIOS_SDF_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/sdf")
            endif()
            catch_discover_tests(zip_source_${aspect}_test TEST_PREFIX "zip_source.${aspect}.")
        endif()
    endforeach()
endif()
