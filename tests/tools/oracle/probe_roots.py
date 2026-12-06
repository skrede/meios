# How each probe is handed its package roots and its caller arguments when it renders.

import os
from pathlib import Path

from grammar_probes import GRAMMAR_PROBE_ARGUMENTS, GRAMMAR_PROBE_ROOTS

# These probes are handed their package root as a caller hands one, from the directory they are
# staged in: the relative root as written, and the dotted root joined under that directory, which a
# committed fixture cannot spell. A relative root resolves against that working directory.
RELATIVE_ROOT_PROBES = {"find_relative_root": "find_relative_root.d",
                        "include_find_relative_root_elsewhere": "include_find_relative_root_elsewhere.d"}
DOTTED_ROOT_PROBES = {"find_dotted_root": "./find_dotted_root.d"}

# These probes find a package of their own: each is handed its own tree, joined under the directory
# it is staged in, as its only package root, so nothing resolves against the corpus packages.
PACKAGE_ROOT_PROBES = {one: one + ".d" for one in ("include_find_padded_package",
                                                   "include_find_in_literal",
                                                   "include_find_composed",
                                                   "include_find_two_words",
                                                   "find_command_second_word",
                                                   "include_find_tab_before_package",
                                                   "include_find_tab_after_package",
                                                   "find_command_tab_before_package",
                                                   "include_find_climbs_out_of_package",
                                                   "include_glob_filename")}

# These probes open a document inside their fixture's own tree, named here relative to that tree.
TREE_DOCUMENT_PROBES = {"install_link_find_include": "install/share/pp/urdf/top.xacro",
                        "install_link_find_auxiliary": "install/share/pp/urdf/auxiliary.xacro",
                        "install_link_find_climb": "install/share/pp/urdf/climb.xacro",
                        "install_link_generated_file": "install/share/g/urdf/top.xacro",
                        "include_find_relative_root_elsewhere": "doc/top.xacro",
                        "include_find_climbs_to_layer_root": "doc/top.xacro",
                        "include_absolute_at_layer_root": "doc/absolute.xacro",
                        "include_find_climbs_into_layer_subdirectory": "doc/top.xacro",
                        "include_absolute_in_layer_subdirectory": "doc/absolute.xacro",
                        "include_package_parent_after_link": "doc/top.xacro",
                        "include_absolute_in_linked_ros_between_directory": "doc/top.xacro"}
# Each of these probes is handed one root inside its fixture's tree, joined under its stage.
TREE_ROOT_PROBES = {**{one: "install_link_find_include.d/install/share" for one in ("install_link_find_include",
                                                                                     "install_link_find_auxiliary",
                                                                                     "install_link_find_climb")},
                    "install_link_generated_file": "install_link_generated_file.d/install/share",
                    **{one: "include_find_climbs_to_layer_root.d/ws" for one in ("include_find_climbs_to_layer_root",
                                                                                "include_absolute_at_layer_root")},
                    **{one: "include_find_climbs_into_layer_subdirectory.d/ws"
                       for one in ("include_find_climbs_into_layer_subdirectory", "include_absolute_in_layer_subdirectory")},
                    "include_package_parent_after_link": "include_package_parent_after_link.d/ws"}

# These probes render with ROS_PACKAGE_PATH set to entries inside their fixture's tree, joined under
# their stage; this side hands the same entries to a ROS layer and to no other source.
ROS_PACKAGE_PATH_PROBES = {"include_absolute_in_linked_ros_between_directory":
                           ("include_absolute_in_linked_ros_between_directory.d/ws",)}


def probe_root(case_id, directory):
    if case_id in GRAMMAR_PROBE_ROOTS:
        return os.pathsep.join(os.path.join(str(directory), one) for one in GRAMMAR_PROBE_ROOTS[case_id])
    if case_id in DOTTED_ROOT_PROBES:
        return os.path.join(str(directory), DOTTED_ROOT_PROBES[case_id])
    if case_id in PACKAGE_ROOT_PROBES:
        return os.path.join(str(directory), PACKAGE_ROOT_PROBES[case_id])
    if case_id in TREE_ROOT_PROBES:
        return os.path.join(str(directory), TREE_ROOT_PROBES[case_id])
    return RELATIVE_ROOT_PROBES.get(case_id)


def probe_ros_package_path(case_id, directory):
    entries = ROS_PACKAGE_PATH_PROBES.get(case_id)
    if entries is None:
        return None
    return os.pathsep.join(os.path.join(str(directory), one) for one in entries)


# @STAGE@ in a value is the directory the probe is staged in, resolved. The copy is the caller's,
# since upstream writes every declared default into the mapping it is handed.
def staged_mappings(mappings, directory):
    if not mappings:
        return None
    stage = str(Path(directory).resolve())
    return {name: value.replace("@STAGE@", stage) for name, value in mappings.items()}


def probe_mappings(case_id, directory):
    return staged_mappings(GRAMMAR_PROBE_ARGUMENTS.get(case_id), directory)
