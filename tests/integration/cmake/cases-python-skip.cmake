# With the Python evaluator asked for but not required, a host without CPython skips the module with
# a status line and fetches no pybind11; the configure stops before any build, which is all it takes.
meios_cmake_case(cmake_subproject_python_absent_skips_eval_python
    FIXTURE subproject
    DRIVER  meios_subproject_case.cmake
    EXTRA   "-DFX_MEIOS_SOURCE_DIR=${meios_SOURCE_DIR}" -DFX_PARENT_INSTALL=ON -DPUGIXML_INSTALL=ON
            -DMEIOS_ROS_PACKAGE_SUPPORT=OFF -DMEIOS_YAML_SUPPORT=OFF -DMEIOS_EVAL_PYTHON_SUPPORT=ON
            -DMEIOS_REQUIRE_EVAL_PYTHON=OFF -DCMAKE_DISABLE_FIND_PACKAGE_Python3=TRUE
    TIMEOUT 600
    REQUIRE_TREE_LACKS "CMakeCache.txt,PYBIND11_|pybind11_DIR|pybind11-src"
    MATCHES "meios: Python3 3[.]11 or later with Development[.]Embed not found; skipping meios::eval-python[.]")
