if(NOT WIN32)
    set(alias_temp_target ${CMAKE_CURRENT_BINARY_DIR}/temp-alias/real)
    set(alias_temp_link ${CMAKE_CURRENT_BINARY_DIR}/temp-alias/link)
    file(MAKE_DIRECTORY ${alias_temp_target})
    file(REMOVE ${alias_temp_link})
    file(CREATE_LINK ${alias_temp_target} ${alias_temp_link} SYMBOLIC RESULT alias_temp_result)
    if(alias_temp_result STREQUAL "0")
        # The link-following stems run again under a temporary directory spelled through a link, as /var is on macOS;
        # the spec differs from the first discovery's because Catch names a discovery's files by its spec.
        foreach(stem IN ITEMS load_layer_package load_include_options load_link_policy load_package_link
                xacro_include_landing xacro_include_find_landing ros_package_link yaml_resource)
            if(TARGET ${stem}_test)
                catch_discover_tests(${stem}_test TEST_PREFIX "${stem}_aliased." TEST_SPEC "*"
                    PROPERTIES ENVIRONMENT "TMPDIR=${alias_temp_link}")
            endif()
        endforeach()
    endif()
endif()
