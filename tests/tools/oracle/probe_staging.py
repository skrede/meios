# How a probe's fixture is staged for the reference and which package root it renders under.

import os
import shutil
import contextlib

from probe_roots import probe_root, probe_ros_package_path
from differential_probes import PROBE_DIR
from grammar_probe_staging import GRAMMAR_PROBES_IN_STAGE


# Every file sharing the probe's stem travels with it, and so does a <stem>.d/ directory, links as
# links, so a document opened through a link resolves its includes where upstream would resolve
# them. Probes sharing a fixture stage the same entries, so one already staged is kept. A probe
# with no fixture raises rather than rendering, so it can never be recorded as a refusal; a probe
# opening a document inside its tree needs that document instead of a <stem>.xacro.
def stage_probe(tmp, case_id, tree_document=None):
    document = PROBE_DIR / (case_id + ".xacro")
    if tree_document is not None:
        document = PROBE_DIR / (case_id + ".d") / tree_document
    if not document.is_file():
        raise FileNotFoundError("no probe fixture " + str(document))
    for one in sorted(PROBE_DIR.glob(case_id + ".*")):
        if os.path.lexists(tmp / one.name):
            continue
        if one.is_dir() and not one.is_symlink():
            shutil.copytree(one, tmp / one.name, symlinks=True)
        else:
            shutil.copy(one, tmp / one.name, follow_symlinks=False)
    return tmp / document.relative_to(PROBE_DIR)


# The value holds only inside the block; the one there before, or its absence, comes back after.
@contextlib.contextmanager
def environment_value(name, value):
    saved = os.environ.get(name)
    if value is not None:
        os.environ[name] = value
    try:
        yield
    finally:
        if saved is None:
            os.environ.pop(name, None)
        else:
            os.environ[name] = saved


# The package index reads its roots at call time, so a probe's own root, ROS_PACKAGE_PATH and working
# directory hold only while it renders; every other probe keeps the corpus roots and the worker's directory.
@contextlib.contextmanager
def probe_package_root(tmp, case_id):
    root, entries = probe_root(case_id, tmp), probe_ros_package_path(case_id, tmp)
    if root is None and entries is None and case_id not in GRAMMAR_PROBES_IN_STAGE:
        yield
        return
    saved_directory = os.getcwd()
    try:
        with environment_value("ORACLE_PACKAGE_ROOTS", root), environment_value("ROS_PACKAGE_PATH", entries):
            os.chdir(tmp)
            yield
    finally:
        os.chdir(saved_directory)
