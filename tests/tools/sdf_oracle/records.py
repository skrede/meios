"""What meios delivers for a document, from the lines of sdf_record_dump, as quantities by name.

A place is composed as a sink composes it: from the root of each tree down along the joints.
"""
from urllib.parse import unquote

import loops
import placement
from environment import fail

PLACE = "place"
BOUNDS = ("lower", "upper", "effort", "velocity")
TERMS = ("damping", "friction", "spring_stiffness", "spring_reference")
CLOSES = {"tree": False, "loop": True}
FIELDS = {
    "link": (str, str),
    "visual": (str, int, PLACE),
    "collision": (str, int, PLACE),
    "inertial": (str, int, PLACE),
    "joint": (str, str, str, str, PLACE, *(float,) * 3, *(float,) * 8, str, float, float, CLOSES.__getitem__),
    "frame": (str, str, str, PLACE),
    "floating_root": (str, PLACE),
    "loop": (str, str, str, str, *(float,) * 3, PLACE, PLACE),
}


def taken(field, kind):
    if field == "-" and kind is float:
        return None
    return unquote(field, errors="strict") if kind is str else kind(field)


def record(line):
    kind, *fields = line.split("\t")
    values = []
    for wanted in FIELDS[kind]:
        if wanted is PLACE:
            x, y, z, *angles = (float(fields.pop(0)) for _ in range(6))
            values.append((placement.from_angles(*angles), (x, y, z)))
        else:
            values.append(taken(fields.pop(0), wanted))
    if fields:
        raise ValueError("fields are left")
    return kind, values


def parsed(text):
    """The error code of a refused document or None, and the records of an accepted one."""
    lines = text.splitlines()
    if lines and text.endswith("\n"):
        verdict, *rest = lines[0].split("\t")
        if verdict == "refused" and len(rest) == 1 and len(lines) == 1:
            return rest[0], []
        if verdict == "accepted" and not rest and len(lines) > 1:
            try:
                return None, [record(line) for line in lines[1:]]
            except (KeyError, IndexError, ValueError) as error:
                fail("the dump holds a line that cannot be read: {!r}", error)
    fail("the dump is not whole: {!r}", text[-80:])


class trees:
    def __init__(self, records):
        self.links = {values[0] for kind, values in records if kind == "link"}
        closed = loops.closing(records)
        joints = [values for kind, values in records if kind == "joint"]
        for name, _, parent, child, *_ in joints:
            if parent == child:
                fail("the joint {!r} has both ends on one link", name)
        self.sound = loops.cut([(one[0], one[2], one[3]) for one in joints], closed) == loops.SOUND
        self.held = {one[3]: (one[2], one[4]) for one in joints if self.sound and one[0] not in closed}

    def place(self, link):
        origins = []
        while link in self.held:
            link, origin = self.held[link]
            origins.append(origin)
        if link not in self.links:
            fail("the records lead to {!r}, which is the root of no tree", link)
        place = placement.IDENTITY
        for origin in reversed(origins):
            place = placement.composed(place, origin)
        return place


def placed(name, place):
    return {name + " position": place[1], name + " rotation": place[0]}


def joint_quantities(name, kind, parent, child, _, *numbers):
    axis, bounds, terms = numbers[:3], numbers[3:7], numbers[7:11]
    leader, multiplier, offset, _ = numbers[11:]
    found = {name + " type": kind, name + " parent": parent, name + " child": child}
    if bounds[0] is not None:
        found[name + " axis"] = tuple(axis)
        found.update((name + " " + one, value) for one, value in zip(BOUNDS, bounds))
        found.update((name + " " + one, value or 0.0) for one, value in zip(TERMS, terms))
    if multiplier is not None:
        found.update({name + " mimic": leader, name + " multiplier": multiplier, name + " offset": offset})
    return found


# libsdformat gives a link without an <inertial> the default one, in the frame of the link.
def link_quantities(name, body, tree, frames):
    if name == "world":
        return {}
    found = {"inertial {} written".format(name): frozenset(["yes" if body == "body" else "no"])}
    if body != "body":
        found.update(placed("inertial " + name, placement.composed(tree.place(name), frames[name])))
    return found


def root_quantities(records, links):
    found = {}
    for name, place in (values for kind, values in records if kind == "floating_root"):
        label = "floating root " + name
        if name not in links:
            fail("the records have the {!r}, which is no link", label)
        if label + " position" in found:
            fail("the records have the {!r} twice", label)
        found.update(placed(label, place))
    return found


def loop_quantities(name, tree, kind, parent, child, x, y, z, by_parent, by_child):
    return {name + " kind": kind, name + " parent": parent, name + " child": child, name + " axis": (x, y, z),
            **placed(name + " by parent", placement.composed(tree.place(parent), by_parent)),
            **placed(name + " by child", placement.composed(tree.place(child), by_child))}


# The dump stands for its cut: whether it is one is judged by the joints of the library alone.
def quantities(records):
    tree = trees(records)
    frames = {values[0]: values[3] for kind, values in records if kind == "frame"}
    found = {"cut": loops.SOUND, **root_quantities(records, tree.links)}
    for kind, (name, *values) in records:
        if kind == "link":
            found.update(link_quantities(name, values[0], tree, frames))
        elif kind == "joint":
            found.update(joint_quantities("joint " + name, *values))
            found.update(placed("joint " + name, placement.composed(tree.place(values[1]), values[3])))
        elif kind == "loop":
            found.update(loop_quantities("loop " + name, tree, *values))
        elif kind == "frame":
            found.update({"frame {} kind".format(name): values[0], "frame {} body".format(name): values[1]})
            found.update(placed("frame " + name, placement.composed(tree.place(values[1]), values[2])))
        elif kind != "floating_root":
            label = "inertial " + name if kind == "inertial" else "{} {} {}".format(kind, name, values[0])
            found.update(placed(label, placement.composed(tree.place(name), values[1])))
    return found if tree.sound else loops.without_places(found)
