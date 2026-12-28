file(GLOB fuzz_sources CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*_fuzz.cpp)
if(NOT TARGET meios_source-zip)
    list(REMOVE_ITEM fuzz_sources ${CMAKE_CURRENT_SOURCE_DIR}/zip_source_fuzz.cpp)
endif()

foreach(source IN LISTS fuzz_sources)
    get_filename_component(stem ${source} NAME_WE)
    add_executable(${stem} ${source})
    target_link_options(${stem} PRIVATE -fsanitize=fuzzer,address)
    target_link_libraries(${stem}
        PRIVATE meios::core meios::xacro meios::io meios::model meios::urdf meios::sdf meios::bundle)
endforeach()

if(TARGET zip_source_fuzz)
    target_link_libraries(zip_source_fuzz PRIVATE meios::source-zip)
endif()
