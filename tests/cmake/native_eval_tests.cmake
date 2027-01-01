include(${CMAKE_CURRENT_LIST_DIR}/oracle_digest_gate.cmake)
meios_check_oracle_records(${CMAKE_CURRENT_SOURCE_DIR}/golden/oracle MEIOS_ORACLE_RECORD_ROWS)

# A refusal the gate never takes at configure is otherwise unexercised, so each one is driven over a
# scratch copy of the records and must refuse with its own message; the clean copy is the control.
set(meios_oracle_gate_refusals
    "drifted|does not match its recorded digest"
    "missing|is listed in RECORDS.sha256 but is not on disk"
    "unlisted|is on disk but carries no digest")
foreach(entry IN LISTS meios_oracle_gate_refusals ITEMS "clean|MEIOS_ORACLE_GATE_PASSED")
    string(REPLACE "|" ";" field "${entry}")
    list(GET field 0 gate_case)
    list(GET field 1 gate_message)
    string(REPLACE " " "[ \t\r\n]+" gate_message "${gate_message}")
    add_test(NAME cmake_oracle_gate_${gate_case} COMMAND ${CMAKE_COMMAND}
        -DCASE=${gate_case}
        -DORACLE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/golden/oracle
        -DWORK=${CMAKE_CURRENT_BINARY_DIR}/oracle_gate/${gate_case}
        -P ${CMAKE_CURRENT_LIST_DIR}/oracle_digest_gate_case.cmake)
    set_tests_properties(cmake_oracle_gate_${gate_case} PROPERTIES
        PASS_REGULAR_EXPRESSION "${gate_message}")
endforeach()
set_tests_properties(cmake_oracle_gate_drifted cmake_oracle_gate_missing cmake_oracle_gate_unlisted
    PROPERTIES FAIL_REGULAR_EXPRESSION "MEIOS_ORACLE_GATE_PASSED")

