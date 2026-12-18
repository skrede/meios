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
# search can settle on an interpreter other than the one this build found.
foreach(_python_export_name IN ITEMS Python3_EXECUTABLE Python_EXECUTABLE)
    if(${_python_export_name})
        file(TO_CMAKE_PATH "${${_python_export_name}}" _python_export_path)
        list(APPEND _python_export_build "-D${_python_export_name}=${_python_export_path}")
    endif()
endforeach()

if(TARGET meios_eval-python)
    meios_cmake_case(cmake_subproject_exports_backend_consumer
        FIXTURE subproject
        DRIVER  meios_subproject_case.cmake
        EXTRA   ${_python_export_build} -DFX_EXPORT_CONSUMER=ON
        TIMEOUT 1800)
endif()
