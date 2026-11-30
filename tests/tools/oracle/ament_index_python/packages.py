import os


class PackageNotFoundError(KeyError):
    pass


def names_a_path(name):
    return os.path.isabs(name) or "/" in name or os.sep in name or (name != "" and not name.strip("."))


def get_package_share_directory(name):
    # The index answers package names only, so a rooted or separator-bearing name names no package,
    # and nor does a name of dots alone, which spells a root itself or a directory above it.
    if names_a_path(name):
        raise PackageNotFoundError(name)
    for root in os.environ.get("ORACLE_PACKAGE_ROOTS", "").split(os.pathsep):
        if root and os.path.isdir(os.path.join(root, name)):
            return os.path.join(root, name)
    raise PackageNotFoundError(name)