# Every stem the native evaluator work will add is registered here behind the EXISTS guard, so a
# stem becomes a live test the moment its source lands and no build edit is needed to make it run.
# A record stem reads only the measurements; an evaluator stem also reaches the lexer, the
# expression parser and the per-load session, all of which are core-private.
function(meios_add_native_test stem kind)
    set(test_src ${CMAKE_CURRENT_SOURCE_DIR}/unit/${stem}_test.cpp)
    if(NOT EXISTS ${test_src})
        return()
    endif()
    add_executable(${stem}_test ${test_src})
    target_link_libraries(${stem}_test PRIVATE meios::core meios::model Catch2::Catch2WithMain)
    target_compile_definitions(${stem}_test PRIVATE
        MEIOS_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/golden")
    # The core-private headers these stems reach take pugixml handles, and core links pugixml
    # privately, so the include directory does not arrive with meios::core: a host carrying
    # pugixml on its default search path hides that, a prefix-installed one does not.
    if(NOT kind STREQUAL "record")
        target_include_directories(${stem}_test PRIVATE ${meios_SOURCE_DIR}/lib/meios-core/src)
        target_link_libraries(${stem}_test PRIVATE meios::io meios::xacro meios::urdf
            pugixml::pugixml)
        target_compile_definitions(${stem}_test PRIVATE
            MEIOS_URDF_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/urdf"
            MEIOS_XACRO_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/xacro")
    endif()
    # Registered outside the module guard so the stem still builds and runs its non-module cases in
    # a tree configured without the YAML module.
    if(kind STREQUAL "yaml" AND TARGET meios_yaml)
        target_link_libraries(${stem}_test PRIVATE meios::yaml)
        target_compile_definitions(${stem}_test PRIVATE MEIOS_TEST_HAS_YAML=1)
    endif()
    meios_enable_coverage(${stem}_test)
    meios_warnings(${stem}_test)
    catch_discover_tests(${stem}_test TEST_PREFIX "${stem}.")
endfunction()

foreach(stem IN ITEMS native_oracle_records native_oracle_pins native_corpus_record
                      differential_verdict refusal_causes accepted_forms grammar_constructs coverage_matrix)
    meios_add_native_test(${stem} record)
endforeach()
# A unit carrier names a test case of a stem, which the pairing gate finds only in the sources that
# stem's target compiles, listed one stem per line once generation resolves them. The list is read
# back in binary, so it is written with LF on every platform, or each line's last path keeps a '\r'.
if(TARGET grammar_constructs_test)
    set(unit_stem_sources "")
    foreach(stem IN LISTS meios_module_test_stems)
        if(TARGET ${stem}_test)
            string(APPEND unit_stem_sources "${stem}\t$<JOIN:$<TARGET_PROPERTY:${stem}_test,SOURCES>,\t>\n")
        endif()
    endforeach()
    file(GENERATE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/unit_stem_sources.txt CONTENT "${unit_stem_sources}"
        NEWLINE_STYLE UNIX)
    target_compile_definitions(grammar_constructs_test PRIVATE
        MEIOS_UNIT_STEM_SOURCES="${CMAKE_CURRENT_BINARY_DIR}/unit_stem_sources.txt")
endif()

foreach(stem IN ITEMS native_value native_value_key native_value_scope native_render native_shortest_real
                      native_expression native_expression_document native_expression_constructor
                      native_member native_member_collision native_session native_session_isolation
                      native_budget native_branch native_arith native_string native_split
                      native_syntax native_syntax_bracket native_syntax_scan native_syntax_table
                      native_syntax_untaken
                      native_branch_logic native_limits native_ceilings
                      native_depth_guard native_step_growth
                      native_ceiling_location native_elements native_scope_chain
                      native_boolean_value native_root_symbols native_identifier
                      native_identifier_read native_identifier_fault native_expression_space
                      native_expression_line_break native_python_only_construct
                      native_wide_integer native_exact_compare native_big_integer
                      native_wide_real native_number_literal native_prefixed_literal native_malformed_literal
                      native_string_literal native_nonfinite native_nonfinite_math native_constants
                      native_null native_string_ops native_split_forms native_format_real
                      native_format_operator native_format_arguments native_list
                      native_list_bounds native_container_equality native_collection_text
                      native_slice native_list_arith native_text_member
                      native_builtin native_keys_view native_comprehension
                      native_comprehension_refusal native_bitwise)
    meios_add_native_test(${stem} evaluator)
endforeach()

foreach(stem IN ITEMS native_yaml native_yaml_ceiling native_yaml_resolver native_yaml_seam native_yaml_sweep
                      native_yaml_alias native_yaml_merge native_yaml_empty_key native_yaml_depth native_load_yaml
                      native_load_yaml_bare native_sequence native_sequence_edge native_constructs native_yaml_nonfinite
                      native_unit_operand native_unit_expression native_span_depth native_yaml_timestamp
                      native_timestamp_text native_timestamp_ops)
    meios_add_native_test(${stem} yaml)
endforeach()

# The headroom cases meter the shapes the depth cases bound, so they build into the same stem.
if(TARGET native_span_depth_test)
    target_sources(native_span_depth_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/unit/native_span_headroom_test.cpp)
    target_sources(native_span_depth_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/unit/native_list_headroom_test.cpp)
    target_sources(native_span_depth_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/unit/native_yaml_headroom_test.cpp)
endif()

# The text past a character the evaluator does not read is judged with the untaken parts, so its cases join that stem.
if(TARGET native_syntax_untaken_test)
    target_sources(native_syntax_untaken_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/unit/native_syntax_unread_test.cpp)
endif()

if(TARGET native_bitwise_test)
    target_sources(native_bitwise_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/unit/native_bitwise_wide_test.cpp)
endif()

if(TARGET native_collection_text_test)
    target_sources(native_collection_text_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/unit/native_collection_seams_test.cpp)
endif()

# The other encodings an auxiliary document may arrive in carry the same key-less cases.
if(TARGET native_yaml_empty_key_test)
    target_sources(native_yaml_empty_key_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/unit/native_yaml_encoding_test.cpp)
    target_sources(native_yaml_empty_key_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/unit/native_yaml_mark_test.cpp)
    target_sources(native_yaml_empty_key_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/unit/native_yaml_control_test.cpp)
    target_sources(native_yaml_empty_key_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/unit/native_yaml_utf8_test.cpp)
    target_sources(native_yaml_empty_key_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/unit/native_yaml_line_break_test.cpp)
    target_sources(native_yaml_empty_key_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/unit/native_yaml_separator_test.cpp)
    target_sources(native_yaml_empty_key_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/unit/native_yaml_separator_block_test.cpp)
endif()

# This stem alone reads the project's own listfiles, so the module directory reaches it and no
# other stem gains a coupling to a directory it never opens.
if(TARGET native_corpus_record_test)
    target_compile_definitions(native_corpus_record_test PRIVATE
        MEIOS_CMAKE_MODULE_DIR="${meios_SOURCE_DIR}/cmake")
endif()

# This stem alone reads the closed construct vocabulary, which is a header of the xacro module
# rather than of the core; the module is INTERFACE, so the edge is header visibility and adds no
# archive dependency to a target that otherwise links only the records.
if(TARGET accepted_forms_test)
    target_link_libraries(accepted_forms_test PRIVATE meios::xacro)
endif()

# This stem resolves the references its committed artifacts cite, so it reads sources and
# listfiles across the whole checkout rather than one directory beneath it. The ceilings the
# artifacts quote are held to the limit aggregates' defaults, headers of the xacro module, so that
# link is header visibility as for the vocabulary stem above. The seeds the axis file records as
# crossing a ceiling are run through the evaluator, so a crossing stays measured rather than claimed.
if(TARGET coverage_matrix_test)
    target_compile_definitions(coverage_matrix_test PRIVATE
        MEIOS_REPOSITORY_ROOT="${meios_SOURCE_DIR}")
    target_sources(coverage_matrix_test PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/unit/coverage_measures_test.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/unit/coverage_crossing_test.cpp)
    target_link_libraries(coverage_matrix_test PRIVATE meios::xacro)
endif()

# The row total is what keeps a present-but-emptied record set from passing every downstream
# assertion vacuously.
if(TARGET native_oracle_records_test)
    target_compile_definitions(native_oracle_records_test PRIVATE
        MEIOS_ORACLE_RECORD_ROWS=${MEIOS_ORACLE_RECORD_ROWS})
endif()

# The identifier probe answers the core's identifier rules one line at a time, so the Unicode
# generator can hold them to the interpreter over more strings than a test case could list.
add_executable(identifier_probe ${CMAKE_CURRENT_SOURCE_DIR}/tools/unicode/identifier_probe.cpp)
target_include_directories(identifier_probe PRIVATE ${meios_SOURCE_DIR}/lib/meios-core/src)
target_link_libraries(identifier_probe PRIVATE meios::core meios::model)
meios_warnings(identifier_probe)
