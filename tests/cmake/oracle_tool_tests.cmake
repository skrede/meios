# The recorder's refusals are what keep a short or environment-degraded measurement out of the
# committed records, and a refusal is otherwise only ever taken on a broken run. Python is a found
# resource here as everywhere, so a tree without an interpreter registers none of these.
find_package(Python3 QUIET COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    foreach(oracle_tool_case IN ITEMS environment expressions manifests generated grammar)
        add_test(NAME oracle_tools.${oracle_tool_case}
            COMMAND ${Python3_EXECUTABLE} -I -m unittest discover
                -s ${CMAKE_CURRENT_SOURCE_DIR}/tools/oracle -p test_${oracle_tool_case}.py)
    endforeach()
    add_test(NAME unicode_tools.identifier_tables
        COMMAND ${Python3_EXECUTABLE} -I -m unittest discover
            -s ${CMAKE_CURRENT_SOURCE_DIR}/tools/unicode -p test_identifier_tables.py)
    add_test(NAME sdf_tools.vocabulary_table
        COMMAND ${Python3_EXECUTABLE} -I -m unittest discover
            -s ${CMAKE_CURRENT_SOURCE_DIR}/tools/sdf -p test_vocabulary_table.py)
    foreach(sdf_oracle_case IN ITEMS environment placement compare floating_roots loops report)
        add_test(NAME sdf_tools.oracle_${sdf_oracle_case}
            COMMAND ${Python3_EXECUTABLE} -I -m unittest discover
                -s ${CMAKE_CURRENT_SOURCE_DIR}/tools/sdf_oracle -p test_${sdf_oracle_case}.py)
    endforeach()
    add_test(NAME sdf_tools.oracle_trees
        COMMAND ${Python3_EXECUTABLE} -I -m unittest discover
            -s ${CMAKE_CURRENT_SOURCE_DIR}/tools/sdf_oracle -p test_generate_trees.py)
    add_test(NAME sdf_tools.oracle_models
        COMMAND ${Python3_EXECUTABLE} -I -m unittest discover
            -s ${CMAKE_CURRENT_SOURCE_DIR}/tools/sdf_oracle -p test_public_models.py)
    add_test(NAME archive_tools.hostile_archives
        COMMAND ${Python3_EXECUTABLE} -I -m unittest discover
            -s ${CMAKE_CURRENT_SOURCE_DIR}/tools/archives -p test_hostile_archives.py)
    if(TARGET identifier_probe)
        add_test(NAME unicode_tools.probe_protocol
            COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/unicode/test_probe_protocol.py
                $<TARGET_FILE:identifier_probe>)
    endif()
endif()
