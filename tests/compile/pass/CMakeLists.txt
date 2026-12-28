file(GLOB compile_pass_sources CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp)

# Unlike the negative assertions next door these belong in ALL: a claim that the public
# headers still admit a shape is only worth making if breaking it turns the build red.
# The ctest entry exists so the same claim is selectable by regex alongside them.
foreach(source IN LISTS compile_pass_sources)
    get_filename_component(stem ${source} NAME_WE)
    add_library(${stem} OBJECT ${source})
    target_link_libraries(${stem} PRIVATE
        meios::core meios::model meios::xacro meios::io meios::urdf meios::sdf)
    meios_warnings(${stem})
    # The top of the build tree is the only directory holding a generated build system; the
    # target and configuration arguments are what narrow the build down to this one probe.
    add_test(NAME compile_pass_${stem}
        COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR}
            --target ${stem} --config $<CONFIG>)
    # Every probe drives the one build tree, and two builds running in it at once corrupt its
    # dependency log, so a parallel ctest run must take them one at a time.
    set_tests_properties(compile_pass_${stem} PROPERTIES RESOURCE_LOCK meios_build_tree)
endforeach()

# The name collision this stem pins is with the core-private reader declarations, so it has to
# see lib/meios-core/src.
if(TARGET bundle_reader_call_is_qualified)
    target_link_libraries(bundle_reader_call_is_qualified PRIVATE meios::bundle)
    target_include_directories(bundle_reader_call_is_qualified PRIVATE
        ${meios_SOURCE_DIR}/lib/meios-core/src)
endif()

# The writer status pins need the bundle headers, which meios::urdf does not carry.
if(TARGET vocabulary_ordinals)
    target_link_libraries(vocabulary_ordinals PRIVATE meios::bundle)
endif()

# The control for the deleted-rvalue assertion next door compiles the same core-private header, so
# it needs the same reach; that it is built in ALL is what makes the negative case's failure
# attributable to the deletion rather than to a missing header.
if(TARGET eval_session_named_limits)
    target_include_directories(eval_session_named_limits PRIVATE
        ${meios_SOURCE_DIR}/lib/meios-core/src)
endif()

# The project turns this warning off for its own designated-initializer idiom, but a consumer including meios
# non-SYSTEM has it on, so the public headers added since are held to it here.
if(TARGET new_headers_strict)
    target_compile_options(new_headers_strict PRIVATE $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wmissing-field-initializers>)
endif()

# A ROS layer is a separate module, so the control holds one only in a tree that builds it.
if(TARGET load_into_named_stack AND TARGET meios_ros-package)
    target_link_libraries(load_into_named_stack PRIVATE meios::ros-package)
    target_compile_definitions(load_into_named_stack PRIVATE MEIOS_TEST_HAS_ROS_PACKAGE=1)
endif()
