# The read-back refuses only on a broken install, so CI never sees most of its refusals taken. Each
# is driven here over a scratch prefix and tree spoiled in that one way; the clean pair is the
# control. The read-back's Windows legs read PE images and are not reproduced here.
find_program(MEIOS_BASH_EXECUTABLE bash)
if(MEIOS_BASH_EXECUTABLE AND NOT WIN32)
    foreach(read_back_case IN ITEMS clean header_names_dependency header_names_namespace
                                    headers_unsearchable headers_missing tree_missing probe_missing
                                    probe_not_an_object core_missing core_references_dependency)
        add_test(NAME read_back_control.${read_back_case}
            COMMAND ${MEIOS_BASH_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/scripts/read_back_controls.sh
                ${meios_SOURCE_DIR}/.github/scripts/read_back_consumer.sh ${read_back_case})
        set_tests_properties(read_back_control.${read_back_case} PROPERTIES
            PASS_REGULAR_EXPRESSION "PASS: ${read_back_case}"
            SKIP_REGULAR_EXPRESSION "SKIP: "
            FAIL_REGULAR_EXPRESSION "FAIL: ")
    endforeach()
endif()

# A corpus record is five fields whatever its call passes, or every record after it shifts.
add_test(NAME cmake_corpus_document_fields
    COMMAND ${CMAKE_COMMAND} -DMEIOS_CMAKE_DIR=${meios_SOURCE_DIR}/cmake -P ${CMAKE_CURRENT_LIST_DIR}/corpus_document_fields_case.cmake)
set_tests_properties(cmake_corpus_document_fields PROPERTIES PASS_REGULAR_EXPRESSION "MEIOS_CORPUS_DOCUMENT_FIELDS_PASSED")

# A Windows checkout cannot create a path with a name Windows reserves, so every host checks for one.
find_package(Git QUIET)
add_test(NAME tracked_paths_reserved_names
    COMMAND ${CMAKE_COMMAND} -DMEIOS_SOURCE_DIR=${meios_SOURCE_DIR} -DGIT_EXECUTABLE=${GIT_EXECUTABLE}
        -P ${CMAKE_CURRENT_LIST_DIR}/reserved_names_case.cmake)
set_tests_properties(tracked_paths_reserved_names PROPERTIES
    SKIP_REGULAR_EXPRESSION "SKIP: "
    FAIL_REGULAR_EXPRESSION "reserved name: ")
set(reserved_names_control ${CMAKE_CURRENT_BINARY_DIR}/reserved_names_control.txt)
file(WRITE ${reserved_names_control}
    "docs/aux.xacro\na/CON/b.txt\nx/com1\ny/Lpt9.tar.gz\nnul\nlpt0\ndev/CONIN$\nconout$.log\nz/COM¹\n"
    "lpt³.txt\ncom0.bin\ndir./f.txt\nspace /f.txt\n"
    "auxiliary.xacro\nconsole.h\ncom10.txt\ncom.txt\nnul_test.cpp\nx/coma/b\nconin.txt\ncom¹0.txt\n"
    ".hidden/f\n")
add_test(NAME tracked_paths_reserved_names_control
    COMMAND ${CMAKE_COMMAND} -DMEIOS_RESERVED_PATHS_FILE=${reserved_names_control}
        -P ${CMAKE_CURRENT_LIST_DIR}/reserved_names_case.cmake)
set_tests_properties(tracked_paths_reserved_names_control PROPERTIES
    PASS_REGULAR_EXPRESSION "reserved names: 13 of 22 paths"
    FAIL_REGULAR_EXPRESSION
        "reserved name: (auxiliary\\.xacro|console\\.h|com10\\.txt|com\\.txt|nul_test\\.cpp|x/coma/b|conin\\.txt|com¹0\\.txt|\\.hidden/f)")
