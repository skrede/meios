foreach(stem IN ITEMS urdf_diagnostics urdf_realfixture)
    set(urdf_integration_src ${CMAKE_CURRENT_SOURCE_DIR}/integration/${stem}_test.cpp)
    if(EXISTS ${urdf_integration_src})
        add_executable(${stem}_test ${urdf_integration_src})
        target_link_libraries(${stem}_test
            PRIVATE meios::core meios::model meios::io meios::xacro meios::urdf
                Catch2::Catch2WithMain)
        target_compile_definitions(${stem}_test PRIVATE
            MEIOS_URDF_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/urdf")
        meios_enable_coverage(${stem}_test)
        meios_warnings(${stem}_test)
        catch_discover_tests(${stem}_test)
    endif()
endforeach()

# The corpus test consumes the fetched, pinned descriptions. corpus.cmake runs the
# configure-time license check unconditionally and resolves the fetch OUT_DIRs when
# MEIOS_FETCH_CORPUS is ON; the test target registers only then, so a default
# configure neither hits the network nor requires the corpus dirs.
include(${meios_SOURCE_DIR}/cmake/corpus.cmake)
set(urdf_corpus_src ${CMAKE_CURRENT_SOURCE_DIR}/integration/urdf_corpus_test.cpp)
if(MEIOS_FETCH_CORPUS AND EXISTS ${urdf_corpus_src})
    add_executable(urdf_corpus_test ${urdf_corpus_src})
    target_link_libraries(urdf_corpus_test
        PRIVATE meios::core meios::model meios::io meios::xacro meios::urdf
            Catch2::Catch2WithMain)
    string(REPLACE ";" "|" _corpus_documents "${MEIOS_CORPUS_DOCUMENTS}")
    target_compile_definitions(urdf_corpus_test PRIVATE
        MEIOS_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/golden"
        MEIOS_CORPUS_DIR="${MEIOS_CORPUS_KUKA_DIR}"
        MEIOS_CORPUS_KNOWN_GOOD="${MEIOS_CORPUS_KNOWN_GOOD}"
        MEIOS_CORPUS_FAULTY="${MEIOS_CORPUS_FAULTY}"
        MEIOS_CORPUS_FAULTY_LINE=${MEIOS_CORPUS_FAULTY_LINE}
        MEIOS_CORPUS_DOCUMENTS="${_corpus_documents}"
        MEIOS_CORPUS_DOCUMENT_COUNT=${MEIOS_CORPUS_DOCUMENT_COUNT})
    if(TARGET meios_eval-python)
        target_link_libraries(urdf_corpus_test PRIVATE meios::eval-python)
        target_compile_definitions(urdf_corpus_test PRIVATE MEIOS_CORPUS_EVAL_PYTHON)
    endif()
    meios_enable_coverage(urdf_corpus_test)
    meios_warnings(urdf_corpus_test)
    # Without the prefix the ctest names are the Catch2 case titles, which the regex
    # CI selects the corpus by matches none of: the leg then reports success having
    # run nothing at all.
    catch_discover_tests(urdf_corpus_test TEST_PREFIX "urdf_corpus.")
endif()

# The live differential's comparator: reads fresh upstream renders (differential.py's output,
# supplied via MEIOS_DIFFERENTIAL_RENDERS_DIR) plus the committed records, and compares both
# against meios's own expansion/load. The renders directory defaults empty so a plain
# MEIOS_FETCH_CORPUS configure with no scratch renders still builds and skips cleanly at
# test-run time; the CI job that runs differential.py first supplies it via -D.
set(MEIOS_DIFFERENTIAL_RENDERS_DIR "" CACHE PATH
    "Scratch directory differential.py wrote fresh upstream renders into")
set(native_differential_src ${CMAKE_CURRENT_SOURCE_DIR}/integration/native_differential_test.cpp)
if(MEIOS_FETCH_CORPUS AND EXISTS ${native_differential_src})
    add_executable(native_differential_test ${native_differential_src})
    target_link_libraries(native_differential_test
        PRIVATE meios::core meios::model meios::io meios::xacro meios::urdf meios::bundle
            pugixml::pugixml Catch2::Catch2WithMain)
    string(REPLACE ";" "|" _differential_documents "${MEIOS_CORPUS_DOCUMENTS}")
    target_compile_definitions(native_differential_test PRIVATE
        MEIOS_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/golden"
        MEIOS_CORPUS_DOCUMENTS="${_differential_documents}"
        MEIOS_DIFFERENTIAL_RENDERS_DIR="${MEIOS_DIFFERENTIAL_RENDERS_DIR}"
        MEIOS_XACRO_PROBE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/xacro/probes")
    # The document arm runs the expansion the load path runs, and the loader that path installs
    # is core-private.
    target_include_directories(native_differential_test PRIVATE
        ${meios_SOURCE_DIR}/lib/meios-core/src)
    # One divergence probe reads a document, so the comparator needs the module's own reader
    # rather than the seeded test double the expression probes run under.
    if(TARGET meios_yaml)
        target_link_libraries(native_differential_test PRIVATE meios::yaml)
        target_compile_definitions(native_differential_test PRIVATE MEIOS_TEST_HAS_YAML=1)
    endif()
    # A probe setting ROS_PACKAGE_PATH is handed a ROS layer alone, and fails in a tree without one.
    if(TARGET meios_ros-package)
        target_link_libraries(native_differential_test PRIVATE meios::ros-package)
        target_compile_definitions(native_differential_test PRIVATE MEIOS_TEST_HAS_ROS_PACKAGE=1)
    endif()
    meios_enable_coverage(native_differential_test)
    meios_warnings(native_differential_test)
    # Both sides read this one fixed environment, so no row spells a machine's own.
    catch_discover_tests(native_differential_test TEST_PREFIX "native_differential."
        PROPERTIES ENVIRONMENT "MEIOS_PROBE_ENV=probe_value" ENVIRONMENT_MODIFICATION "MEIOS_PROBE_UNSET=unset:")
endif()

# The compatibility ledger's enforcement: the ledger pairs both ways with the corpus records and
# its construct column is compared against an observation of each document's own load, so it
# registers beside the corpus test and under the same option. This stem alone reads the project's
# own listfiles, so the module directory is defined for it and no other stem gains a coupling to a
# directory it never opens; the expansion it observes needs the loader the load path installs,
# which is core-private.
set(compatibility_ledger_src ${CMAKE_CURRENT_SOURCE_DIR}/integration/compatibility_ledger_test.cpp)
if(MEIOS_FETCH_CORPUS AND EXISTS ${compatibility_ledger_src})
    add_executable(compatibility_ledger_test ${compatibility_ledger_src}
        ${CMAKE_CURRENT_SOURCE_DIR}/integration/compatibility_ledger_load_test.cpp)
    target_link_libraries(compatibility_ledger_test
        PRIVATE meios::core meios::model meios::io meios::xacro meios::urdf
            Catch2::Catch2WithMain)
    target_include_directories(compatibility_ledger_test PRIVATE
        ${meios_SOURCE_DIR}/lib/meios-core/src)
    string(REPLACE ";" "|" _ledger_documents "${MEIOS_CORPUS_DOCUMENTS}")
    target_compile_definitions(compatibility_ledger_test PRIVATE
        MEIOS_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/golden"
        MEIOS_CMAKE_MODULE_DIR="${meios_SOURCE_DIR}/cmake"
        MEIOS_CORPUS_DOCUMENTS="${_ledger_documents}")
    if(TARGET meios_yaml)
        target_link_libraries(compatibility_ledger_test PRIVATE meios::yaml)
        target_compile_definitions(compatibility_ledger_test PRIVATE MEIOS_TEST_HAS_YAML=1)
    endif()
    meios_enable_coverage(compatibility_ledger_test)
    meios_warnings(compatibility_ledger_test)
    catch_discover_tests(compatibility_ledger_test TEST_PREFIX "compatibility_ledger.")
endif()

# The flatten instrument asserts byte identity of flatten output against a
# committed baseline derived from the pinned known-good description; it registers
# only under MEIOS_FETCH_CORPUS so the pinned source is present. TEST_PREFIX names
# the ctest cases flatten_instrument.* so CI can select them by regex.
set(urdf_flatten_src ${CMAKE_CURRENT_SOURCE_DIR}/integration/urdf_flatten_instrument_test.cpp)
if(MEIOS_FETCH_CORPUS AND EXISTS ${urdf_flatten_src})
    add_executable(flatten_instrument_test ${urdf_flatten_src})
    target_link_libraries(flatten_instrument_test
        PRIVATE meios::core meios::model meios::io meios::xacro meios::urdf meios::bundle
            Catch2::Catch2WithMain)
    target_compile_definitions(flatten_instrument_test PRIVATE
        MEIOS_CORPUS_DIR="${MEIOS_CORPUS_KUKA_DIR}"
        MEIOS_CORPUS_KNOWN_GOOD="${MEIOS_CORPUS_KNOWN_GOOD}"
        MEIOS_FLATTEN_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/golden/flatten")
    meios_enable_coverage(flatten_instrument_test)
    meios_warnings(flatten_instrument_test)
    catch_discover_tests(flatten_instrument_test TEST_PREFIX "flatten_instrument.")
endif()

# A separate target rather than another case in the instrument above: that one compares
# against a pinned upstream description and so registers only under the corpus fetch, which
# would keep a guard written over a small local fixture from ever compiling in a default
# configure.
set(urdf_flatten_resolution_src
    ${CMAKE_CURRENT_SOURCE_DIR}/integration/urdf_flatten_resolution_test.cpp)
if(EXISTS ${urdf_flatten_resolution_src})
    add_executable(urdf_flatten_resolution_test ${urdf_flatten_resolution_src})
    target_link_libraries(urdf_flatten_resolution_test
        PRIVATE meios::core meios::model meios::io meios::xacro meios::urdf meios::bundle
            Catch2::Catch2WithMain)
    target_compile_definitions(urdf_flatten_resolution_test PRIVATE
        MEIOS_URDF_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/urdf"
        MEIOS_FLATTEN_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/golden/flatten")
    meios_enable_coverage(urdf_flatten_resolution_test)
    meios_warnings(urdf_flatten_resolution_test)
    catch_discover_tests(urdf_flatten_resolution_test TEST_PREFIX "flatten_resolution.")
endif()

# The generated differential reads committed records alone, the reference's verdicts and the reviewed
# divergences, so it needs neither the corpus nor the reference and registers in every tree.
set(generated_differential_src ${CMAKE_CURRENT_SOURCE_DIR}/integration/generated_differential_test.cpp)
if(EXISTS ${generated_differential_src})
    add_executable(generated_differential_test ${generated_differential_src})
    target_link_libraries(generated_differential_test
        PRIVATE meios::core meios::model meios::io meios::xacro pugixml::pugixml
            Catch2::Catch2WithMain)
    target_compile_definitions(generated_differential_test PRIVATE
        MEIOS_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/golden"
        MEIOS_GENERATED_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/xacro/generated")
    meios_enable_coverage(generated_differential_test)
    meios_warnings(generated_differential_test)
    catch_discover_tests(generated_differential_test TEST_PREFIX "generated_differential.")
endif()
