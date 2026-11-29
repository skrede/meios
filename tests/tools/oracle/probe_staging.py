# How a probe's fixture is staged for the reference and which package root it renders under.

import os
import shutil
import contextlib

from probe_roots import probe_root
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


# The package index reads its roots at call time, so a probe's own root and working directory hold
# only while it renders; every other probe keeps the corpus roots and the worker's directory.
@contextlib.contextmanager
def probe_package_root(tmp, case_id):
    root = probe_root(case_id, tmp)
    if root is None and case_id not in GRAMMAR_PROBES_IN_STAGE:
        yield
        return
    saved_directory, saved_roots = os.getcwd(), os.environ.get("ORACLE_PACKAGE_ROOTS")
    try:
        if root is not None:
            os.environ["ORACLE_PACKAGE_ROOTS"] = root
        os.chdir(tmp)
        yield
    finally:
        os.chdir(saved_directory)
        if saved_roots is None:
            os.environ.pop("ORACLE_PACKAGE_ROOTS", None)
        else:
            os.environ["ORACLE_PACKAGE_ROOTS"] = saved_roots
