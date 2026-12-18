# Two claims about the module wiring were proven only by hand probes that were reverted: that a
# module can be declared unexportable only with a recorded reason, and that such a module stops a
# configure that installs, naming itself and the reason, rather than leaving the package quietly.
#
# Every pattern here spells its inter-word spaces as a whitespace character class for the reason
# given at the head of cases-refusal.cmake.

set(_module_wiring "-DFX_MODULES_FILE=${meios_SOURCE_DIR}/lib/modules.cmake")
set(_module_refusal "marked[ \t\r\n]+NOT_EXPORTABLE[ \t\r\n]+with[ \t\r\n]+no[ \t\r\n]+reason")

# A reason spelled as the empty string and a marker carrying no value at all are two distinct
# mistakes reaching the same guard, and only one of them is what cmake_parse_arguments reports.
meios_cmake_case(cmake_module_withheld_reason_empty
    FIXTURE module-export
    EXTRA   ${_module_wiring} -DFX_WITHOUT_REASON=empty
    REFUSES "${_module_refusal}")

meios_cmake_case(cmake_module_withheld_reason_absent
    FIXTURE module-export
    EXTRA   ${_module_wiring} -DFX_WITHOUT_REASON=absent
    REFUSES "${_module_refusal}")

# The refusal and its control differ only in the install toggle, so the refusal is the toggle's doing
# and not the declaration's alone: the same module configures in-tree when nothing installs.
set(_module_unexportable
    "meios_unexportable[ \t\r\n]+cannot[ \t\r\n]+join[ \t\r\n]+the[ \t\r\n]+installed[ \t\r\n]+export,")
string(APPEND _module_unexportable "[ \t\r\n]+because[ \t\r\n]+the[ \t\r\n]+probe[ \t\r\n]+states")

meios_cmake_case(cmake_module_unexportable_refuses_install
    FIXTURE module-export
    EXTRA   ${_module_wiring} -DFX_UNEXPORTABLE_INSTALL=ON
    REFUSES "${_module_unexportable}")

meios_cmake_case(cmake_module_unexportable_without_install
    FIXTURE module-export
    EXTRA   ${_module_wiring} -DFX_UNEXPORTABLE_INSTALL=OFF)
