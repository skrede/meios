# A consumer that installs its own export around a target linking the Python evaluator can only
# generate when the evaluator is in an export set itself, so this case stops at generation, which
# is where a missing export membership is reported.
#
# Every variable is defined here rather than borrowed from another case file: the case files are
# included in name order and none may depend on another having run first.

set(_python_export_build "-DFX_MEIOS_SOURCE_DIR=${meios_SOURCE_DIR}" -DFX_PARENT_INSTALL=ON
                         -DPUGIXML_INSTALL=ON -DMEIOS_ROS_PACKAGE_SUPPORT=OFF
                         -DMEIOS_YAML_SUPPORT=OFF -DMEIOS_EVAL_PYTHON_SUPPORT=ON
                         -DMEIOS_REQUIRE_EVAL_PYTHON=ON)

# The fresh configure would otherwise search for Python on its own, and on Windows and macOS that
# search can settle on an interpreter other than the one this build found. The build's own search
# ran in another directory, so its result is read back here from the cached interpreter.
find_package(Python3 QUIET COMPONENTS Interpreter)
set(_python_export_pin "")
foreach(_python_export_name IN ITEMS Python3_EXECUTABLE Python_EXECUTABLE)
    if(${_python_export_name})
        file(TO_CMAKE_PATH "${${_python_export_name}}" _python_export_path)
        list(APPEND _python_export_pin "-D${_python_export_name}=${_python_export_path}")
    endif()
endforeach()
list(APPEND _python_export_build ${_python_export_pin})

if(TARGET meios_eval-python)
    meios_cmake_case(cmake_subproject_exports_backend_consumer
        FIXTURE subproject
        DRIVER  meios_subproject_case.cmake
        EXTRA   ${_python_export_build} -DFX_EXPORT_CONSUMER=ON
        TIMEOUT 1800)
endif()

set(_python_export_config "${CMAKE_INSTALL_LIBDIR}/cmake/meios/meiosConfig.cmake")
set(_python_export_request -DFX_FIND_PACKAGE=ON -DFX_NAME=demo
                           -DFX_SOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/origin/clean)
string(REPLACE "." "[.]" _python_export_found "${Python3_VERSION_MAJOR}.${Python3_VERSION_MINOR}")
string(JOIN "[ \t\r\n]+" _python_export_mismatch
    against CPython 3[.]1, and this project found CPython "${_python_export_found}[^0-9]")

# One host has one CPython, so the other minor version is written into the installed record. It is
# 3.1 because that is a text prefix of any 3.1x this host finds, which a comparison by text accepts.
if(TARGET meios_eval-python AND Python3_FOUND)
    meios_cmake_case(cmake_install_python_version_mismatch
        FIXTURE subproject
        DRIVER  meios_subproject_case.cmake
        EXTRA   ${_python_export_build} -DMEIOS_BUILD_TOOLS=ON
        BUILD_TARGET meios
        INSTALL ON
        TIMEOUT 1800
        PREFIX_REWRITE "${_python_export_config},(_meios_python_version[ ]+.)[0-9.]+,\\13.1"
        CONSUMER module
        CONSUMER_EXTRA ${_python_export_request} -DFX_COMPONENTS=eval-python ${_python_export_pin}
        CONSUMER_CONTROL ${_python_export_request}
        REFUSES "${_python_export_mismatch}")
endif()

# Asked for as optional, the same component is marked not found and the package is still found.
string(JOIN "[ \t\r\n]+" _python_export_optional
    eval-python component was built "${_python_export_mismatch}.*meios-fixture:" found
    meios=TRUE core=TRUE eval-python=FALSE)
if(TARGET meios_eval-python AND Python3_FOUND)
    meios_cmake_case(cmake_install_python_version_mismatch_optional
        FIXTURE subproject
        DRIVER  meios_subproject_case.cmake
        EXTRA   ${_python_export_build} -DMEIOS_BUILD_TOOLS=ON
        BUILD_TARGET meios
        INSTALL ON
        TIMEOUT 1800
        PREFIX_REWRITE "${_python_export_config},(_meios_python_version[ ]+.)[0-9.]+,\\13.1"
        CONSUMER module
        CONSUMER_EXTRA ${_python_export_request} -DFX_COMPONENTS=core
                       -DFX_OPTIONAL_COMPONENTS=eval-python ${_python_export_pin}
        MATCHES "${_python_export_optional}")
endif()

# The tool embeds the interpreter too, so a request for it is refused on the same terms, here with no
# CPython to be found at all. The control is hidden from Python as well, so it holds only while the
# request for the tool is what asks for one.
string(JOIN "[ \t\r\n]+" _python_export_absent
    cli component was built against CPython "${MEIOS_PYTHON_VERSION}," and this project found no
    CPython)
string(REPLACE "." "[.]" _python_export_absent "${_python_export_absent}")
if(TARGET meios_eval-python)
    meios_cmake_case(cmake_install_python_absent_refuses_cli
        FIXTURE subproject
        DRIVER  meios_subproject_case.cmake
        EXTRA   ${_python_export_build} -DMEIOS_BUILD_TOOLS=ON
        BUILD_TARGET meios
        INSTALL ON
        TIMEOUT 1800
        CONSUMER module
        CONSUMER_EXTRA ${_python_export_request} -DFX_COMPONENTS=cli
                       -DCMAKE_DISABLE_FIND_PACKAGE_Python3=TRUE
        CONSUMER_CONTROL ${_python_export_request} -DCMAKE_DISABLE_FIND_PACKAGE_Python3=TRUE
        REFUSES "${_python_export_absent}")
endif()

string(JOIN "[ \t\r\n]+" _python_export_absent_optional
    "${_python_export_absent}.*meios-fixture:" found meios=TRUE cli=FALSE)
if(TARGET meios_eval-python)
    meios_cmake_case(cmake_install_python_absent_optional_cli
        FIXTURE subproject
        DRIVER  meios_subproject_case.cmake
        EXTRA   ${_python_export_build} -DMEIOS_BUILD_TOOLS=ON
        BUILD_TARGET meios
        INSTALL ON
        TIMEOUT 1800
        CONSUMER module
        CONSUMER_EXTRA ${_python_export_request} -DFX_OPTIONAL_COMPONENTS=cli
                       -DCMAKE_DISABLE_FIND_PACKAGE_Python3=TRUE
        MATCHES "${_python_export_absent_optional}")
endif()
